import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { sections } from './original-runner.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';
import { Reader } from './wasm-inventory.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = ['tests/client/snapshot-playback-probe-driver.cpp',
  'client/browser/snapshot_playback.cpp'];
const candidateFiles = [...sources, 'client/browser/snapshot_playback.hpp'];
const identities = () => Promise.all(candidateFiles.map(async file => ({
  path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
})));
const range = [0x136aa5, 0x136b57];

function leb(value) {
  const output = [];
  do {
    const next = value % 128;
    value = Math.floor(value / 128);
    output.push(next | (value ? 128 : 0));
  } while (value);
  return Buffer.from(output);
}

function instrument(bytes) {
  const inventory = sections(bytes);
  const section = id => {
    const found = inventory.find(item => item.id === id);
    assert(found);
    return found;
  };
  const functions = section(3), code = section(10), exports = section(7);
  const functionReader = new Reader(bytes, functions.payload, functions.end);
  const count = functionReader.unsigned(), typesBegin = functionReader.offset;
  const types = Array.from({ length: count }, () => functionReader.unsigned());
  const reader = new Reader(bytes, code.payload, code.end);
  assert.equal(reader.unsigned(), count);
  const bodiesBegin = reader.offset, hashes = [];
  let locals;
  for (let index = 0; index < count; ++index) {
    const size = reader.unsigned(), begin = reader.offset;
    reader.take(size);
    hashes.push(sha256(bytes.subarray(begin, begin + size)));
    if (index + 362 !== 1568) continue;
    assert.equal(begin, 0x136a8e);
    const body = new Reader(bytes, begin, begin + size);
    assert.deepEqual(body.vector(item => [item.unsigned(), item.byte()]),
      [[30, 0x7f], [3, 0x7d], [5, 0x7e], [3, 0x7c]]);
    assert.equal(body.offset, 0x136a97);
    locals = bytes.subarray(begin, body.offset);
  }
  reader.done();
  assert(locals);
  const body = Buffer.concat([
    locals,
    Buffer.from([0x20, 0, 0x2b, 3, ...leb(1872), 0x21, 41]),
    bytes.subarray(...range),
    Buffer.from([0x20, 0, 0x41, 1, 0x3a, 0, ...leb(1880),
      0x20, 0, 0x20, 40, 0x39, 3, ...leb(1888),
      0x0b, 0x0b, 0x0b]),
  ]);
  const exportReader = new Reader(bytes, exports.payload, exports.end);
  const exportCount = exportReader.unsigned(), exportsBegin = exportReader.offset;
  const name = Buffer.from('observe_snapshot_playback');
  const addition = Buffer.concat([leb(name.length), name, Buffer.from([0]),
    leb(362 + count)]);
  const replacements = new Map([
    [3, Buffer.concat([leb(count + 1), bytes.subarray(typesBegin, functions.end),
      leb(types[1568 - 362])])],
    [7, Buffer.concat([leb(exportCount + 1), bytes.subarray(exportsBegin, exports.end),
      addition])],
    [10, Buffer.concat([leb(count + 1), bytes.subarray(bodiesBegin, code.end),
      leb(body.length), body])],
  ]);
  const patched = Buffer.concat([bytes.subarray(0, 8), ...inventory.map(item => {
    const payload = replacements.get(item.id);
    return payload ? Buffer.concat([Buffer.from([item.id]), leb(payload.length), payload])
      : bytes.subarray(item.start, item.end);
  })]);
  const after = sections(patched);
  const preservedSections = inventory.filter(item => !replacements.has(item.id)).map(item => {
    const next = after.find(row => row.id === item.id);
    assert(next);
    const digest = sha256(bytes.subarray(item.start, item.end));
    assert.equal(sha256(patched.subarray(next.start, next.end)), digest);
    return { section: item.id, sha256: digest };
  });
  const nextCode = after.find(item => item.id === 10);
  const verifier = new Reader(patched, nextCode.payload, nextCode.end);
  assert.equal(verifier.unsigned(), count + 1);
  for (const digest of hashes)
    assert.equal(sha256(verifier.take(verifier.unsigned())), digest);
  return { bytes: patched, transformation: {
    kind: 'append-unchanged-snapshot-playback-prefix',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(hashes.join('\n'))),
    instrumentedSha256: sha256(patched), preservedSections,
    slice: { function: 1568, begin: range[0], end: range[1],
      sha256: sha256(bytes.subarray(...range)) },
    observerBodySha256: sha256(body),
    fixtureSetup: [
      'Wrapper supplies declared frame_now as original local41, avoiding browser-clock or transport execution.',
      'The original outer block and loop are preserved; after one successful scheduling decision a separate fixture result is stored.',
      'All original queue-count, threshold, time-update and branch instructions in the copied prefix are unchanged.',
      'Original object offsets and fixture-only result storage exist only in this analysis harness.',
    ],
  } };
}

function doubleBits(value) {
  const bytes = Buffer.alloc(8);
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString(16).padStart(16, '0');
}

function normalize(bits) {
  if (bits.length !== 16) return bits;
  const number = BigInt(`0x${bits}`);
  return (number & 0x7ff0000000000000n) === 0x7ff0000000000000n &&
    (number & 0xfffffffffffffn) ? 'nan' : bits;
}

function cases() {
  const rows = [];
  const add = (name, active, applied, queued, now) => rows.push({
    name, active, queued,
    applied: typeof applied === 'string' ? applied : doubleBits(applied),
    now: typeof now === 'string' ? now : doubleBits(now),
  });
  const values = [0, -0, 1, -1, 1000, 1e20, -1e20, Infinity, -Infinity,
    NaN, Number.MIN_VALUE, -Number.MIN_VALUE];
  for (const active of [false, true]) for (const queued of [
    0, 1, 2, 3, 4, 20, 0x7fffffff, 0x80000000, 0xffffffff,
  ]) for (const applied of values) for (const now of values)
    add(`numeric-${active}-${queued}-${doubleBits(applied)}-${doubleBits(now)}`,
      active, applied, queued, now);
  for (const now of [
    '4048f99999999999', '4048f9999999999a', '4048f9999999999b',
    doubleBits(50), doubleBits(100), doubleBits(150), doubleBits(151),
  ]) for (const queued of [1, 2, 3, 4])
    add(`threshold-${now}-${queued}`, true, 0, queued, now);
  let seed = 0x1568aa5;
  const random = () => {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    return seed;
  };
  for (let index = 0; index < 600; ++index) {
    const applied = (random() % 1000000 - 500000) / 8;
    add(`random-${index}`, random() % 3 !== 0, applied, random() % 32,
      applied + (random() % 4000 - 2000) / 8);
  }
  return rows;
}

async function originalObservations() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = instrument(wasm), module = await WebAssembly.compile(patched.bytes);
  const imports = {}, hostCalls = [];
  for (const item of WebAssembly.Module.imports(module)) {
    assert.equal(item.kind, 'function');
    imports[item.module] ??= {};
    imports[item.module][item.name] = (...args) => {
      hostCalls.push({ name: `${item.module}.${item.name}`, args: args.map(String) });
      throw new Error(`Undeclared snapshot playback import ${item.module}.${item.name}`);
    };
  }
  const { exports: e } = await WebAssembly.instantiate(module, imports);
  const state = e.Qf(1904);
  assert(state > 0);
  const view = () => new DataView(e.Nf.buffer);
  const bits = offset => view().getBigUint64(state + offset, true)
    .toString(16).padStart(16, '0');
  const observations = [], commands = [];
  const observe = row => {
    view().setUint8(state + 1864, Number(row.active));
    view().setBigUint64(state + 1856, BigInt(`0x${row.applied}`), true);
    view().setUint32(state + 1840, row.queued, true);
    view().setBigUint64(state + 1872, BigInt(`0x${row.now}`), true);
    view().setUint8(state + 1880, 0);
    view().setBigUint64(state + 1888, 0n, true);
    e.observe_snapshot_playback(state);
    const expected = [String(view().getUint8(state + 1880)),
      String(view().getUint8(state + 1864)), bits(1856), bits(1888)];
    observations.push({ ...row, expected });
    commands.push(`${Number(row.active)} ${row.applied} ${row.queued} ${row.now}`);
    return expected;
  };
  for (const row of cases()) observe(row);
  let previous = ['0', '0', doubleBits(0), doubleBits(0)], queued = 0;
  for (let index = 0; index < 360; ++index) {
    if (index % 5 === 0) queued += [1, 4, 10, 0][Math.floor(index / 5) % 4];
    const now = doubleBits(1000 + index * [8, 16, 33, 40][index % 4]);
    for (let step = 0; step < 50; ++step) {
      previous = observe({ name: `frame-sequence-${index}-${step}`,
        active: previous[1] === '1', applied: previous[2], queued, now });
      if (previous[0] === '0') break;
      --queued;
    }
  }
  e.Pf(state);
  assert.deepEqual(hostCalls, []);
  return { transformation: patched.transformation, observations, commands, hostCalls };
}

function execute(command, args, env, input) {
  const result = spawnSync(command, args, {
    cwd: root, env, input, encoding: 'utf8', maxBuffer: 32 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function probeSnapshotPlayback({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const original = await originalObservations();
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-snapshot-playback-'));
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
    const candidateSources = await identities();
    execute(compiler, ['-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-fast-math', '-ffp-contract=off', '-Iclient', ...sources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const rows = execute(sdk ? process.execPath : executable,
      sdk ? [executable] : [], env, original.commands.join('\n') + '\n')
      .trimEnd().split('\n').map(line => line.trim().split(' '));
    assert.equal(rows.length, original.observations.length);
    const observations = original.observations.map((row, index) => {
      const candidate = rows[index];
      const matches = JSON.stringify(row.expected.map(normalize)) ===
        JSON.stringify(candidate.map(normalize));
      return { ...row, candidate, matches };
    });
    const mismatches = observations.filter(row => !row.matches);
    assert.deepEqual(await identities(), candidateSources,
      'Candidate source changed during compilation or verification');
    return {
      schema: 'client.snapshot-playback-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: original.transformation, hostCalls: original.hostCalls,
      runtime: sdk ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain,
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources, observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Only the unchanged f1568 scheduling prefix is executed; a successful return does not decode or pop a snapshot.',
        'The caller must capture frame_now once, decrement remaining count after each consumed snapshot, and freeze its decoder clock to the returned time.',
        'Queue clearing on higher epoch retains playback state; a newly constructed logical session begins inactive.',
        'Malformed or stale snapshot payload behavior, transport codec and live browser timing are outside this pure scheduling boundary.',
        'NaN payloads are normalized; all remaining state/result bits are exact.',
        'No authorization, server exchange, Ready action or gameplay acceptance is claimed.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const sdkIndex = process.argv.indexOf('--sdk');
  const report = await probeSnapshotPlayback({
    sdk: sdkIndex >= 0 ? process.argv[sdkIndex + 1] : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} observations; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
