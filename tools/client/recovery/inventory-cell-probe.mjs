import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports, sections } from './original-runner.mjs';
import { Reader } from './wasm-inventory.mjs';
import { openAccountTextOriginal } from './account-text-probe.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = ['client/ui/inventory_cell.cpp'];
const driver = 'tests/client/inventory-cell-probe-driver.cpp';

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
  const reader = new Reader(wasm, code.payload, code.end);
  assert.equal(reader.unsigned(), count);
  const bodiesBegin = reader.offset, identities = [];
  let locals;
  for (let index = 0; index < count; ++index) {
    const length = reader.unsigned(), begin = reader.offset;
    reader.take(length);
    identities.push(sha256(wasm.subarray(begin, begin + length)));
    if (index + 362 !== 721) continue;
    const body = new Reader(wasm, begin, begin + length);
    body.vector(item => [item.unsigned(), item.byte()]);
    assert.equal(body.offset, 0x737bf);
    locals = wasm.subarray(begin, body.offset);
  }
  reader.done();
  assert(locals);
  const begin = 0x737bf, end = 0x73aa8;
  assert.equal(wasm.subarray(end - 2, end).toString('hex'), '0440');
  const get = index => Buffer.from([0x20, index]);
  const storeByte = offset => Buffer.concat([Buffer.from([0x3a, 0]), leb(offset)]);
  // The prefix ends inside the draw gate. Only probe-owned bytes follow it.
  const suffix = Buffer.concat([
    get(0), Buffer.from([0x41, 1]), storeByte(954), Buffer.from([0x0b]),
    get(0), Buffer.from([0x41, 1]), storeByte(952),
    get(0), get(12), storeByte(953), Buffer.from([0x0b]),
    get(3), Buffer.from([0x41, 0xb0, 5, 0x6a, 0x24, 0, 0x0b]),
  ]);
  const slice = wasm.subarray(begin, end);
  const body = Buffer.concat([locals, slice, suffix]);
  const replacements = new Map([
    [3, Buffer.concat([leb(count + 1), wasm.subarray(typesBegin, functions.end),
      leb(types[721 - 362])])],
    [10, Buffer.concat([leb(count + 1), wasm.subarray(bodiesBegin, code.end),
      leb(body.length), body])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(row => {
    const payload = replacements.get(row.id);
    return payload ? Buffer.concat([Buffer.from([row.id]), leb(payload.length), payload])
      : wasm.subarray(row.start, row.end);
  })]);
  const patched = addFunctionExports(appended, {
    observe_cell: 362 + count, observe_assign: 415,
  });
  const after = sections(patched.bytes);
  const preservedSections = inventory.filter(row => ![3, 7, 10].includes(row.id))
    .map(row => {
      const next = after.find(item => item.id === row.id);
      const digest = sha256(wasm.subarray(row.start, row.end));
      assert.equal(sha256(patched.bytes.subarray(next.start, next.end)), digest);
      return { section: row.id, sha256: digest };
    });
  const updatedCode = after.find(row => row.id === 10);
  const verifier = new Reader(patched.bytes, updatedCode.payload, updatedCode.end);
  assert.equal(verifier.unsigned(), count + 1);
  for (const digest of identities)
    assert.equal(sha256(verifier.take(verifier.unsigned())), digest);
  verifier.take(verifier.unsigned());
  verifier.done();
  return { bytes: patched.bytes, transformation: {
    kind: 'append-original-inventory-cell-prefix-and-observation-suffix',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(identities.join('\n'))),
    preservedSections,
    slice: { function: 721, begin, end, sha256: sha256(slice),
      suffixSha256: sha256(suffix), bodySha256: sha256(body) },
    instrumentedSha256: sha256(patched.bytes),
  } };
}

function bits(value) {
  const bytes = Buffer.alloc(8);
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString();
}

function number(value) {
  const bytes = Buffer.alloc(8);
  bytes.writeBigUInt64LE(BigInt(value));
  return bytes.readDoubleLE();
}

function scenarios() {
  const cases = [];
  const add = (name, overrides = {}) => cases.push({
    name, reset: true, scale: bits(1), delta: bits(16), rarity: 0,
    stacked: true, present: true,
    owned: Array(10).fill(4), used: Array(10).fill(0),
    matches: Array(10).fill(1), ...overrides,
  });
  for (let rarity = 0; rarity < 10; ++rarity) {
    for (const stacked of [false, true]) {
      for (const scale of [0.79, 0.8, 0.8001, 0.8001000000000001, 0.9, 1, 1.2]) {
        for (const delta of [0, -0, -1, 1e-30, 16, 1000, Infinity, -Infinity, NaN])
          add(`motion-${rarity}-${Number(stacked)}-${scale}-${String(delta)}`,
            { rarity, stacked, scale: bits(scale), delta: bits(delta) });
      }
    }
  }
  for (const scale of [NaN, Infinity, -Infinity, -0]) add(`scale-${scale}`, { scale: bits(scale) });
  for (const present of [false, true])
    for (const match of [0, 1])
      for (const quantity of [0, 1, 2, 0x7fffffff, 0x80000000, 0xffffffff])
        for (const used of [0, 1, 2]) {
          const owned = Array(10).fill(0), reservations = Array(10).fill(0);
          const matches = Array(10).fill(1);
          owned[0] = quantity; reservations[0] = used; matches[0] = match;
          add(`gate-${present}-${match}-${quantity}-${used}`,
            { present, owned, used: reservations, matches });
        }
  for (let selected = 1; selected < 10; ++selected) {
    for (const match of [0, 1]) {
      for (const quantity of [0, 1, 2, 0x7fffffff, 0x80000000, 0xffffffff]) {
        for (const used of [0, 1, 2]) {
          const owned = Array(10).fill(0), reservations = Array(10).fill(0);
          const matches = Array(10).fill(1);
          owned[0] = 2; owned[selected] = quantity;
          reservations[selected] = used; matches[selected] = match;
          add(`higher-${selected}-${match}-${quantity}-${used}`,
            { owned, used: reservations, matches });
        }
      }
    }
  }
  let seed = 0x52618cae;
  const random = () => (seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0);
  for (let index = 0; index < 128; ++index)
    add(`mixed-${index}`, {
      rarity: random() % 10,
      owned: Array.from({ length: 10 }, () => random() % 6),
      used: Array.from({ length: 10 }, () => random() % 4),
      matches: Array.from({ length: 10 }, () => Number(random() % 3 !== 0)),
    });
  for (let frame = 0; frame < 160; ++frame) {
    const owned = Array(10).fill(0), matches = Array(10).fill(1);
    owned[0] = frame >= 90 && frame < 100 ? 0 : 2;
    if (frame < 80 || frame >= 140) owned[9] = 1;
    if (frame >= 100 && frame < 110) matches[0] = 0;
    add(`sequence-${frame}`, {
      reset: frame === 0, owned, matches,
      present: !(frame >= 110 && frame < 120),
      stacked: !(frame >= 120 && frame < 130),
    });
  }
  return cases;
}

function execute(command, args, env, input) {
  const run = spawnSync(command, args, {
    cwd: root, env, input, encoding: 'utf8', maxBuffer: 16 * 1024 * 1024,
  });
  assert.equal(run.status, 0, run.stderr || run.error?.message);
  assert.equal(run.stderr, '');
  return run.stdout;
}

export async function probeInventoryCell({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = instrument(wasm);
  const module = await WebAssembly.compile(patched.bytes);
  const original = await openAccountTextOriginal(module, 'en-US');
  const { e, heap, view, allocate, assign } = original;
  const cell = allocate(960), frame = allocate(32), context = allocate(64);
  const controllers = allocate(384 * 80);
  view().setUint32(frame + 24, context, true);
  view().setUint32(5189052, controllers, true);
  heap()[5440332] = 0;
  assign(5669052, 'hit');
  const cases = scenarios(), observations = [], inputs = [];
  for (const item of cases) {
    if (item.reset) view().setBigUint64(cell + 944, BigInt(item.scale), true);
    for (const at of [cell, cell + 24]) {
      heap()[at] = 1;
      heap()[at + 1] = item.rarity;
    }
    heap()[cell + 26] = Number(item.stacked);
    heap().fill(0, cell + 952, cell + 955);
    heap()[5662544] = Number(item.present);
    let count = 0;
    for (let rarity = 0; rarity < 10; ++rarity) {
      view().setUint32(5650824 + (10 + rarity) * 4, item.owned[rarity], true);
      assign(5669920 + 120 + rarity * 12, item.matches[rarity] ? 'hit' : 'miss');
      for (let index = 0; index < item.used[rarity]; ++index) {
        assert(count < 80);
        const at = controllers + count++ * 384;
        heap()[at] = 1; heap()[at + 1] = rarity; heap()[at + 376] = 2;
      }
    }
    view().setUint32(5189044, count, true);
    view().setBigUint64(frame + 16, BigInt(item.delta), true);
    e.observe_cell(cell, frame);
    observations.push({
      name: item.name,
      expected: [...heap().subarray(cell + 952, cell + 955),
        view().getBigUint64(cell + 944, true).toString()],
    });
    inputs.push([Number(item.reset), item.scale, item.delta, Number(item.stacked),
      item.rarity, Number(item.present), ...item.owned, ...item.used, ...item.matches].join(' '));
  }
  assert.deepEqual(original.calls, []);
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-inventory-cell-'));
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
    const output = execute(sdk ? process.execPath : executable,
      sdk ? [executable] : [], env, `${inputs.join('\n')}\n`)
      .trimEnd().split('\n').map(line => JSON.parse(line));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = output[index];
      row.matches = row.expected.every((value, field) =>
        value === row.candidate[field] || (field === 3 &&
          Number.isNaN(number(value)) && Number.isNaN(number(row.candidate[field]))));
      if (!row.matches) mismatches.push(index);
    }
    return {
      schema: 'client.inventory-cell-scale-differential/1', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain, cases, observations, mismatches,
      candidateSources: await Promise.all([
        ...sources, 'client/ui/inventory_cell.hpp', driver,
        'tools/client/recovery/inventory-cell-probe.mjs',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Exact contiguous f721 prefix executes, not the complete cell renderer or homepage root.',
        'All original function bodies and non-function/export/code sections remain unchanged.',
        'Suffix records eligibility, higher-rarity flag and draw gate, closes the prefix blocks and restores the original stack pointer.',
        'Initialized profile/search caches and controller reservations are declared inputs; unchanged f557 and f581 execute.',
        'Scale compares exact double bits except equivalent NaN payloads; no epsilon tolerance is applied.',
        'The shared card, later quantity reread, input, transforms and lifetime remain unaccepted.',
        'No server implementation, external request, authorization or gameplay supplies semantics.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeInventoryCell({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`${report.observations.length} frames; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
