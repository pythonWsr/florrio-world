import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, JS_SHA, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { sections } from './original-runner.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';
import { Reader } from './wasm-inventory.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/gameplay-input-probe-driver.cpp';
const sources = ['client/input/gameplay_input.cpp',
  'client/net/gameplay_input_command.cpp', 'client/net/packet_writer.cpp'];
const candidatePaths = [driver, ...sources, 'client/input/gameplay_input.hpp',
  'client/net/gameplay_input_command.hpp', 'client/net/packet_writer.hpp'];
const ranges = {
  writer: [0x2657f3, 0x265b09],
  rotation: [0x263fdb, 0x264025],
  publication: [0x265786, 0x2657f3],
};

// Original addresses and layouts occur only in this evidence harness.
const scratchAddress = 7_000_000;
const sessionAddress = 7_000_400;
const original = { rotationSetting: 6245092, clockInitialized: 4648928,
  frameClockActive: 6236056, frameClock: 6236048 };

const candidateIdentities = () => Promise.all(candidatePaths.map(async source => ({
  path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
})));

function leb(value) {
  const output = [];
  do {
    const next = value % 128;
    value = Math.floor(value / 128);
    output.push(next | (value ? 128 : 0));
  } while (value);
  return Buffer.from(output);
}

function i32Const(value) {
  const encoded = [...leb(value)];
  if (encoded.at(-1) & 64) {
    encoded[encoded.length - 1] |= 128;
    encoded.push(0);
  }
  return Buffer.from([0x41, ...encoded]);
}

const localGet = index => Buffer.from([0x20, index]);
const localSet = index => Buffer.from([0x21, index]);
const load = (opcode, offset = 0, alignment = 2) =>
  Buffer.from([opcode, alignment, ...leb(offset)]);
const store = (opcode, offset = 0, alignment = 2) =>
  Buffer.from([opcode, alignment, ...leb(offset)]);

function appendObservers(bytes) {
  const inventory = sections(bytes);
  const functions = inventory.find(item => item.id === 3);
  const code = inventory.find(item => item.id === 10);
  const exports = inventory.find(item => item.id === 7);
  assert(functions && code && exports);
  const functionReader = new Reader(bytes, functions.payload, functions.end);
  const count = functionReader.unsigned(), typesStart = functionReader.offset;
  const types = Array.from({ length: count }, () => functionReader.unsigned());
  const codeReader = new Reader(bytes, code.payload, code.end);
  assert.equal(codeReader.unsigned(), count);
  const bodiesStart = codeReader.offset, bodies = [];
  for (let index = 0; index < count; ++index) {
    const size = codeReader.unsigned(), begin = codeReader.offset;
    if (index === 2416 - 362) {
      assert.equal(begin, 2506474);
      assert.equal(begin + size, 2514039);
    }
    bodies.push(codeReader.take(size));
  }
  codeReader.done();
  const functionIndex = 2416 - 362;
  const locals = bodies[functionIndex].subarray(0, 9);
  assert.equal(locals.toString('hex'), '04167f0b7d127c027e');
  const slice = name => bytes.subarray(...ranges[name]);
  const sampleLocals = Buffer.concat([
    localGet(2), localSet(12), localGet(1), localSet(27),
    localGet(0), load(0x2a, 40), localSet(34),
    localGet(0), load(0x2d, 44, 0), localSet(22),
    localGet(0), load(0x2a, 48), localSet(35),
  ]);
  const observers = [
    { name: 'writer', body: Buffer.concat([
      locals, i32Const(sessionAddress), localSet(19),
      localGet(0), localSet(4), sampleLocals, slice('writer'),
      localGet(0), localGet(6), store(0x36, 56), Buffer.from([0x0b]),
    ]) },
    { name: 'rotation', body: Buffer.concat([
      locals, slice('rotation'),
      localGet(0), localGet(22), store(0x36, 56), Buffer.from([0x0b]),
    ]) },
    { name: 'publication', body: Buffer.concat([
      locals, sampleLocals,
      localGet(0), load(0x2d, 52, 0), localSet(2),
      localGet(0), i32Const(0), store(0x36, 56),
      Buffer.from([0x02, 0x40]), slice('publication'),
      localGet(0), i32Const(1), store(0x36, 56),
      Buffer.from([0x0b, 0x0b]),
    ]) },
  ];
  const exportReader = new Reader(bytes, exports.payload, exports.end);
  const exportCount = exportReader.unsigned(), exportsStart = exportReader.offset;
  const additions = observers.map((item, index) => {
    const name = Buffer.from(`observe_gameplay_${item.name}`);
    return Buffer.concat([leb(name.length), name, Buffer.from([0]),
      leb(362 + count + index)]);
  });
  const replacements = new Map([
    [3, Buffer.concat([leb(count + observers.length),
      bytes.subarray(typesStart, functions.end),
      ...observers.map(() => leb(types[functionIndex]))])],
    [7, Buffer.concat([leb(exportCount + additions.length),
      bytes.subarray(exportsStart, exports.end), ...additions])],
    [10, Buffer.concat([leb(count + observers.length),
      bytes.subarray(bodiesStart, code.end),
      ...observers.flatMap(item => [leb(item.body.length), item.body])])],
  ]);
  const patched = Buffer.concat([bytes.subarray(0, 8), ...inventory.map(item => {
    const replacement = replacements.get(item.id);
    return replacement
      ? Buffer.concat([Buffer.from([item.id]), leb(replacement.length), replacement])
      : bytes.subarray(item.start, item.end);
  })]);
  const after = sections(patched);
  const preservedSections = inventory.filter(item => !replacements.has(item.id)).map(item => {
    const next = after.find(candidate => candidate.id === item.id);
    assert(next);
    const digest = sha256(bytes.subarray(item.start, item.end));
    assert.equal(sha256(patched.subarray(next.start, next.end)), digest);
    return { section: item.id, sha256: digest };
  });
  const nextCode = after.find(item => item.id === 10);
  const verifier = new Reader(patched, nextCode.payload, nextCode.end);
  assert.equal(verifier.unsigned(), count + observers.length);
  for (const body of bodies)
    assert.equal(sha256(verifier.take(verifier.unsigned())), sha256(body));
  return { bytes: patched, transformation: {
    kind: 'append-unchanged-gameplay-input-slices-and-test-exports',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(bodies.map(sha256).join('\n'))),
    instrumentedSha256: sha256(patched), preservedSections,
    slices: Object.entries(ranges).map(([name, [begin, end]]) => ({
      name, function: 2416, begin, end, sha256: sha256(bytes.subarray(begin, end)),
    })),
    observers: observers.map(item => ({ name: item.name, sha256: sha256(item.body) })),
    fixtureSetup: [
      'Writer receives normalized sample locals; scratch, result and session locations are harness-only.',
      'Rotation observer supplies only the normalized setting and stores the unchanged result local.',
      'Publication supplies normalized sample locals, prior command state and force flag; an outer exit block marks whether control reaches the original writer.',
      'Original clock initialization is declared complete and its existing active-frame clock path returns the fixture timestamp.',
      'All original defined bodies and all unedited sections retain exact byte identity.',
    ],
  } };
}

function floatBits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE().toString(16).padStart(8, '0');
}

function doubleBits(value) {
  const bytes = Buffer.alloc(8);
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString(16).padStart(16, '0');
}

function sample(buttons = 0, angle = 0, distance = 0, rotation = 0, zoom = 0) {
  return { buttons, angle: floatBits(angle), distance: floatBits(distance),
    rotation, zoom: floatBits(zoom) };
}

const sampleFields = value => [value.buttons, value.angle, value.distance,
  value.rotation, value.zoom].join(' ');

function fixtures() {
  const result = [], ordinary = sample(0, 1, 1000, 127, 1);
  for (const buttons of [0, 1, 127, 128, 16383, 16384, 2097151, 2097152,
    268435455, 268435456, 0xffffffff]) {
    for (const value of [0, -0, 1, -Math.PI, 2 ** -149, 1e20, Infinity, -Infinity])
      result.push({ kind: 'W', sample: sample(buttons, value, value, 127, value) });
  }
  for (const rotation of [0, 1, 127, 128, 254, 255])
    result.push({ kind: 'W', sample: sample(7, 0.25, 1000, rotation, 2) });
  const settingBits = ['80000000', '00000000', '00000001', '80000001',
    '3f7fffff', '3f800000', '3f800001', '7f800000', 'ff800000',
    '7fc01234', 'ffc01234', '7f801234', 'ff801234'];
  for (const value of [-2, -1, 0.001, 0.1, 0.25, 0.5, 0.75, 1.5, 2])
    settingBits.push(floatBits(value));
  for (let index = 0; index <= 255; ++index) {
    const bits = Number.parseInt(floatBits(index / 255), 16);
    settingBits.push((bits - 1 >>> 0).toString(16).padStart(8, '0'),
      bits.toString(16).padStart(8, '0'),
      (bits + 1 >>> 0).toString(16).padStart(8, '0'));
  }
  for (const setting of [...new Set(settingBits)]) result.push({ kind: 'R', setting });
  const alternatives = [
    ordinary, { ...ordinary, buttons: 1 }, { ...ordinary, angle: floatBits(2) },
    { ...ordinary, distance: floatBits(0) }, { ...ordinary, rotation: 128 },
    { ...ordinary, zoom: floatBits(2) }, { ...ordinary, angle: '7fc01234' },
    { ...ordinary, distance: '7fc01234' }, { ...ordinary, zoom: '7fc01234' },
  ];
  const times = [-Infinity, -1, -0, 0, 29.999999999999996, 30,
    30.000000000000004, 31, Infinity, NaN];
  for (const sentOnce of [false, true])
    for (const pending of [false, true])
      for (const force of [false, true])
        for (const now of times)
          for (const current of alternatives)
            result.push({ kind: 'P', previous: ordinary, current,
              sentOnce, pending, force, last: doubleBits(0), now: doubleBits(now) });
  result.push({ kind: 'P', previous: sample(0, -0, -0, 0, -0),
    current: sample(0, 0, 0, 0, 0), sentOnce: true, pending: false, force: false,
    last: doubleBits(0), now: doubleBits(1000) });
  for (const current of alternatives.slice(-3))
    result.push({ kind: 'P', previous: current, current, sentOnce: true,
      pending: false, force: false, last: doubleBits(0), now: doubleBits(31) });
  return result;
}

async function originalObservations() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = appendObservers(wasm), module = await WebAssembly.compile(patched.bytes);
  let exports;
  const imports = {}, hostCalls = [];
  for (const entry of WebAssembly.Module.imports(module)) {
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      hostCalls.push({ module: entry.module, name: entry.name, args: args.map(String) });
      throw new Error(`Unexpected original import ${entry.module}.${entry.name}`);
    };
  }
  ({ exports } = await WebAssembly.instantiate(module, imports));
  const memory = new DataView(exports.Nf.buffer);
  const bytes = new Uint8Array(exports.Nf.buffer);
  const setFloat = (at, bits) => memory.setUint32(at, Number.parseInt(bits, 16), true);
  const setDouble = (at, bits) => memory.setBigUint64(at, BigInt(`0x${bits}`), true);
  const setSample = (at, value, previous = false) => {
    memory.setUint32(at + (previous ? 4 : 36), value.buttons, true);
    setFloat(at + (previous ? 8 : 60), value.angle);
    setFloat(at + (previous ? 12 : 40), value.distance);
    memory.setUint8(at + (previous ? 16 : 44), value.rotation);
    setFloat(at + (previous ? 20 : 48), value.zoom);
  };
  bytes[original.clockInitialized] = 1;
  bytes[original.frameClockActive] = 1;
  const observations = [];
  for (const item of fixtures()) {
    bytes.fill(0, scratchAddress, scratchAddress + 300);
    if (item.kind === 'R') {
      setFloat(original.rotationSetting, item.setting);
      exports.observe_gameplay_rotation(scratchAddress, 0, 0);
    } else {
      const value = item.sample ?? item.current;
      setSample(scratchAddress, value);
      if (item.kind === 'P') {
        setSample(scratchAddress, item.previous, true);
        bytes[scratchAddress] = Number(item.pending);
        bytes[scratchAddress + 32] = Number(item.sentOnce);
        bytes[scratchAddress + 52] = Number(item.force);
        setDouble(scratchAddress + 24, item.last);
        setDouble(original.frameClock, item.now);
      }
      const angle = memory.getFloat32(scratchAddress + 60, true);
      exports[`observe_gameplay_${item.kind === 'W' ? 'writer' : 'publication'}`](
        scratchAddress, angle, value.buttons);
    }
    const output = memory.getUint32(scratchAddress + 56, true);
    let expected = String(output);
    if (item.kind === 'W') {
      const pointer = memory.getUint32(output + 24, true);
      const length = memory.getUint32(output + 16, true);
      expected = Buffer.from(bytes.subarray(pointer, pointer + length)).toString('hex');
      exports.Pf(pointer);
      exports.Pf(output);
    }
    observations.push({ ...item, expected });
  }
  return { observations, hostCalls, transformation: patched.transformation };
}

function execute(command, args, env, input) {
  const result = spawnSync(command, args, { cwd: root, env, input, encoding: 'utf8',
    maxBuffer: 16 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

export async function probeGameplayInput({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const original = await originalObservations();
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-gameplay-input-'));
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
    const candidateSources = await candidateIdentities();
    execute(compiler, ['-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-fast-math', '-ffp-contract=off', '-Iclient', driver, ...sources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const input = original.observations.map(item => item.kind === 'W'
      ? `W ${sampleFields(item.sample)}`
      : item.kind === 'R' ? `R ${item.setting}`
      : `P ${Number(item.sentOnce)} ${Number(item.pending)} ${Number(item.force)} ${item.last} ${item.now} ${sampleFields(item.previous)} ${sampleFields(item.current)}`
    ).join('\n') + '\n';
    const rows = execute(sdk ? process.execPath : executable, sdk ? [executable] : [],
      env, input).trimEnd().split('\n');
    assert.equal(rows.length, original.observations.length);
    const observations = original.observations.map((item, index) => ({
      ...item, candidate: rows[index], matches: item.expected === rows[index],
    }));
    const mismatches = observations.filter(item => !item.matches);
    assert.deepEqual(await candidateIdentities(), candidateSources);
    return {
      schema: 'client.gameplay-input-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: original.transformation, hostCalls: original.hostCalls,
      runtime: sdk ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain,
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources, observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Only unchanged writer, rotation quantization and publication-policy slices execute; complete movement sampling, collision prediction and queue append do not.',
        'Fixture supplies normalized sampled command, prior state and active-frame clock; candidate core tests separately assert publication-state commit.',
        'Public application command bytes are compared; packet protection, physical transport framing and server acceptance are outside this probe.',
        'Capacity failure is a bounded candidate contract, not an assertion about original allocation failure.',
        'No authorization, stored credential, integrity routine, server, browser or gameplay scene is executed.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const sdkIndex = process.argv.indexOf('--sdk');
  const report = await probeGameplayInput({
    sdk: sdkIndex >= 0 ? process.argv[sdkIndex + 1] : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} observations; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
