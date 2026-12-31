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
const driver = 'tests/client/session-frame-core.test.cpp';
const sources = [
  'client/browser/session_frame.cpp', 'client/net/home_world.cpp',
  'client/net/world_view_decode.cpp', 'client/net/world_transform_decode.cpp',
  'client/net/packet_reader.cpp', 'client/net/packet_writer.cpp',
  'client/ui/home_authorization_gates.cpp',
  'client/world/camera.cpp',
  'client/core/scalar_animation.cpp',
];
const candidatePaths = [
  driver, ...sources, 'client/browser/session_frame.hpp',
  'client/net/home_world.hpp', 'client/net/home_transport.hpp',
  'client/net/world_view_decode.hpp', 'client/net/world_transform_decode.hpp',
  'client/net/packet_reader.hpp', 'client/net/packet_writer.hpp',
  'client/ui/home_authorization_gates.hpp',
  'client/world/camera.hpp', 'client/input/rectangle.hpp',
];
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

function constant(value) {
  const encoded = [...leb(value)];
  if (encoded.at(-1) & 64) {
    encoded[encoded.length - 1] |= 128;
    encoded.push(0);
  }
  return Buffer.from([0x41, ...encoded]);
}

// All locators and copied instruction ranges belong only to this evidence
// harness. Candidate source uses typed fields and never shares this layout.
const original = {
  progress: 6241080, target: 6241088, socket: 6241089, offscreen: 6241090,
  delta: 6236048, sceneInitialized: 6243840, sceneActive: 6243808,
  owner: 6241368, primary: 6243800, warp: 5455692,
  socketProgress: 6241084,
};
const ranges = {
  target: [0x1a141b, 0x1a14ec],
  numeric: [0x1a14ec, 0x1a165e],
  threshold: [0x1a16f0, 0x1a16fd],
  socketAnimation: [0x1a165e, 0x1a16ee],
  latchProducer: [0x39d403, 0x39d52a],
  cameraViewport: [0x288796, 0x288826],
};

function instrument(bytes) {
  const inventory = sections(bytes);
  const section = id => {
    const found = inventory.find(item => item.id === id);
    assert(found, `Missing section ${id}`);
    return found;
  };
  const functions = section(3), code = section(10), exports = section(7);
  const functionReader = new Reader(bytes, functions.payload, functions.end);
  const count = functionReader.unsigned(), typesBegin = functionReader.offset;
  const types = Array.from({ length: count }, () => functionReader.unsigned());
  const reader = new Reader(bytes, code.payload, code.end);
  assert.equal(reader.unsigned(), count);
  const bodiesBegin = reader.offset, hashes = [];
  const locals = new Map();
  for (let index = 0; index < count; ++index) {
    const size = reader.unsigned(), begin = reader.offset;
    reader.take(size);
    hashes.push(sha256(bytes.subarray(begin, begin + size)));
    const indexOriginal = index + 362;
    const expected = new Map([
      [1925, [1693916, 1693925, 1715998,
        [[15, 0x7f], [3, 0x7e], [8, 0x7d], [6, 0x7c]]]],
      [3969, [3781379, 3781389, 4363339,
        [[246, 0x7f], [36, 0x7d], [9, 0x7c], [3, 0x7e]]]],
      [2421, [2633230, 2633239, 2687301,
        [[21, 0x7f], [14, 0x7d], [6, 0x7c], [4, 0x7e]]]],
    ]).get(indexOriginal);
    if (!expected) continue;
    assert.equal(begin, expected[0]);
    assert.equal(begin + size, expected[2]);
    const body = new Reader(bytes, begin, begin + size);
    assert.deepEqual(body.vector(item => [item.unsigned(), item.byte()]),
      expected[3]);
    assert.equal(body.offset, expected[1]);
    locals.set(indexOriginal, bytes.subarray(begin, body.offset));
  }
  reader.done();
  assert.equal(locals.size, 3);
  const slice = name => bytes.subarray(...ranges[name]);
  const loadByte = at => Buffer.concat([constant(at), Buffer.from([0x2d, 0, 0])]);
  const threshold = Buffer.concat([
    constant(original.offscreen), slice('threshold'), Buffer.from([0x3a, 0, 0]),
  ]);
  const observers = [
    { name: 'target', function: 1925, body: Buffer.concat([
      locals.get(1925), loadByte(original.socket), Buffer.from([0x21, 2]),
      slice('target'), Buffer.from([0x0b]),
    ]) },
    { name: 'numeric', function: 1925, body: Buffer.concat([
      locals.get(1925), constant(original.delta), Buffer.from([0x2b, 3, 0, 0x21, 27]),
      constant(1), Buffer.from([0x21, 0]),
      loadByte(original.target), Buffer.from([0x21, 1]),
      slice('numeric'), threshold, Buffer.from([0x0b]),
    ]) },
    { name: 'threshold', function: 1925, body: Buffer.concat([
      locals.get(1925), constant(original.progress), Buffer.from([0x2a, 2, 0, 0x21, 19]),
      threshold, Buffer.from([0x0b]),
    ]) },
    { name: 'socket', function: 1925, body: Buffer.concat([
      locals.get(1925), constant(original.delta),
      Buffer.from([0x2b, 3, 0, 0xb6, 0xbb, 0x21, 29]),
      slice('socketAnimation'), Buffer.from([0x0b]),
    ]) },
    { name: 'latches', function: 3969, body: Buffer.concat([
      locals.get(3969), slice('latchProducer'), Buffer.from([0x0b, 0x0b]),
    ]) },
    { name: 'viewport', function: 2421, body: Buffer.concat([
      locals.get(2421), Buffer.from([0x20, 0, 0x21, 13]),
      slice('cameraViewport'), Buffer.from([0x20, 13, 0x20, 26, 0x38, 2, 48, 0x0b]),
    ]) },
  ];
  const exportReader = new Reader(bytes, exports.payload, exports.end);
  const exportCount = exportReader.unsigned(), exportsBegin = exportReader.offset;
  const additions = [
    { name: 'gate', index: 891 },
    { name: 'camera', index: 797 },
    ...observers.map((item, index) => ({ name: item.name, index: 362 + count + index })),
  ].map(item => {
    const name = Buffer.from(`observe_${item.name}`);
    return Buffer.concat([leb(name.length), name, Buffer.from([0]), leb(item.index)]);
  });
  const replacements = new Map([
    [3, Buffer.concat([leb(count + observers.length),
      bytes.subarray(typesBegin, functions.end),
      ...observers.map(item => leb(types[item.function - 362]))])],
    [7, Buffer.concat([leb(exportCount + additions.length),
      bytes.subarray(exportsBegin, exports.end), ...additions])],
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
    kind: 'append-unchanged-session-frame-slices-and-test-exports',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(hashes.join('\n'))),
    instrumentedSha256: sha256(patched), preservedSections,
    slices: Object.entries(ranges).map(([name, [begin, end]]) => ({
      name, function: name === 'latchProducer' ? 3969 :
        name === 'cameraViewport' ? 2421 : 1925, begin, end,
      sha256: sha256(bytes.subarray(begin, end)),
    })),
    observers: observers.map(item => ({
      name: item.name, bodySha256: sha256(item.body),
    })),
    fixtureSetup: [
      'Target observer supplies the already-computed socket predicate as local2.',
      'Numeric observer loads declared frame delta into local27, target into local1, and sets scene-active local0 to 1.',
      'The numeric slice includes but does not execute the inactive-context initializer branch.',
      'Threshold observer supplies declared progress as local19.',
      'Both numeric and threshold observers store the unmodified comparison result in an unused fixture byte.',
      'Original f891 is exported unchanged for the normalized predicate comparison.',
      'Socket observer narrows declared delta to float and promotes it into local29 before the unchanged socket animation.',
      'Latch observer copies its three original block openings and instruction bytes, closes only the outer exit block, and does not execute the subsequent automatic command branch.',
      'Viewport observer supplies camera owner as local13 and saves final scale local26 into an unused fixture field.',
      'Original f797 is exported unchanged; camera and parent affine layouts exist only in the evidence harness.',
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

function normalizeFloatBits(bits) {
  const value = Number.parseInt(bits, 16) >>> 0;
  return (value & 0x7f800000) === 0x7f800000 && (value & 0x007fffff) ? 'nan' : bits;
}

function numericCases() {
  const progress = [
    '80000000', '00000000', '00000001', '80000001',
    '38d1b716', '38d1b717', '38d1b718', '38d1b719',
    floatBits(0.25), floatBits(0.5), '3f7ff971', '3f7ff972', '3f7ff973',
    floatBits(1), floatBits(-1), floatBits(2), '7f7fffff', 'ff7fffff',
    '7f800000', 'ff800000', '7fc01234', 'ffc01234', '7f801234',
  ];
  const deltas = [
    -Infinity, -1000, -16, -0, 0, Number.MIN_VALUE, 2 ** -149,
    0.000001, 1, 16, 16.000000953674316, 16.000001907348633,
    1000, 2 ** 128, Infinity, NaN,
  ];
  return progress.flatMap(bits => [false, true].flatMap(target =>
    deltas.map((delta, index) => ({
      kind: 'N', name: `numeric-${bits}-${Number(target)}-${index}`,
      progress: bits, delta: doubleBits(delta), target,
    }))));
}

function cameraCases() {
  const result = [];
  const add = (name, width, height, camera, parent = [1, 0, 0, 1, 0, 0]) => {
    const values = [...camera, ...parent].map(value =>
      typeof value === 'string' ? value : floatBits(value));
    for (const kind of ['C', 'V'])
      result.push({ kind, name: `${kind}-${name}`, width, height, values });
  };
  for (const [width, height] of [
    [1920, 1080], [1280, 720], [375, 812], [812, 375], [0, 0],
    [0, 1080], [1920, 0], [-1920, 1080], [1920, -1080],
    [2147483647, 2147483647], [-2147483648, -2147483648],
  ]) {
    for (const zoom of [0, 0.25, 1, 2, -1, '80000000', '7f800000',
      'ff800000', '7fc01234'])
      add(`${width}-${height}-${zoom}`, width, height, [100.25, -72.75, zoom]);
  }
  const special = ['00000000', '80000000', '00000001', '80000001',
    '7f7fffff', 'ff7fffff', '7f800000', 'ff800000', '7fc01234', '7f801234'];
  for (const bits of special) for (let index = 0; index < 9; ++index) {
    const values = [100, -40, 2, 1, 0, 0, 1, 0, 0];
    values[index] = bits;
    add(`bits-${bits}-${index}`, 1280, 720, values.slice(0, 3), values.slice(3));
  }
  let seed = 0x318927;
  const random = () => {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    return seed;
  };
  for (let index = 0; index < 240; ++index) {
    const scalar = () => (random() % 100000 - 50000) / 64;
    add(`affine-${index}`, random() % 4097, random() % 2161,
      [scalar(), scalar(), (random() % 1024 + 1) / 256],
      Array.from({ length: 6 }, scalar));
  }
  return result;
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
      throw new Error(`Undeclared session-frame import ${item.module}.${item.name}`);
    };
  }
  const e = (await WebAssembly.instantiate(module, imports)).exports;
  const heap = new Uint8Array(e.Nf.buffer), view = new DataView(heap.buffer);
  const put = (at, value) => view.setUint32(at, value, true);
  const allocate = size => {
    const at = e.Qf(size);
    assert(at > 0 && at + size <= heap.length);
    heap.fill(0, at, at + size);
    return at;
  };
  const owner = allocate(2048), entries = allocate(4), entry = allocate(32);
  const entity = allocate(80), flags = allocate(16);
  put(original.owner, owner);
  put(owner + 584, entries);
  put(entity + 64, flags);
  heap[original.sceneInitialized] = 1;
  const observations = [];
  for (const active of [false, true]) for (let mask = 0; mask < 256; ++mask) {
    const bit = index => Number(Boolean(mask & (1 << index)));
    const base = active ? original.primary : 2432;
    heap[original.sceneActive] = Number(active);
    heap[base] = bit(3);
    heap[base + 1] = bit(4);
    heap[base + 2] = bit(0);
    heap[original.warp] = bit(1);
    heap[owner + 5] = bit(2);
    put(owner + 576, bit(5));
    put(entries, bit(5) ? entry : 0);
    put(entry + 12, bit(6) ? entity : 0);
    heap[flags + 12] = bit(7);
    for (const socket of [false, true]) {
      heap[original.socket] = Number(socket);
      e.observe_target();
      observations.push({
        kind: 'G', name: `gate-${Number(active)}-${mask}-${Number(socket)}`,
        active, mask, socket, expected: [e.observe_gate(), heap[original.target]],
      });
    }
  }
  for (let mask = 0; mask < 1024; ++mask) {
    const bit = index => Number(Boolean(mask & (1 << index)));
    heap[original.primary + 2] = bit(0);
    heap[original.warp] = bit(1);
    heap[owner + 5] = bit(2);
    heap[original.primary] = bit(3);
    heap[original.primary + 1] = bit(4);
    put(owner + 576, bit(5));
    put(entries, bit(6) ? entry : 0);
    put(entry + 12, bit(7) ? entity : 0);
    put(entity + 64, bit(8) ? flags : 0);
    heap[flags + 12] = bit(9) ? 5 : 0;
    e.observe_latches(0, 0, 0, 0, 0);
    observations.push({
      kind: 'L', name: `latches-${mask}`, mask,
      expected: [heap[original.primary + 2], heap[original.primary],
        heap[original.primary + 1]],
    });
  }
  const observeNumeric = item => {
    put(original.progress, Number.parseInt(item.progress, 16));
    view.setBigUint64(original.delta, BigInt(`0x${item.delta}`), true);
    heap[original.target] = Number(item.target);
    e.observe_numeric();
    const progress = view.getUint32(original.progress, true).toString(16).padStart(8, '0');
    observations.push({ ...item, expected: [progress, heap[original.offscreen]] });
    return progress;
  };
  for (const item of numericCases()) observeNumeric(item);
  let progress = '00000000';
  for (let frame = 0; frame < 240; ++frame) {
    progress = observeNumeric({ kind: 'N', name: `sequence-${frame}`, progress,
      delta: doubleBits([0, 8, 16, 33, -16, 16.000000953674316][frame % 6]),
      target: frame < 80 || frame >= 120 && frame < 200 });
  }
  for (const progress of [
    '00000000', '80000000', '00000001', '80000001', '38d1b716', '38d1b717',
    '38d1b718', '38d1b719', '3f800000', 'bf800000', '7f800000', 'ff800000',
    '7fc01234', 'ffc01234',
  ]) {
    put(original.progress, Number.parseInt(progress, 16));
    e.observe_threshold();
    observations.push({ kind: 'T', name: `threshold-${progress}`, progress,
      expected: [heap[original.offscreen]] });
  }
  const observeSocket = item => {
    put(original.socketProgress, Number.parseInt(item.progress, 16));
    view.setBigUint64(original.delta, BigInt(`0x${item.delta}`), true);
    heap[original.socket] = Number(item.target);
    e.observe_socket();
    const progress = view.getUint32(original.socketProgress, true)
      .toString(16).padStart(8, '0');
    observations.push({ ...item, expected: [progress] });
    return progress;
  };
  for (const item of numericCases())
    observeSocket({ ...item, kind: 'S', name: item.name.replace('numeric', 'socket') });
  progress = '00000000';
  for (let frame = 0; frame < 240; ++frame) {
    progress = observeSocket({ kind: 'S', name: `socket-sequence-${frame}`, progress,
      delta: doubleBits([0, 8, 16, 33, -16, 16.000000953674316][frame % 6]),
      target: frame < 80 || frame >= 120 && frame < 200 });
  }
  const camera = allocate(64), context = allocate(64);
  for (const item of cameraCases()) {
    const [x, y, zoom, ...parent] = item.values.map(value => Number.parseInt(value, 16));
    put(camera + 4, x);
    put(camera + 8, y);
    put(camera + 12, zoom);
    view.setInt32(camera + 20, item.width, true);
    view.setInt32(camera + 24, item.height, true);
    heap.fill(0, context, context + 64);
    parent.forEach((value, index) => put(context + index * 4, value));
    if (item.kind === 'C') {
      e.observe_camera(camera, context);
      const expected = Array.from({ length: 6 }, (_, index) =>
        view.getUint32(context + index * 4, true).toString(16).padStart(8, '0'));
      observations.push({ ...item, expected: [...expected, heap[context + 48]] });
    } else {
      e.observe_viewport(camera, 0, 0, 0, 0);
      const expected = [32, 36, 40, 44, 48].map(offset =>
        view.getUint32(camera + offset, true).toString(16).padStart(8, '0'));
      observations.push({ ...item, expected });
    }
  }
  e.Pf(context);
  e.Pf(camera);
  for (const at of [flags, entity, entry, entries, owner]) e.Pf(at);
  assert.deepEqual(hostCalls, []);
  return { transformation: patched.transformation, observations, hostCalls };
}

function execute(command, args, environment, input) {
  const result = spawnSync(command, args, { cwd: root, env: environment, input,
    encoding: 'utf8', maxBuffer: 32 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function probeSessionFrame({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const original = await originalObservations();
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-session-frame-'));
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
    const runtime = sdk ? process.execPath : executable;
    const runtimeArgs = sdk ? [executable] : [];
    execute(runtime, runtimeArgs, env);
    const input = original.observations.map(item => item.kind === 'G'
      ? `G ${item.mask} ${Number(item.socket)}`
      : item.kind === 'L' ? `L ${item.mask}`
      : item.kind === 'C' || item.kind === 'V'
        ? `${item.kind} ${item.width} ${item.height} ${item.values.join(' ')}`
      : item.kind === 'T' ? `T ${item.progress}`
      : `${item.kind} ${item.progress} ${item.delta} ${Number(item.target)}`).join('\n') + '\n';
    const rows = execute(runtime, [...runtimeArgs, 'observe'], env, input)
      .trimEnd().split('\n').map(row => row.split(' '));
    assert.equal(rows.length, original.observations.length);
    const observations = original.observations.map((item, index) => {
      const expected = item.expected.map(String), candidate = rows[index];
      const normalize = value => ['N', 'S', 'C', 'V'].includes(item.kind)
        ? value.map((bits, index) => item.kind === 'N' && index === 1 ||
            item.kind === 'C' && index === 6 ? bits : normalizeFloatBits(bits))
        : value;
      const matches = JSON.stringify(normalize(expected)) === JSON.stringify(normalize(candidate));
      return { ...item, candidate, matches };
    });
    const mismatches = observations.filter(item => !item.matches);
    assert.deepEqual(await candidateIdentities(), candidateSources,
      'Candidate source changed during compilation or verification');
    return {
      schema: 'client.session-frame-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: original.transformation, hostCalls: original.hostCalls,
      runtime: sdk ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain,
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources,
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Original target predicate, active-context numeric slice, threshold, socket animation, root UI latch producer, viewport slice and full f891/f797 execute; the complete main frame does not.',
        'Socket predicate, normalized latch snapshot, clock delta and initial progress are declared fixture inputs.',
        'Inactive-context initialization, logical-session replacement and the automatic-action command branch after latch production are not differentially accepted here.',
        'Owned view/follow/scene-byte projection and dispatch order have candidate core assertions, not a complete original frame lifecycle comparison.',
        'NaN payload bits are normalized; all other float result bits and comparison results are exact.',
        'Camera pose, viewport and parent affine are fixture inputs; f2421 follow smoothing, zoom input, shake, map identity and bounds are not executed.',
        'No browser, Ready activation, map resource, entity renderer, server or authorization routine is executed.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const sdkIndex = process.argv.indexOf('--sdk');
  const report = await probeSessionFrame({
    sdk: sdkIndex >= 0 ? process.argv[sdkIndex + 1] : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} observations; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
