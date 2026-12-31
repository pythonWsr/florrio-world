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
import { makeWorld } from './world-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = [
  'tests/client/camera-animation-probe-driver.cpp',
  'client/world/camera.cpp', 'client/core/scalar_animation.cpp',
  'client/net/packet_reader.cpp',
];
const candidateFiles = [...sources, 'client/world/camera.hpp',
  'client/core/scalar_animation.hpp', 'client/net/world_view_decode.hpp',
  'client/input/rectangle.hpp'];
const identities = () => Promise.all(candidateFiles.map(async file => ({
  path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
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

const ranges = {
  sampleX: [0x287e76, 0x287ecd],
  sampleY: [0x287ed9, 0x287f30],
  acquisition: [0x287f55, 0x287fde],
  position: [0x28847f, 0x28861a],
};

function instrument(bytes) {
  const inventory = sections(bytes);
  const byId = id => {
    const section = inventory.find(item => item.id === id);
    assert(section, `Missing section ${id}`);
    return section;
  };
  const functions = byId(3), code = byId(10), exports = byId(7);
  const typeReader = new Reader(bytes, functions.payload, functions.end);
  const count = typeReader.unsigned(), typesBegin = typeReader.offset;
  const types = Array.from({ length: count }, () => typeReader.unsigned());
  const reader = new Reader(bytes, code.payload, code.end);
  assert.equal(reader.unsigned(), count);
  const bodiesBegin = reader.offset, hashes = [];
  let locals;
  for (let index = 0; index < count; ++index) {
    const size = reader.unsigned(), begin = reader.offset;
    reader.take(size);
    hashes.push(sha256(bytes.subarray(begin, begin + size)));
    if (index + 362 !== 2421) continue;
    assert.equal(begin, 2633230);
    assert.equal(begin + size, 2687301);
    const body = new Reader(bytes, begin, begin + size);
    assert.deepEqual(body.vector(item => [item.unsigned(), item.byte()]),
      [[21, 0x7f], [14, 0x7d], [6, 0x7c], [4, 0x7e]]);
    assert.equal(body.offset, 2633239);
    locals = bytes.subarray(begin, body.offset);
  }
  reader.done();
  assert(locals);
  const slice = name => bytes.subarray(...ranges[name]);
  const observers = [
    { name: 'camera_samples', body: Buffer.concat([
      locals, slice('sampleX'), Buffer.from([0x20, 1]),
      slice('sampleY'), Buffer.from([0x38, 2, 4,
        0x20, 1, 0x20, 29, 0x38, 2, 0, 0x0b]),
    ]) },
    { name: 'camera_follow', body: Buffer.concat([
      locals, Buffer.from([
        0x20, 0, 0x21, 13,
        0x20, 2, 0xb6, 0x22, 26, 0xbb, 0x21, 43,
        0x20, 1, 0x2a, 2, 0, 0x21, 30,
        0x20, 1, 0x2a, 2, 4, 0x21, 31,
      ]),
      slice('acquisition'), slice('position'), Buffer.from([0x0b]),
    ]) },
  ];
  const er = new Reader(bytes, exports.payload, exports.end);
  const exportCount = er.unsigned(), exportsBegin = er.offset;
  const added = [
    ['observe_constructWorld', 1514], ['observe_consumeWorld', 1568],
    ...observers.map((item, index) => [item.name, 362 + count + index]),
  ].map(([name, index]) => {
    const encoded = Buffer.from(name);
    return Buffer.concat([leb(encoded.length), encoded, Buffer.from([0]), leb(index)]);
  });
  const replacements = new Map([
    [3, Buffer.concat([leb(count + observers.length),
      bytes.subarray(typesBegin, functions.end),
      ...observers.map(() => leb(types[2421 - 362]))])],
    [7, Buffer.concat([leb(exportCount + added.length),
      bytes.subarray(exportsBegin, exports.end), ...added])],
    [10, Buffer.concat([leb(count + observers.length),
      bytes.subarray(bodiesBegin, code.end),
      ...observers.flatMap(item => [leb(item.body.length), item.body])])],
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
  assert.equal(verifier.unsigned(), count + observers.length);
  for (const digest of hashes)
    assert.equal(sha256(verifier.take(verifier.unsigned())), digest);
  return { bytes: patched, transformation: {
    kind: 'append-unchanged-camera-slices-and-test-exports',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(hashes.join('\n'))),
    instrumentedSha256: sha256(patched), preservedSections,
    slices: Object.entries(ranges).map(([name, [begin, end]]) => ({
      name, function: 2421, begin, end,
      sha256: sha256(bytes.subarray(begin, end)),
    })),
    observers: observers.map(item => ({
      name: item.name, bodySha256: sha256(item.body),
    })),
    fixtureSetup: [
      'Unchanged f1514 constructs a world; unchanged f1568 consumes declared full/sparse view records without transport codec execution.',
      'Samples observer receives a declared view pointer and output storage, executes both unchanged 120ms expressions, and stores their results.',
      'Follow observer supplies declared camera state, target point, followed predicate and promoted float delta to original locals.',
      'Acquisition and position ranges are copied unchanged; shake, zoom, bounds and intervening resource branches are excluded.',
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

function normalize(bits) {
  if (bits.length === 8) {
    const number = Number.parseInt(bits, 16) >>> 0;
    return (number & 0x7f800000) === 0x7f800000 && (number & 0x007fffff)
      ? 'nan' : bits;
  }
  if (bits.length === 16) {
    const number = BigInt(`0x${bits}`);
    return (number & 0x7ff0000000000000n) === 0x7ff0000000000000n &&
      (number & 0xfffffffffffffn) ? 'nan' : bits;
  }
  return bits;
}

function animationCases() {
  const rows = [];
  const reset = () => rows.push({ kind: 'R' });
  const update = (name, time, full, axes, x, y, step = 0) => rows.push({
    kind: 'U', name, time: doubleBits(time), step: doubleBits(step),
    full, axes: full ? 3 : axes, x: floatBits(x), y: floatBits(y),
  });
  const sample = (name, time, step = 0) => rows.push({
    kind: 'S', name, time: doubleBits(time), step: doubleBits(step),
  });
  for (const full of [false, true]) {
    reset();
    update(`first-${full}`, 1000, full, 3, 12.5, -24);
    for (const elapsed of [-120, -0, 0, 0.1, 60, 119.99999, 120, 1000])
      sample(`first-${full}-sample-${elapsed}`, 1000 + elapsed);
    for (const [time, x, y] of [
      [1060, 24, -40], [1120, 24, -40], [1180, -100, 100],
      [1300, 5, -5], [1200, 8, -8], [1400, 8, -8],
    ]) {
      update(`repeat-${full}-${time}`, time, full, 3, x, y);
      sample(`repeat-${full}-${time}-sample`, time + 60, 1);
    }
    update(`x-independent-${full}`, 1500, false, 1, 77, 999, 0.25);
    sample(`x-independent-${full}-sample`, 1530);
    update(`y-independent-${full}`, 1560, false, 2, 999, -77, 0.25);
    sample(`y-independent-${full}-sample`, 1590);
    update(`clock-order-${full}`, 1600, true, 3, 20, -40, 0.25);
    sample(`clock-order-${full}-sample`, 1630, 0.5);
  }
  let seed = 0x52aca;
  const random = () => {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    return seed;
  };
  reset();
  for (let index = 0; index < 160; ++index) {
    const time = 2000 + index * 37;
    update(`sequence-${index}`, time, index % 7 === 0, index % 3 + 1,
      (random() % 10000 - 5000) / 8, (random() % 10000 - 5000) / 8,
      index % 4 === 0 ? 0.125 : 0);
    sample(`sequence-${index}-sample`, time + index % 180,
      index % 5 === 0 ? 0.25 : 0);
  }
  for (const value of [0, -0, 2 ** -149, -(2 ** -149), 1e20, -1e20,
    Number.MIN_VALUE]) {
    reset();
    update(`finite-${floatBits(value)}`, 9000, false, 3, value, -value);
    sample(`finite-${floatBits(value)}-sample`, 9060);
  }
  return rows;
}

function followCases() {
  const rows = [];
  const blends = [0, -0, 0.2, 0.5, 0.99999, 1, -1, 2, Infinity, -Infinity, NaN];
  const deltas = [-Infinity, -1000, -16, -0, 0, 2 ** -149,
    0.000001, 1, 16, 33, 1000, Infinity, NaN];
  for (const following of [false, true]) for (const followed of [false, true])
    for (const blend of blends) for (const delta of deltas)
      rows.push({ kind: 'F', name: `follow-${following}-${followed}-${floatBits(blend)}-${doubleBits(delta)}`,
        following, followed, x: floatBits(100.25), y: floatBits(-22),
        blend: floatBits(blend), targetX: floatBits(-302.5),
        targetY: floatBits(71.125), delta: doubleBits(delta) });
  for (const bits of ['00000000', '80000000', '00000001', '80000001',
    '7f7fffff', 'ff7fffff', '7f800000', 'ff800000', '7fc01234']) {
    for (const field of ['x', 'y', 'targetX', 'targetY']) rows.push({
      kind: 'F', name: `coordinate-${field}-${bits}`, following: true,
      followed: true, x: floatBits(10), y: floatBits(-10),
      blend: floatBits(0.3), targetX: floatBits(20), targetY: floatBits(-20),
      delta: doubleBits(16), [field]: bits,
    });
  }
  return rows;
}

function packetFloat(bits) {
  const value = Buffer.alloc(4);
  value.writeUInt32LE(Number.parseInt(bits, 16));
  return value;
}

function viewRecord(row) {
  const handle = Buffer.alloc(4);
  handle.writeUInt32LE(((32769 << 17) | (32769 >>> 15)) >>> 0);
  if (row.full) return Buffer.concat([handle, Buffer.from([202, 12, 1]),
    Buffer.alloc(4), Buffer.from([0, 0, 0]), packetFloat(row.x),
    Buffer.from([0, 0]), packetFloat(row.y), packetFloat(floatBits(1)),
    Buffer.from([0])]);
  const fields = [];
  if (row.axes & 1) fields.push(leb(47 ^ 1), packetFloat(row.x));
  if (row.axes & 2) fields.push(leb(((row.axes & 1) ? 3 : 50) ^ 1), packetFloat(row.y));
  return Buffer.concat([handle, Buffer.from([203, 1]), ...fields, Buffer.from([1])]);
}

async function originalObservations() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = instrument(wasm);
  let clock = { time: 0, step: 0, reads: 0 };
  const state = await makeWorld(await WebAssembly.compile(patched.bytes), {
    hostImport: ({ module, name, args }) => {
      if (module === 'a' && name === 'c' &&
          [4614279, 4614309].includes(args[0])) {
        const result = clock.time;
        clock.time += clock.step;
        ++clock.reads;
        return result;
      }
    },
  });
  const { e, get, put, alloc, view, enqueue, entity } = state;
  view().setUint8(6236056, 0);
  view().setUint8(4648928, 1);
  view().setUint8(4648913, 1);
  view().setUint8(4648912, 1);
  const output = alloc(8), camera = alloc(96), point = alloc(8);
  const bits32 = at => view().getUint32(at, true).toString(16).padStart(8, '0');
  const bits64 = at => view().getBigUint64(at, true).toString(16).padStart(16, '0');
  const observations = [], commands = [];
  const animationRows = animationCases();
  const projection = component => [
    bits32(component + 60), bits32(component + 56), bits64(component + 64),
    String(view().getUint8(component + 72)),
    bits32(component + 140), bits32(component + 136), bits64(component + 144),
    String(view().getUint8(component + 152)),
  ];
  for (const row of animationRows) {
    if (row.kind === 'R') {
      enqueue([], { deleted: [32769] });
      commands.push('R');
      continue;
    }
    clock = { time: viewDouble(row.time), step: viewDouble(row.step), reads: 0 };
    if (row.kind === 'U') {
      view().setUint8(6236056, 1);
      view().setFloat64(6236048, clock.time, true);
      enqueue([viewRecord(row)]);
      const component = get(entity(32769) + 92);
      assert(component > 0);
      observations.push({ ...row, expected: projection(component) });
      commands.push(`U ${row.time} ${doubleBits(0)} ${Number(row.full)} ${row.axes} ${row.x} ${row.y}`);
    } else {
      view().setUint8(6236056, 0);
      const component = get(entity(32769) + 92);
      assert(component > 0);
      e.camera_samples(component, output, 0, 0, 0);
      observations.push({ ...row, expected: [bits32(output), bits32(output + 4), String(clock.reads)] });
      commands.push(`S ${row.time} ${row.step}`);
    }
  }
  const observeFollow = row => {
    view().setUint8(camera, Number(row.following));
    for (const [offset, name] of [[4, 'x'], [8, 'y'], [28, 'blend']])
      put(camera + offset, Number.parseInt(row[name], 16));
    put(point, Number.parseInt(row.targetX, 16));
    put(point + 4, Number.parseInt(row.targetY, 16));
    e.camera_follow(camera, point, viewDouble(row.delta), Number(row.followed), 0);
    const expected = [String(view().getUint8(camera)), bits32(camera + 4),
      bits32(camera + 8), bits32(camera + 28)];
    observations.push({ ...row, expected });
    commands.push(`F ${Number(row.following)} ${Number(row.followed)} ${row.x} ${row.y} ${row.blend} ${row.targetX} ${row.targetY} ${row.delta}`);
    return expected;
  };
  for (const row of followCases()) observeFollow(row);
  let previous = ['0', floatBits(0), floatBits(0), floatBits(1)];
  for (let index = 0; index < 240; ++index) {
    const followed = index < 50 || index >= 80 && index < 170 || index >= 210;
    previous = observeFollow({
      kind: 'F', name: `sequence-follow-${index}`, following: previous[0] === '1',
      followed, x: previous[1], y: previous[2], blend: previous[3],
      targetX: floatBits(200 + Math.sin(index * 0.1) * 50),
      targetY: floatBits(-400 + index), delta: doubleBits([0, 8, 16, 33][index % 4]),
    });
  }
  for (const address of [point, camera, output]) e.Pf(address);
  return { transformation: patched.transformation, observations, commands,
    hostCalls: state.calls };
}

function viewDouble(bits) {
  const value = Buffer.alloc(8);
  value.writeBigUInt64LE(BigInt(`0x${bits}`));
  return value.readDoubleLE();
}

function execute(command, args, env, input) {
  const result = spawnSync(command, args, {
    cwd: root, env, input, encoding: 'utf8', maxBuffer: 32 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function probeCameraAnimation({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const original = await originalObservations();
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-camera-animation-'));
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
    const runtime = sdk ? process.execPath : executable;
    const args = sdk ? [executable] : [];
    const rows = execute(runtime, args, env, original.commands.join('\n') + '\n')
      .trimEnd().split('\n').map(line => line.trim().split(' '));
    assert.equal(rows.length, original.observations.length);
    const observations = original.observations.map((item, index) => {
      const candidate = rows[index];
      const matches = JSON.stringify(item.expected.map(normalize)) ===
        JSON.stringify(candidate.map(normalize));
      return { ...item, candidate, matches };
    });
    const mismatches = observations.filter(item => !item.matches);
    assert.deepEqual(await identities(), candidateSources,
      'Candidate source changed during compilation or verification');
    return {
      schema: 'client.camera-animation-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: original.transformation, hostCalls: original.hostCalls,
      runtime: sdk ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain,
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources, observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'View lifecycle/update observations execute unchanged original f1514/f1568 with declared world queues and a deterministic browser clock.',
        'No transport codec, authorization or cryptographic protection function is executed.',
        'Camera samples and follow evaluate unchanged f2421 ranges with declared view/camera inputs, not a complete world frame.',
        'Map identity reset, zoom settings, shake, map bounds, zoom reporting and full gameplay rendering remain outside this boundary.',
        'Wire updates use a constant scoped snapshot clock; standalone samples compare exact per-axis host clock read counts.',
        'NaN payloads are normalized; other state/result bits are exact.',
        'No server exchange, browser visual equivalence or Ready gameplay acceptance is claimed.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const sdkIndex = process.argv.indexOf('--sdk');
  const report = await probeCameraAnimation({
    sdk: sdkIndex >= 0 ? process.argv[sdkIndex + 1] : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} observations; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
