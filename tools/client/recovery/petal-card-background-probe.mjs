import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports, sections } from './original-runner.mjs';
import { Reader } from './wasm-inventory.mjs';
import { canonicalCommands, floatBits, measuredTextDrawSources } from './measured-text-draw-probe.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/petal-card-background-probe-driver.cpp';
export const petalCardBackgroundSources = [
  'client/ui/petal_card_background.cpp', 'client/ui/rarity_palette.cpp',
  'client/render/vector_icon_cache.cpp', ...measuredTextDrawSources,
];
const identity = [1, 0, 0, 1, 0, 0].map(floatBits);
const slice = { function: 533, begin: 0x475c6, end: 0x48f53 };
const doubleBits = value => {
  const bytes = Buffer.alloc(8);
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString();
};
const float = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(value);
  return bytes.readFloatLE();
};
const double = value => {
  const bytes = Buffer.alloc(8);
  bytes.writeBigUInt64LE(BigInt(value));
  return bytes.readDoubleLE();
};

function leb(value) {
  const bytes = [];
  do {
    const next = value % 128;
    value = Math.floor(value / 128);
    bytes.push(next | (value ? 128 : 0));
  } while (value);
  return Buffer.from(bytes);
}

function instrument(wasm) {
  const inventory = sections(wasm);
  const functions = inventory.find(row => row.id === 3);
  const code = inventory.find(row => row.id === 10);
  const reader = new Reader(wasm, functions.payload, functions.end);
  const count = reader.unsigned(), typesBegin = reader.offset;
  const types = Array.from({ length: count }, () => reader.unsigned());
  reader.done();
  const bodies = new Reader(wasm, code.payload, code.end);
  assert.equal(bodies.unsigned(), count);
  const bodiesBegin = bodies.offset, identities = [];
  let locals;
  for (let index = 0; index < count; ++index) {
    const length = bodies.unsigned(), begin = bodies.offset;
    bodies.take(length);
    identities.push(sha256(wasm.subarray(begin, begin + length)));
    if (index + 362 !== slice.function) continue;
    const body = new Reader(wasm, begin, begin + length);
    body.vector(item => [item.unsigned(), item.byte()]);
    assert.equal(body.offset, slice.begin);
    locals = wasm.subarray(begin, body.offset);
  }
  bodies.done();
  const selected = wasm.subarray(slice.begin, slice.end);
  assert.equal(selected.subarray(0, 10).toString('hex'), '230041b0056b22042400');
  assert.equal(selected.at(-1), 0x0b);
  // The unchanged original prefix allocates its own stack frame. Only the
  // observation return releases that frame before omitting later card layers.
  const finish = Buffer.from([0x0b, 0x20, 4, 0x41, 0xb0, 5, 0x6a, 0x24, 0, 0x0b]);
  const body = Buffer.concat([locals, selected, finish]);
  const replacement = new Map([
    [3, Buffer.concat([leb(count + 1), wasm.subarray(typesBegin, functions.end),
      leb(types[slice.function - 362])])],
    [10, Buffer.concat([leb(count + 1), wasm.subarray(bodiesBegin, code.end),
      leb(body.length), body])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(row => {
    const payload = replacement.get(row.id);
    return payload ? Buffer.concat([Buffer.from([row.id]), leb(payload.length), payload])
      : wasm.subarray(row.start, row.end);
  })]);
  const patched = addFunctionExports(appended, {
    observe_card_background: 362 + count, observe_card_shape: 653,
    observe_release_surface: 409,
  });
  new WebAssembly.Module(patched.bytes);
  const next = sections(patched.bytes);
  const preservedSections = inventory.filter(row => ![3, 7, 10].includes(row.id))
    .map(row => {
      const after = next.find(item => item.id === row.id);
      const digest = sha256(wasm.subarray(row.start, row.end));
      assert.equal(sha256(patched.bytes.subarray(after.start, after.end)), digest);
      return { section: row.id, sha256: digest };
    });
  const verified = next.find(row => row.id === 10);
  const verify = new Reader(patched.bytes, verified.payload, verified.end);
  assert.equal(verify.unsigned(), count + 1);
  for (const digest of identities)
    assert.equal(sha256(verify.take(verify.unsigned())), digest);
  assert.deepEqual(verify.take(verify.unsigned()), body);
  verify.done();
  return { bytes: patched.bytes, transformation: {
    kind: 'append-unchanged-original-card-frame-and-background-prefix',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(identities.join('\n'))),
    preservedSections, slice: { ...slice, sha256: sha256(selected) },
    observationReturn: finish.toString('hex'), instrumentedSha256: sha256(patched.bytes),
  } };
}

function frame(changes = {}) {
  return {
    shape: false, enabled: true, direct: false, type: 1, rarity: 0,
    side: floatBits(70), mode: false, grayscale: false, tint: [0, 0, 0, 0],
    composite: 0, join: false, dirty: true, compose: false,
    alpha: doubleBits(1), line: floatBits(3), invalidate: 0,
    local: identity, parent: identity, densityParent: identity,
    synchronized: [11, 12, 13, 14, 15, 16].map(floatBits),
    fill: [1, 2, 3], stroke: [4, 5, 6], ...changes,
  };
}

function scenarios() {
  const cases = [], add = (name, frames) => cases.push({ name, frames });
  for (const direct of [false, true])
    for (const grayscale of [false, true])
      for (const type of [0, 1])
        for (let rarity = 0; rarity < 10; ++rarity)
          add(`palette-${direct}-${grayscale}-${type}-${rarity}`, [
            frame({ direct, grayscale, type, rarity }),
            frame({ direct, grayscale, type, rarity }),
          ]);
  for (const side of [-Infinity, -70, -0, 0, 1e-30, 0.4268292486667633,
    0.4268292784690857, 70, 140, 1e20, Infinity, NaN])
    for (const direct of [false, true])
      add(`side-${side}-${direct}`, [frame({ side: floatBits(side), direct })]);
  for (const alpha of [-Infinity, -1, -0, 0, 0.5, 0.9999999999999999, 1, 2, Infinity, NaN])
    for (const direct of [false, true])
      for (const equal of [false, true])
        add(`alpha-${alpha}-${direct}-${equal}`, [frame({
          alpha: doubleBits(alpha), direct, tint: equal ? [0, 0, 0, 255] : [0, 0, 0, 0],
        })]);
  for (const strength of [0, 1, 2, 127, 128, 254, 255])
    for (const direct of [false, true])
      for (const composite of [0, 2, 7, 16])
        add(`tint-${strength}-${direct}-${composite}`, [frame({
          direct, composite, tint: [20, 40, 60, strength],
        }), frame({ direct, composite, tint: [255, 0, 128, strength] })]);
  for (const side of [-Infinity, -70, -0, 0, 1e-30, 70, 140, 1e20, Infinity, NaN])
    for (const equal of [false, true])
      for (const alpha of [0.5, 1])
        add(`shape-${side}-${equal}-${alpha}`, [frame({
          shape: true, side: floatBits(side), alpha: doubleBits(alpha),
          fill: equal ? [4, 5, 6] : [1, 2, 3],
        })]);
  for (const local of [
    [2, -3, 0.25, 4, 11, -17], [-0, 0, -0, 0, -0, 0],
    ...Array.from({ length: 6 }, (_, channel) =>
      [Infinity, -Infinity, NaN].map(value =>
        [1, 2, 3, 4, 5, 6].map((item, index) => channel === index ? value : item))).flat(),
  ])
    for (const direct of [false, true])
      for (const compose of [false, true])
        add(`affine-${local.map(floatBits)}-${direct}-${compose}`, [frame({
          direct, compose, local: local.map(floatBits),
          parent: [2, -3, 0.25, 4, 11, -17].map(floatBits),
          densityParent: [3, 0.25, -2, 1, 7, 13].map(floatBits),
        })]);
  add('density-and-mode-reuse', [70, 65, 75, 100, 85, 300, 299, 70].map((side, index) =>
    frame({ side: floatBits(side), mode: index >= 4, grayscale: index >= 6 })));
  for (const ratio of [0.8333, 1 / 1.4286, 1 / 1.1, 1, 1.1, 1.4286]) {
    const base = floatBits(70 * ratio);
    for (const side of [base - 1, base, base + 1])
      add(`density-boundary-${ratio}-${side}`, [
        frame(), frame({ side }), frame({ side: floatBits(210) }), frame({ side }),
      ]);
  }
  for (const grayscale of [false, true])
    add(`mode-releases-live-entries-${grayscale}`, [
      frame({ grayscale }), frame({ grayscale, side: floatBits(300) }),
      frame({ grayscale, mode: true }), frame({ grayscale, mode: false }),
      frame({ grayscale, enabled: false, mode: true }),
      frame({ grayscale, mode: true }),
    ]);
  add('stable-compaction-and-surface-reuse', [
    frame(), frame({ side: floatBits(300) }), frame({ side: floatBits(1000) }),
    frame({ side: floatBits(300), invalidate: 1 }),
    frame({ side: floatBits(1000), invalidate: 2 }), frame(),
  ]);
  add('category-shared-lifetime', [
    ...Array.from({ length: 10 }, (_, rarity) => frame({ rarity })),
    frame({ type: 0 }), frame({ grayscale: true }), frame({ rarity: 0, invalidate: 1 }),
    frame({ rarity: 0 }), frame({ rarity: 1 }),
  ]);
  for (const enabled of [false, true])
    for (const join of [false, true])
      for (const dirty of [false, true])
        add(`flags-${enabled}-${join}-${dirty}`, [frame({ enabled, join, dirty })]);
  return cases;
}

async function open(module) {
  let e, clock = 100;
  const hostCalls = [], imports = {};
  for (const item of WebAssembly.Module.imports(module)) {
    imports[item.module] ??= {};
    imports[item.module][item.name] = (...args) => {
      hostCalls.push([item.module, item.name, ...args]);
      if (item.module === 'a' && item.name === 'Ka') {
        const bytes = new Uint8Array(e.Nf.buffer);
        bytes.copyWithin(args[0], args[1], args[1] + args[2]);
        return 0;
      }
      if (item.module === 'a' && item.name === 'a') {
        if (args[0] === 4614591) return 0;
        if (args[0] === 4614215) return 1;
      }
      if (item.module === 'a' && item.name === 'c' && args[0] === 4614279)
        return clock++;
      throw new Error(`Undeclared card background import ${item.module}.${item.name}(${args})`);
    };
  }
  e = (await WebAssembly.instantiate(module, imports)).exports;
  const heap = () => new Uint8Array(e.Nf.buffer), view = () => new DataView(e.Nf.buffer);
  const put = (at, value) => view().setUint32(at, value >>> 0, true);
  const get = at => view().getUint32(at, true);
  const allocate = size => {
    const pointer = e.Qf(size);
    heap().fill(0, pointer, pointer + size);
    return pointer;
  };
  const card = allocate(256), canvas = allocate(256);
  put(4648956, 1);
  const observe = item => {
    heap().fill(0, canvas, canvas + 256);
    for (const [offset, affine] of [[0, item.local], [24, item.synchronized],
      [80, item.densityParent], [104, item.parent]])
      affine.forEach((value, index) => put(canvas + offset + index * 4, value));
    heap()[canvas + 48] = Number(item.dirty);
    heap()[canvas + 56] = Number(item.join);
    put(canvas + 60, item.line);
    heap().set(item.fill, canvas + 64);
    heap().set(item.stroke, canvas + 67);
    heap()[canvas + 144] = Number(item.compose);
    view().setBigUint64(canvas + 168, BigInt(item.alpha), true);
    heap()[canvas + 177] = item.composite;
    heap()[canvas + 192] = Number(item.grayscale);
    heap().set(item.tint, canvas + 216);
    put(canvas + 228, 77);
    heap()[card + 1] = Number(item.enabled);
    put(card + 4, item.side);
    heap()[card + 8] = item.type;
    heap()[card + 9] = item.rarity;
    heap()[4649505] = Number(item.mode);
    put(4648944, 0);
    if (item.invalidate) {
      for (let category = 0; category < 12; ++category) {
        const cache = 5634720 + category * 32, start = get(cache + 8);
        for (let index = 0; index < get(cache); ++index) {
          const at = start + index * 240;
          if (get(at + 228) !== item.invalidate) continue;
          // Explicit external eviction fixture; the LRU policy is outside
          // this renderer's acceptance boundary.
          const previous = get(at + 200), next = get(at + 196);
          if (previous) put(previous + 196, next);
          else if (get(4648936) === at) put(4648936, next);
          if (next) put(next + 200, previous);
          put(at + 196, 0);
          put(at + 200, 0);
          e.observe_release_surface(item.invalidate);
          put(at + 228, 0xffffffff);
          put(4648932, get(4648932) - 1);
        }
      }
    }
    if (item.shape) e.observe_card_shape(canvas, float(item.side));
    else e.observe_card_background(card, canvas, 0, Number(item.direct));
    const affine = offset => Array.from({ length: 6 }, (_, index) => get(canvas + offset + index * 4));
    const categories = Array.from({ length: 12 }, (_, category) => {
      const cache = 5634720 + category * 32, start = get(cache + 8);
      return Array.from({ length: get(cache) }, (_, index) => {
        const at = start + index * 240, surface = get(at + 228);
        return [surface, get(at + 232), get(at + 220), get(at + 224),
          heap()[at + 236], Number(surface !== 0xffffffff)];
      });
    });
    return [Buffer.from(heap().subarray(get(4648952), get(4648952) + get(4648944))).toString('hex'),
      affine(0), affine(24), heap()[canvas + 48], heap()[canvas + 56], get(canvas + 60),
      Array.from(heap().subarray(canvas + 64, canvas + 67)),
      Array.from(heap().subarray(canvas + 67, canvas + 70)), heap()[canvas + 177], categories];
  };
  return { observe, hostCalls };
}

function execute(command, args, env, stdin) {
  const result = spawnSync(command, args, { cwd: root, env,
    stdio: [stdin ?? 'ignore', 'pipe', 'pipe'], encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

const equalFloat = (left, right) => left === right ||
  ((left & 0x7fffffff) > 0x7f800000 && (right & 0x7fffffff) > 0x7f800000);

function matches(left, right) {
  return canonicalCommands(left[0]) === canonicalCommands(right[0]) &&
    [1, 2].every(index => left[index].every((value, channel) =>
      equalFloat(value, right[index][channel]))) &&
    [3, 4, 8].every(index => left[index] === right[index]) &&
    equalFloat(left[5], right[5]) &&
    JSON.stringify(left.slice(6, 8)) === JSON.stringify(right.slice(6, 8)) &&
    JSON.stringify(left[9]) === JSON.stringify(right[9]);
}

export async function probePetalCardBackground({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = instrument(wasm), module = await WebAssembly.compile(patched.bytes);
  const cases = scenarios(), observations = [], hostCalls = [];
  for (const item of cases) {
    const original = await open(module);
    for (const [frame, row] of item.frames.entries())
      observations.push({ name: item.name, frame, expected: original.observe(row) });
    hostCalls.push({ name: item.name, calls: original.hostCalls });
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-card-background-'));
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
      '-Wno-unknown-attributes', '-fno-exceptions', '-fno-rtti',
      '-fno-fast-math', '-ffp-contract=off', '-Iclient', driver, ...petalCardBackgroundSources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const inputPath = path.join(temporary, 'cases.txt');
    await fs.writeFile(inputPath, cases.flatMap(item => [
      item.frames.length, ...item.frames.map(row => [
        Number(row.shape), Number(row.enabled), Number(row.direct), row.type, row.rarity,
        row.side, Number(row.mode), Number(row.grayscale), ...row.tint, row.composite,
        Number(row.join), Number(row.dirty), Number(row.compose), row.alpha, row.line,
        row.invalidate, ...row.local, ...row.parent, ...row.densityParent,
        ...row.synchronized, ...row.fill, ...row.stroke,
      ].join(' ')),
    ]).join('\n') + '\n');
    const input = await fs.open(inputPath, 'r');
    let candidate;
    try {
      candidate = execute(sdk ? process.execPath : executable, sdk ? [executable] : [],
        env, input.fd).trimEnd().split('\n').map(JSON.parse);
    } finally { await input.close(); }
    assert.equal(candidate.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = candidate[index];
      row.matches = matches(row.expected, row.candidate);
      if (!row.matches) mismatches.push(index);
    }
    return {
      schema: 'client.petal-card-background-differential/1', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain, cases, observations, mismatches, hostCalls,
      candidateSources: await Promise.all([...petalCardBackgroundSources, driver,
        'client/ui/petal_card_background.hpp',
        'tools/client/recovery/petal-card-background-probe.mjs',
      ].map(async file => ({ path: file, sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'All original functions and data remain unchanged; an appended observation executes f533 frame/background prefix or whole f653.',
        'Explicit typed fixtures supply descriptor, side, parent state and renderer capability; no current server behavior supplies semantics.',
        'Shared global LRU timestamps and eviction policy are not accepted; explicit owner invalidation is exercised.',
        'The original logical bounds are fixed at -41,-41,41,41; no unrelated mutable cache configuration is exposed.',
        'NaN payloads are equivalent; all other float bits, command order, colors and retained category entries compare.',
        'This does not accept the Inventory page, live petal renderer, tooltip, browser pixels, authorization or Ready gameplay.',
      ],
    };
  } finally { await fs.rm(temporary, { recursive: true, force: true }); }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probePetalCardBackground({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), `${JSON.stringify(report, null, 2)}\n`,
    { flag: 'wx' });
  console.log(`${report.cases.length} scenarios / ${report.observations.length} background draws; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
