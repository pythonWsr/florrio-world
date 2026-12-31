import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports, sections } from './original-runner.mjs';
import { Reader } from './wasm-inventory.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const source = 'client/ui/petal_card_title.cpp';
const driver = 'tests/client/petal-card-title-probe-driver.cpp';
export const petalCardTitleSources = [
  source, 'client/render/text_measurement.cpp',
  'client/core/localization.cpp', 'client/core/localization_format.cpp',
  'client/core/localization_data.cpp', 'client/core/content_keys.cpp',
  'client/core/numeric_format.cpp',
];
const slice = { function: 533, begin: 0x4b6a5, end: 0x4b767 };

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
  const bytes = wasm.subarray(slice.begin, slice.end);
  assert.equal(bytes.subarray(0, 7).toString('hex'), '2000412c6a2103');
  assert.equal(bytes.subarray(-4).toString('hex'), '0d000b0b');
  // The slice includes the original enclosing block's end; recreate that block
  // so the loop's existing br_if 1 remains unchanged.
  const body = Buffer.concat([locals, Buffer.from([0x02, 0x40]), bytes, Buffer.from([0x0b])]);
  const replacements = new Map([
    [3, Buffer.concat([leb(count + 1), wasm.subarray(typesBegin, functions.end),
      leb(types[slice.function - 362])])],
    [10, Buffer.concat([leb(count + 1), wasm.subarray(bodiesBegin, code.end),
      leb(body.length), body])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(row => {
    const payload = replacements.get(row.id);
    return payload ? Buffer.concat([Buffer.from([row.id]), leb(payload.length), payload])
      : wasm.subarray(row.start, row.end);
  })]);
  const patched = addFunctionExports(appended, {
    observe_fit: 362 + count, observe_assign: 415, observe_measure: 389,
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
  assert.equal(verifier.unsigned(), count + 1);
  for (const digest of identities)
    assert.equal(sha256(verifier.take(verifier.unsigned())), digest);
  assert.deepEqual(verifier.take(verifier.unsigned()), body);
  verifier.done();
  return { bytes: patched.bytes, transformation: {
    kind: 'append-contiguous-original-petal-card-title-fit-slice',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(identities.join('\n'))),
    preservedSections, slice: { ...slice, sha256: sha256(bytes) },
    prefix: 'original locals plus one enclosing void block',
    suffix: 'one function-end opcode; no rewritten branches or observation code',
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

function number(value, size = 4) {
  const bytes = Buffer.alloc(size);
  if (size === 4) {
    bytes.writeUInt32LE(value);
    return bytes.readFloatLE();
  }
  bytes.writeBigUInt64LE(BigInt(value));
  return bytes.readDoubleLE();
}

function scenarios() {
  const cases = [];
  const add = (name, changes = {}) => cases.push({
    name, cache: true, prime: false, mode: 0, repeats: 1,
    side: bits(70), font: bits(14), ratio: bits(0.12), value: bits(0.5, 8),
    text: Buffer.from('Basic').toString('hex'), ...changes,
  });
  for (const cache of [false, true])
    for (const prime of [false, true])
      for (const side of [-Infinity, -70, -1, -0, 0, 1, 35, 69.99999, 70,
        70.00001, 140, 1e20, Infinity, NaN])
        for (const length of [0, 1, 8, 9, 10, 16, 40, 100])
          add(`sizes-${cache}-${prime}-${side}-${length}`, { cache, prime,
            side: bits(side), text: Buffer.alloc(length, 120).toString('hex') });
  for (const ratio of [-Infinity, -1e20, -1, -0, 0, 0.12, 0.5,
    0.99999994, 1, 1e20, Infinity, NaN])
    for (const font of [-Infinity, -1, -0, 0, 6, 14, 28, Infinity, NaN])
      for (const prime of [false, true])
        add(`outline-${ratio}-${font}-${prime}`, {
          ratio: bits(ratio), font: bits(font), prime,
          text: Buffer.from('Longer title').toString('hex'),
        });
  for (const value of [-Infinity, -1, -0, 0, 59.499996185302734, 59.5,
    59.500003814697266, 60, 1e20, Infinity, NaN])
    for (const cache of [false, true])
      for (const prime of [false, true])
        add(`fixed-${value}-${cache}-${prime}`, {
          mode: 1, value: bits(value, 8), ratio: bits(0), cache, prime });
  for (const text of ['\0x', '\u73a9\u5bb6', '\ud83c\udf38title', 'x'.repeat(256)])
    for (const cache of [false, true])
      add(`continuous-${Buffer.from(text).toString('hex')}-${cache}`, {
        cache, repeats: 4, text: Buffer.from(text).toString('hex'),
      });
  return cases;
}

async function open(module) {
  let e, current;
  const imports = {}, calls = [];
  const heap = () => new Uint8Array(e.Nf.buffer);
  const view = () => new DataView(e.Nf.buffer);
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      assert.equal(entry.module, 'a');
      if (entry.name === 'Ka') {
        const [destination, source, length] = args;
        assert(destination >= 0 && source >= 0 && length >= 0);
        assert(destination + length <= heap().length && source + length <= heap().length);
        heap().copyWithin(destination, source, source + length);
        return destination;
      }
      if (entry.name === 'a' && args[0] === 4614591) return Number(current.cache);
      assert.equal(entry.name, 'c', `Unexpected title-fit import ${entry.name}`);
      assert.equal(args[0], 4614462);
      const at = args[2];
      const font = view().getFloat64(at, true);
      const pointer = view().getUint32(at + 8, true);
      const length = view().getUint32(at + 12, true);
      const actual = Buffer.from(heap().subarray(pointer, pointer + length)).toString('hex');
      assert.equal(actual, current.text);
      const value = number(current.value, 8);
      const width = current.mode ? value : length * font * value;
      calls.push([bits(font), bits(width, 8)]);
      return width;
    };
  }
  ({ exports: e } = await WebAssembly.instantiate(module, imports));
  const allocate = size => {
    const at = e.Qf(Math.max(size, 16));
    assert(at > 0 && at + size <= heap().length);
    heap().fill(0, at, at + size);
    return at;
  };
  const state = allocate(256);
  // Same initialized typed measurement surface used by the retained text probes.
  heap()[6244104] = 1;
  for (const offset of [0, 12, 24, 36, 104, 116])
    view().setFloat32(6243872 + offset, 1, true);
  view().setFloat64(6243872 + 168, 1, true);
  view().setUint32(6244100, 9, true);
  const start = item => {
    current = item;
    const text = Buffer.from(item.text, 'hex');
    const source = allocate(text.length);
    heap().set(text, source);
    e.observe_assign(state + 64, source, text.length);
    e.Pf(source);
    view().setUint32(state + 4, item.side, true);
    view().setUint32(state + 88, item.font, true);
    view().setUint32(state + 84, item.ratio, true);
    heap()[state + 48] = 0;
    heap()[state + 60] = 1;
    heap()[4649505] = Number(item.cache);
    if (item.prime) e.observe_measure(state + 44);
  };
  const observe = () => {
    calls.length = 0;
    view().setUint32(4648944, 0, true);
    e.observe_fit(state, 0, 0, 0);
    return [view().getUint32(state + 88, true),
      heap()[state + 48], heap()[state + 60], structuredClone(calls)];
  };
  return { start, observe };
}

function execute(command, args, env, stdin) {
  const result = spawnSync(command, args, { cwd: root, env,
    stdio: [stdin ?? 'ignore', 'pipe', 'pipe'],
    encoding: 'utf8', maxBuffer: 32 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function equal(left, right) {
  if (Array.isArray(left))
    return Array.isArray(right) && left.length === right.length &&
      left.every((item, index) => equal(item, right[index]));
  if (left === right) return true;
  if (typeof left === 'number' && typeof right === 'number')
    return (left & 0x7fffffff) > 0x7f800000 &&
      (right & 0x7fffffff) > 0x7f800000;
  if (typeof left === 'string' && typeof right === 'string') {
    const nan = value => (BigInt(value) & 0x7fffffffffffffffn) > 0x7ff0000000000000n;
    return nan(left) && nan(right);
  }
  return false;
}

export async function probePetalCardTitle({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = instrument(wasm);
  const original = await open(await WebAssembly.compile(patched.bytes));
  const cases = scenarios(), observations = [];
  for (const item of cases) {
    original.start(item);
    for (let repeat = 0; repeat < item.repeats; ++repeat)
      observations.push({ name: item.name, repeat, expected: original.observe() });
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-petal-card-title-'));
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
      driver, ...petalCardTitleSources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const inputPath = path.join(temporary, 'cases.txt');
    await fs.writeFile(inputPath, cases.map(item => [
      Number(item.cache), Number(item.prime), item.mode, item.repeats,
      item.side, item.font, item.ratio, item.value, `+${item.text}`,
    ].join(' ')).join('\n') + '\n');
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
      row.matches = equal(row.expected, row.candidate);
      if (!row.matches) mismatches.push(index);
    }
    return {
      schema: 'client.petal-card-title-differential/1', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain, cases, observations, mismatches,
      candidateSources: await Promise.all([
        ...petalCardTitleSources, 'client/ui/petal_card_title.hpp',
        driver, 'tools/client/recovery/petal-card-title-probe.mjs',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Only the exact original title-fitting loop executes, not translation, dirty/visible gates, placement or drawing.',
        'Both targets receive the same declared typed measurement host, not real browser font widths.',
        'Original f389 and standard string ownership execute unchanged with an initialized measurement surface.',
        'Float/double bits compare exactly except equivalent NaN payloads; call order and both cache gates compare.',
        'No server source, external request, authorization or gameplay supplies semantics.',
      ],
    };
  } finally { await fs.rm(temporary, { recursive: true, force: true }); }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probePetalCardTitle({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), `${JSON.stringify(report, null, 2)}\n`,
    { flag: 'wx' });
  console.log(`${report.observations.length} fits; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
