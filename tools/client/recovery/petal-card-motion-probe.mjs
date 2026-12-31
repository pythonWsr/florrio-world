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
const source = 'client/ui/petal_card_motion.cpp';
const driver = 'tests/client/petal-card-motion-probe-driver.cpp';
const slices = [
  { name: 'badge', begin: 0x4b8fb, end: 0x4b986 },
  { name: 'quantity', begin: 0x4bff8, end: 0x4c09c },
  { name: 'tooltip', begin: 0x4c1d2, end: 0x4c25b },
];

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
  const typesReader = new Reader(wasm, functions.payload, functions.end);
  const count = typesReader.unsigned(), typesBegin = typesReader.offset;
  const types = Array.from({ length: count }, () => typesReader.unsigned());
  typesReader.done();
  const reader = new Reader(wasm, code.payload, code.end);
  assert.equal(reader.unsigned(), count);
  const bodiesBegin = reader.offset, identities = [];
  let locals;
  for (let index = 0; index < count; ++index) {
    const length = reader.unsigned(), begin = reader.offset;
    reader.take(length);
    identities.push(sha256(wasm.subarray(begin, begin + length)));
    if (index + 362 !== 533) continue;
    const body = new Reader(wasm, begin, begin + length);
    body.vector(item => [item.unsigned(), item.byte()]);
    locals = wasm.subarray(begin, body.offset);
    for (const item of slices)
      assert(item.begin >= body.offset && item.end < begin + length);
  }
  reader.done();
  assert(locals);
  const addedBodies = slices.map(item => {
    const bytes = wasm.subarray(item.begin, item.end);
    assert.equal(bytes[0], 0x44);
    assert.equal(bytes.subarray(-4).toString('hex'),
      item.name === 'tooltip' ? '1338025c' : item.name === 'badge'
        ? '3802cc01' : '38029801');
    return Buffer.concat([locals, bytes, Buffer.from([0x0b])]);
  });
  const replacements = new Map([
    [3, Buffer.concat([leb(count + slices.length),
      wasm.subarray(typesBegin, functions.end),
      ...slices.map(() => leb(types[533 - 362]))])],
    [10, Buffer.concat([leb(count + slices.length),
      wasm.subarray(bodiesBegin, code.end),
      ...addedBodies.flatMap(body => [leb(body.length), body])])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(row => {
    const payload = replacements.get(row.id);
    return payload ? Buffer.concat([Buffer.from([row.id]), leb(payload.length), payload])
      : wasm.subarray(row.start, row.end);
  })]);
  const patched = addFunctionExports(appended, Object.fromEntries(
    slices.map((item, index) => [`observe_${item.name}`, 362 + count + index])));
  assert(WebAssembly.validate(patched.bytes));
  const after = sections(patched.bytes);
  const preservedSections = inventory.filter(row => ![3, 7, 10].includes(row.id))
    .map(row => {
      const updated = after.find(next => next.id === row.id);
      const digest = sha256(wasm.subarray(row.start, row.end));
      assert.equal(sha256(patched.bytes.subarray(updated.start, updated.end)), digest);
      return { section: row.id, sha256: digest };
    });
  const updatedCode = after.find(row => row.id === 10);
  const verifier = new Reader(patched.bytes, updatedCode.payload, updatedCode.end);
  assert.equal(verifier.unsigned(), count + slices.length);
  for (const digest of identities)
    assert.equal(sha256(verifier.take(verifier.unsigned())), digest);
  for (const body of addedBodies)
    assert.deepEqual(verifier.take(verifier.unsigned()), body);
  verifier.done();
  return { bytes: patched.bytes, transformation: {
    kind: 'append-three-contiguous-original-petal-card-motion-slices',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(identities.join('\n'))),
    preservedSections,
    slices: slices.map((item, index) => ({ ...item, function: 533,
      sha256: sha256(wasm.subarray(item.begin, item.end)),
      bodySha256: sha256(addedBodies[index]) })),
    suffix: 'one end opcode per independent slice; no state observation code',
    instrumentedSha256: sha256(patched.bytes),
  } };
}

function bits(value, size = 4) {
  const bytes = Buffer.alloc(size);
  if (size === 4) {
    bytes.writeFloatLE(value);
    return bytes.readUInt32LE();
  }
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString();
}

function double(value) {
  const bytes = Buffer.alloc(8);
  bytes.writeBigUInt64LE(BigInt(value));
  return bytes.readDoubleLE();
}

function scenarios() {
  const cases = [];
  const add = (name, overrides = {}) => cases.push({
    name, reset: true, mask: 7, values: [0, 0, 0].map(value => bits(value)),
    delta: bits(16, 8), badge: true, quantity: 2, secondary: 0, tooltip: true,
    ...overrides,
  });
  const values = [-Infinity, -1, -0, 0, 1e-40, 0.0001, 0.1, 0.5,
    0.9999999403953552, 1, 1.0000001192092896, 2, Infinity, NaN];
  const deltas = [-Infinity, -1000, -1, -0, 0, 1e-320, 1e-30, 1e-6,
    0.016, 16, 100, 1000, Infinity, NaN];
  for (const value of values)
    for (const delta of deltas)
      for (const active of [false, true])
        add(`motion-${value}-${delta}-${active}`, {
          values: [value, value, value].map(value => bits(value)),
          delta: bits(delta, 8), badge: active, quantity: active ? 2 : 1,
          tooltip: active,
        });
  for (const quantity of [-2147483648, -1, 0, 1, 2, 2147483647])
    for (const secondary of [-2147483648, -1, 0, 1, 2, 2147483647])
      for (const mask of [0, 1, 2, 3, 4, 5, 6, 7])
        add(`signed-${quantity}-${secondary}-${mask}`, { quantity, secondary, mask });
  for (const value of [bits(0.0001) - 1, bits(0.0001), bits(0.0001) + 1])
    add(`threshold-${value}`, { values: [value, value, value], delta: bits(0, 8) });
  let seed = 0x52618cae;
  const random = () => (seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0);
  for (let index = 0; index < 256; ++index)
    add(`raw-bits-${index}`, {
      values: [random(), random(), random()], mask: random() % 8,
      delta: bits((random() % 300) - 20, 8),
      badge: !!(random() & 1), tooltip: !!(random() & 1),
      quantity: random() | 0, secondary: random() | 0,
    });
  for (let frame = 0; frame < 360; ++frame)
    add(`sequence-${frame}`, {
      reset: frame === 0, mask: frame >= 100 && frame < 120 ? 0
        : frame >= 200 && frame < 220 ? 2 : 7,
      badge: frame < 70 || frame >= 300,
      quantity: frame < 60 || frame >= 280 ? 2 : 1,
      secondary: frame >= 140 && frame < 160 ? 1 : 0,
      tooltip: frame >= 40 && frame < 80 || frame >= 320,
    });
  return cases;
}

function execute(command, args, env, stdin) {
  const run = spawnSync(command, args, { cwd: root, env,
    stdio: [stdin ?? 'ignore', 'pipe', 'pipe'],
    encoding: 'utf8', maxBuffer: 16 * 1024 * 1024 });
  assert.equal(run.status, 0, run.stderr || run.error?.message);
  assert.equal(run.stderr, '');
  return run.stdout;
}

export async function probePetalCardMotion({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = instrument(wasm);
  const original = await openAccountTextOriginal(
    await WebAssembly.compile(patched.bytes), 'en-US');
  const { e, heap, view, allocate } = original;
  const state = allocate(256), offsets = [204, 152, 92];
  const cases = scenarios(), observations = [], inputs = [];
  for (const item of cases) {
    if (item.reset)
      offsets.forEach((offset, index) =>
        view().setUint32(state + offset, item.values[index], true));
    heap()[state + 16] = Number(item.badge);
    heap()[state + 20] = Number(item.tooltip);
    view().setInt32(state + 96, item.quantity, true);
    view().setInt32(state + 100, item.secondary, true);
    for (const [index, slice] of slices.entries())
      if (item.mask & (1 << index))
        e[`observe_${slice.name}`](state, 0, double(item.delta), 0);
    const expected = offsets.map(offset => view().getUint32(state + offset, true));
    expected.push(...offsets.map(offset =>
      Number(view().getFloat32(state + offset, true) > 0.0001)));
    observations.push({ name: item.name, expected });
    inputs.push([Number(item.reset), item.mask, ...item.values, item.delta,
      Number(item.badge), item.quantity, item.secondary, Number(item.tooltip)].join(' '));
  }
  assert.deepEqual(original.calls, []);
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-petal-card-motion-'));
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
      '-fno-exceptions', '-fno-rtti', '-fno-fast-math', '-ffp-contract=off', '-Iclient',
      driver, source,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const inputPath = path.join(temporary, 'cases.txt');
    await fs.writeFile(inputPath, `${inputs.join('\n')}\n`);
    const input = await fs.open(inputPath, 'r');
    let candidate;
    try {
      candidate = execute(sdk ? process.execPath : executable,
        sdk ? [executable] : [], env, input.fd).trimEnd().split('\n').map(JSON.parse);
    } finally { await input.close(); }
    assert.equal(candidate.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = candidate[index];
      row.matches = row.expected.every((value, field) =>
        value === row.candidate[field] || (field < 3 &&
          (value & 0x7fffffff) > 0x7f800000 &&
          (row.candidate[field] & 0x7fffffff) > 0x7f800000));
      if (!row.matches) mismatches.push(index);
    }
    return {
      schema: 'client.petal-card-motion-differential/1', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain, cases, observations, mismatches,
      originalImports: [], candidateSources: await Promise.all([
        source, 'client/ui/petal_card_motion.hpp', driver,
        'tools/client/recovery/petal-card-motion-probe.mjs',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Three exact contiguous f533 animation slices execute, not the full card renderer.',
        'Original expm1 and nextafter bodies execute; no host import is permitted.',
        'All original bodies and non-function/export/code sections remain unchanged.',
        'Float states compare exact bits except equivalent NaN payloads.',
        'Drawing is interleaved between channels in the original; the candidate exposes separate steps.',
        'Card construction, title fitting, image/cache/badge/quantity/tooltip drawing and page ownership remain unaccepted.',
        'No server source, external request, authorization or gameplay supplies semantics.',
      ],
    };
  } finally { await fs.rm(temporary, { recursive: true, force: true }); }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probePetalCardMotion({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), `${JSON.stringify(report, null, 2)}\n`,
    { flag: 'wx' });
  console.log(`${report.observations.length} frames; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
