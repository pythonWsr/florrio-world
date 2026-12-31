import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';

import { openAccountTextOriginal } from './account-text-probe.mjs';
import { addFunctionExports, sections } from './original-runner.mjs';
import { petalCardTitleSources } from './petal-card-title-probe.mjs';
import { Reader } from './wasm-inventory.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/petal-card-probe-driver.cpp';
const sources = ['client/ui/petal_card.cpp', ...petalCardTitleSources];
const floatBits = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
};
const float = bits => {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(bits);
  return bytes.readFloatLE();
};

function leb(value) {
  const result = [];
  do {
    const byte = value % 128;
    value = Math.floor(value / 128);
    result.push(byte | (value ? 128 : 0));
  } while (value);
  return Buffer.from(result);
}

function instrument(wasm) {
  const inventory = sections(wasm);
  const functions = inventory.find(row => row.id === 3);
  const code = inventory.find(row => row.id === 10);
  const typeReader = new Reader(wasm, functions.payload, functions.end);
  const count = typeReader.unsigned(), typesBegin = typeReader.offset;
  const types = Array.from({ length: count }, () => typeReader.unsigned());
  typeReader.done();
  const reader = new Reader(wasm, code.payload, code.end);
  assert.equal(reader.unsigned(), count);
  const bodiesBegin = reader.offset, identities = [];
  let locals;
  const slice = { function: 1194, begin: 0xd8bad, end: 0xd8c52 };
  for (let index = 0; index < count; ++index) {
    const length = reader.unsigned(), begin = reader.offset;
    reader.take(length);
    identities.push(sha256(wasm.subarray(begin, begin + length)));
    if (index + 362 !== slice.function) continue;
    const body = new Reader(wasm, begin, begin + length);
    body.vector(item => [item.unsigned(), item.byte()]);
    locals = wasm.subarray(begin, body.offset);
    assert(slice.begin >= body.offset && slice.end < begin + length);
  }
  reader.done();
  assert(locals);
  const selected = wasm.subarray(slice.begin, slice.end);
  assert.equal(selected.subarray(0, 8).toString('hex'), '0240024002400240');
  const body = Buffer.concat([locals, selected,
    Buffer.from([0x0b, 0x0b, 0x20, 0, 0x0b])]);
  const sideSlice = { function: 1194, begin: 0xd8c52, end: 0xd8cb3 };
  const sideSelected = wasm.subarray(sideSlice.begin, sideSlice.end);
  const sideBody = Buffer.concat([locals,
    Buffer.from([
      0x02, 0x40, 0x02, 0x40,
      0x20, 0, 0x2a, 2, 12, 0x21, 3,
      0x20, 0, 0x2d, 0, 16, 0x21, 1,
    ]),
    sideSelected, Buffer.from([0x20, 0, 0x0b])]);
  const replacements = new Map([
    [3, Buffer.concat([leb(count + 2), wasm.subarray(typesBegin, functions.end),
      leb(types[slice.function - 362]), leb(types[sideSlice.function - 362])])],
    [10, Buffer.concat([leb(count + 2), wasm.subarray(bodiesBegin, code.end),
      leb(body.length), body, leb(sideBody.length), sideBody])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(row => {
    const payload = replacements.get(row.id);
    return payload ? Buffer.concat([Buffer.from([row.id]), leb(payload.length), payload])
      : wasm.subarray(row.start, row.end);
  })]);
  const patched = addFunctionExports(appended, {
    observe_construct: 466, observe_destroy_cell: 538, observe_move: 432,
    observe_clear: 7241, observe_assign: 415, observe_measure: 389,
    observe_descriptor: 362 + count,
    observe_side: 363 + count,
  });
  assert(WebAssembly.validate(patched.bytes));
  const after = sections(patched.bytes);
  const preservedSections = inventory.filter(row => ![3, 7, 10].includes(row.id))
    .map(row => {
      const next = after.find(item => item.id === row.id);
      const digest = sha256(wasm.subarray(row.start, row.end));
      assert.equal(sha256(patched.bytes.subarray(next.start, next.end)), digest);
      return { section: row.id, sha256: digest };
    });
  const updated = after.find(row => row.id === 10);
  const verifier = new Reader(patched.bytes, updated.payload, updated.end);
  assert.equal(verifier.unsigned(), count + 2);
  for (const digest of identities)
    assert.equal(sha256(verifier.take(verifier.unsigned())), digest);
  assert.deepEqual(verifier.take(verifier.unsigned()), body);
  assert.deepEqual(verifier.take(verifier.unsigned()), sideBody);
  verifier.done();
  return { bytes: patched.bytes, transformation: {
    kind: 'append-original-card-descriptor-slice-and-function-exports',
    codeAndDataUnchanged: true, originalFunctionBodiesUnchanged: true,
    originalBodyCount: count, preservedSections,
    originalBodyIdentitiesSha256: sha256(Buffer.from(identities.join('\n'))),
    slice: { ...slice, sha256: sha256(selected) },
    sideSlice: { ...sideSlice, sha256: sha256(sideSelected),
      prefix: 'restore the two enclosing blocks and read current side/type into the original locals',
      suffix: 'return the supplied owner' },
    suffix: 'close two enclosing blocks and return the supplied owner',
    excluded: 'subsequent fixed-side update and background visibility in cell construction',
    instrumentedSha256: sha256(patched.bytes),
  } };
}

function operations() {
  const result = [];
  const add = (name, ...input) => result.push({ name, input });
  for (const [id, side] of [60, 70, 90, -1, -0, 0, 1, Infinity, -Infinity, NaN]
    .entries()) add(`construct-${id}`, 0, id, floatBits(side));
  add('remove-middle', 1, 4);
  add('remove-head', 1, 0);
  add('remove-tail', 1, 9);
  add('heap-backed-texts-and-independent-caches', 4, 2);
  add('move-registered-middle', 3, 10, 2);
  add('destroy-moved-from-middle', 1, 2);
  add('move-registered-head', 3, 11, 1);
  add('move-registered-tail', 3, 12, 8);
  add('detach-runtime-with-live-cards', 2, 0);
  add('destroy-detached', 1, 3);
  add('move-detached-card', 3, 13, 10);
  add('construct-after-clear', 0, 14, floatBits(70));
  add('destroy-old-detached-after-new-registration', 1, 10);
  add('destroy-registry-before-card', 5, 0);
  add('destroy-card-after-registry', 1, 14);
  for (const id of [1, 5, 6, 7, 8, 11, 12, 13]) add(`cleanup-${id}`, 1, id);
  let seed = 0x52618cae, next = 20;
  const live = new Set();
  const random = () => (seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0);
  for (let index = 0; index < 200; ++index) {
    const pick = random() % 8;
    if (pick <= 2 || !live.size) {
      const id = next++;
      live.add(id);
      add(`mixed-construct-${index}`, 0, id,
        floatBits([60, 70, 90, -1, -0, 0, Infinity, NaN][random() % 8]));
    } else if (pick === 3 || pick === 4) {
      const id = [...live][random() % live.size];
      add(`mixed-prime-${index}`, 4, id);
    } else if (pick === 5) {
      add(`mixed-clear-${index}`, 2, 0);
    } else if (pick === 6) {
      const source = [...live][random() % live.size], id = next++;
      add(`mixed-move-${index}`, 3, id, source);
      add(`mixed-destroy-source-${index}`, 1, source);
      live.delete(source);
      live.add(id);
    } else {
      const id = [...live][random() % live.size];
      add(`mixed-destroy-${index}`, 1, id);
      live.delete(id);
    }
  }
  for (const id of live) add(`final-destroy-${id}`, 1, id);
  add('empty-runtime-clear', 2, 0);
  for (const side of [60, 70, -1, -0, 0, 1e-40, -90, 1e38, Infinity, -Infinity, NaN]) {
    for (const [before, after] of [
      [0, 0], [0, 1], [1, 1], [1, 0x901], [0x901, 0x900],
      [0x900, 0], [0, 0xffff], [0xffff, 1],
    ]) {
      for (let gates = 0; gates < 8; ++gates) {
        const id = next++;
        add('descriptor-construct', 0, id, floatBits(side));
        add('descriptor-initial', 6, id, before);
        add('descriptor-prime-texts', 4, id);
        add('descriptor-cache-gates', 7, id,
          floatBits([16, side * 16 / 60, NaN, -0][gates % 4]), gates);
        add('descriptor-update', 6, id, after);
        add('descriptor-equal-repeat', 6, id, after);
        add('side-sixty-update', 8, id);
        add('side-sixty-equal-repeat', 8, id);
        add('descriptor-destroy', 1, id);
      }
    }
  }
  return result;
}

function execute(command, args, env, input) {
  const run = spawnSync(command, args, { cwd: root, env, input,
    encoding: 'utf8', maxBuffer: 32 * 1024 * 1024 });
  assert.equal(run.status, 0, run.stderr || run.error?.message);
  assert.equal(run.stderr, '');
  return run.stdout;
}

async function observeOriginal(module, steps) {
  const original = await openAccountTextOriginal(module, 'en-US', {
    measurement: { cache: () => true,
      width: (text, font) => text.length * font * 0.5 },
  });
  const { e, view, heap, allocate, assign, get } = original;
  heap()[6244104] = 1;
  for (const offset of [0, 12, 24, 36, 104, 116])
    view().setFloat32(6243872 + offset, 1, true);
  view().setFloat64(6243872 + 168, 1, true);
  view().setUint32(6244100, 9, true);
  heap()[4649505] = 1;
  const cards = new Map(), observations = [];
  const text = at => {
    const allocated = (heap()[at + 31] & 128) !== 0;
    const begin = allocated ? get(at + 20) : at + 20;
    const size = allocated ? get(at + 24) : heap()[at + 31];
    return [Buffer.from(heap().subarray(begin, begin + size)).toString('hex'),
      get(at + 44), get(at + 40), heap()[at + 4], heap()[at + 16]];
  };
  for (const step of steps) {
    const [operation, id, value] = step.input;
    if (operation === 0) {
      assert(!cards.has(id));
      // f538 owns the following interaction child as well. The declared
      // companion is inert; this is not a recovered aggregate constructor.
      const at = allocate(1032) + 8;
      e.observe_construct(at, float(value));
      cards.set(id, at);
    } else if (operation === 1) {
      const at = cards.get(id);
      assert(at);
      e.observe_destroy_cell(at);
      cards.delete(id);
      e.Pf(at - 8);
    } else if (operation === 2 || operation === 5) {
      e.observe_clear(0);
    } else if (operation === 3) {
      assert(!cards.has(id) && cards.has(value));
      const at = allocate(1032) + 8;
      e.observe_move(at, cards.get(value));
      cards.set(id, at);
    } else if (operation === 4) {
      const at = cards.get(id);
      for (const [offset, character] of [[44, 't'], [104, 'q'], [156, 'b']]) {
        assign(at + offset + 20, character.repeat(128));
        heap()[at + offset + 4] = 0;
        e.observe_measure(at + offset);
        heap()[at + offset + 16] = 1;
      }
      heap()[at + 28] = 0;
    } else if (operation === 6) {
      e.observe_descriptor(cards.get(id) - 8, value, 0);
    } else if (operation === 7) {
      const at = cards.get(id), gates = step.input[3];
      view().setUint32(at + 148, value, true);
      heap()[at + 108] = 0;
      if (gates & 1) e.observe_measure(at + 104);
      heap()[at + 120] = Number((gates & 2) !== 0);
      heap()[at + 28] = Number((gates & 4) !== 0);
    } else if (operation === 8) {
      e.observe_side(cards.get(id) - 8, 0, 0);
    }
    const ordered = [];
    let previous = 0;
    for (let node = get(5989548); node; node = get(node + 8)) {
      assert.equal(get(node), 5989544);
      assert.equal(get(node + 4), previous);
      assert(ordered.length <= cards.size, 'Original registry must not cycle');
      const found = [...cards].find(([, at]) => at + 32 === node);
      assert(found, 'Registry points only at a declared live card');
      ordered.push(found[0]);
      previous = node;
    }
    assert.equal(get(5989552), previous);
    assert.equal(get(5989544), ordered.length);
    observations.push({
      name: step.name,
      expected: [ordered, [...cards].sort((a, b) => a[0] - b[0]).map(([key, at]) => [
        key, heap()[at + 8], heap()[at + 9],
        Number(get(at + 32) !== 0), heap()[at], heap()[at + 1],
        get(at + 4), view().getInt32(at + 24, true), heap()[at + 28],
        view().getInt32(at + 96, true), view().getInt32(at + 100, true),
        get(at + 204), get(at + 152), get(at + 92),
        text(at + 44), text(at + 104), text(at + 156),
      ])],
    });
  }
  assert.equal(cards.size, 0);
  return { observations, calls: original.calls };
}

export async function probePetalCard({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = instrument(wasm);
  const steps = operations();
  const original = await observeOriginal(await WebAssembly.compile(patched.bytes), steps);
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-petal-card-'));
  try {
    const env = { ...process.env };
    if (sdk) {
      env.EM_CACHE ??= path.join(root, 'build/client/emscripten-cache');
      env.EM_FROZEN_CACHE ??= '1';
    }
    const compiler = sdk ?? process.env.CXX ?? 'c++';
    const compilerVersion = execute(compiler, ['--version'], env).trim();
    const toolchain = sdk ? await verifyProbeSdk(compiler, compilerVersion, env) : null;
    const executable = path.join(temporary, sdk ? 'candidate.cjs' : 'candidate');
    execute(compiler, ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
      '-fno-exceptions', '-fno-rtti', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', driver, ...sources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const candidate = execute(sdk ? process.execPath : executable,
      sdk ? [executable] : [], env,
      steps.map(step => step.input.join(' ')).join('\n') + '\n')
      .trimEnd().split('\n').map(JSON.parse);
    assert.equal(candidate.length, original.observations.length);
    const mismatches = [];
    for (const [index, row] of original.observations.entries()) {
      row.candidate = candidate[index];
      row.matches = isDeepStrictEqual(row.expected, row.candidate);
      if (!row.matches) mismatches.push(index);
    }
    return {
      schema: 'client.petal-card-lifecycle-differential/2', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain, steps, observations: original.observations,
      originalCalls: original.calls, mismatches,
      candidateSources: await Promise.all([
        ...sources, 'client/ui/petal_card.hpp', driver,
        'tools/client/recovery/petal-card-probe.mjs',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Whole original f466 construction, f432 move and f7241 registry clear execute without code/data changes.',
        'Whole original f538 destroys a cell aggregate, including a following inert interaction child explicitly declared by this fixture.',
        'Constructed defaults, registry order/count/link consistency, move membership, three text owners and independent caches compare.',
        'Heap-backed text fixtures verify standard-library move/release; allocator internals and allocation counts are not compared.',
        'The unchanged descriptor-update slice also checks title dirtiness, side retention and quantity font/cache invalidation.',
        'The unchanged side-setter slice compares the original fixed-60 caller; the general side formula is also checked by candidate core tests.',
        'Raster surfaces, petal resources, tooltip data and global dirty-marking callers remain separate recovery boundaries.',
        'No Inventory page, original pixels, server implementation, external authorization or Ready action supplies semantics.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probePetalCard({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), JSON.stringify(report, null, 2) + '\n',
    { flag: 'wx' });
  console.log(`${report.observations.length} lifecycle states; ${report.mismatches.length} mismatches`);
  if (report.mismatches.length) console.log(report.mismatches.slice(0, 20));
  process.exitCode = report.mismatches.length ? 1 : 0;
}
