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
const sources = [
  'tests/client/camera-map-owner-probe-driver.cpp',
  'client/world/camera_map_owner.cpp',
];
const candidateFiles = [...sources, 'client/world/camera_map_owner.hpp',
  'client/world/camera.hpp', 'client/core/scalar_animation.hpp',
  'client/input/rectangle.hpp', 'client/net/world_view_decode.hpp'];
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
  zoom: [0x287d35, 0x287dc4],
  identity: [0x287df0, 0x287e76],
  zoomTarget: [0x287ecd, 0x287ed9],
  bounds: [0x288380, 0x28847f],
};

function instrument(bytes) {
  const inventory = sections(bytes);
  const byId = id => {
    const section = inventory.find(item => item.id === id);
    assert(section, `Missing section ${id}`);
    return section;
  };
  const functions = byId(3), code = byId(10), exports = byId(7);
  const tr = new Reader(bytes, functions.payload, functions.end);
  const count = tr.unsigned(), typesBegin = tr.offset;
  const types = Array.from({ length: count }, () => tr.unsigned());
  tr.done();
  assert.equal(types[2421 - 362], 54);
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
    { name: 'camera_map', body: Buffer.concat([
      locals, Buffer.from([
        0x20, 1, 0x21, 13,
        0x20, 4, 0x21, 24,
        0x20, 3, 0x21, 4,
        0x20, 0, 0x2a, 2, 0xa0, 1, 0x21, 27,
      ]),
      slice('zoom'), slice('identity'), slice('zoomTarget'),
      Buffer.from([0x20, 24, 0x20, 27, 0x38, 2, 0, 0x0b]),
    ]) },
    { name: 'camera_map_bounds', body: Buffer.concat([
      locals, Buffer.from([
        0x20, 1, 0x28, 2, 20, 0x21, 8,
        0x20, 1, 0x28, 2, 24, 0x21, 5,
        0x20, 1, 0x2a, 2, 12, 0x21, 32,
        0x20, 1, 0x2a, 2, 4, 0x21, 30,
        0x20, 1, 0x2a, 2, 8, 0x21, 31,
      ]),
      slice('bounds'), Buffer.from([
        0x20, 1, 0x20, 30, 0x38, 2, 4,
        0x20, 1, 0x20, 31, 0x38, 2, 8, 0x0b,
      ]),
    ]) },
  ];
  const er = new Reader(bytes, exports.payload, exports.end);
  const exportCount = er.unsigned(), exportsBegin = er.offset;
  const added = observers.map((item, index) => {
    const encoded = Buffer.from(item.name);
    return Buffer.concat([leb(encoded.length), encoded, Buffer.from([0]),
      leb(362 + count + index)]);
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
  for (const item of observers)
    assert.equal(sha256(verifier.take(verifier.unsigned())), sha256(item.body));
  verifier.done();
  return { bytes: patched, transformation: {
    kind: 'append-unchanged-camera-map-slices-and-test-exports',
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
      'Observer wrappers set original locals from declared camera, view, resolved map resource and owning entity inputs.',
      'The profile comparison and enabled byte, zoom limit, decay and lazy identity cache are declared original globals.',
      'Resource resolution and profile/settings initialization are excluded; cached values and a resolved resource are subsystem preconditions.',
      'Bounds observer includes both original absent-resource and disabled-resource branches.',
      'Original f481 pow is called unchanged. No host, transport, credential or protection code is called.',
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
    const value = Number.parseInt(bits, 16) >>> 0;
    if ((value & 0x7f800000) === 0x7f800000 && (value & 0x007fffff)) return 'nan';
  }
  if (bits.length === 16) {
    const value = BigInt(`0x${bits}`);
    if ((value & 0x7ff0000000000000n) === 0x7ff0000000000000n &&
        (value & 0xfffffffffffffn)) return 'nan';
  }
  return bits;
}

function fixtures() {
  const rows = [];
  const axis = (previous, target, timestamp, active) =>
    [floatBits(previous), floatBits(target), doubleBits(timestamp), Number(active)];
  const map = (name, extra = {}) => rows.push({
    kind: 'M', name, initialized: true, cached: 32769, incoming: 32769,
    multiplier: floatBits(1.1), accumulator: floatBits(0.25),
    viewZoom: floatBits(0.75), profile: 0, decay: doubleBits(16), limit: false,
    latchA: floatBits(-7), latchB: floatBits(0.375),
    x: axis(-100, 12.5, 1000.25, true),
    y: axis(100, -24, 1001.5, false), ...extra,
  });
  const bounds = (name, extra = {}) => rows.push({
    kind: 'B', name, present: true, disabled: false, width: 1920, height: 1080,
    extents: [100, 100, 100, 100], x: floatBits(5000),
    y: floatBits(5000), zoom: floatBits(1), ...extra,
  });
  for (const initialized of [false, true])
    for (const cached of [0, 32769, 65537, 0xffffffff])
      for (const incoming of [0, 32769, 65537, 0xffffffff])
        map(`identity-${initialized}-${cached}-${incoming}`,
          { initialized, cached, incoming });
  const floats = [0, -0, 2 ** -149, -(2 ** -149), 0.2, -1,
    0.99999994, 1, 1.00000012, 1.2, 3.4e38, -3.4e38, Infinity, -Infinity, NaN];
  const decays = [-Infinity, -10000, -1, -0, 0, Number.MIN_VALUE,
    0.01, 1, 16, 10000, Infinity, NaN];
  for (const profile of [0, 1, 2, 3]) for (const limit of [false, true])
    for (const multiplier of floats) for (const decay of decays)
      map(`zoom-${profile}-${limit}-${floatBits(multiplier)}-${doubleBits(decay)}`,
        { profile, limit, multiplier: floatBits(multiplier), decay: doubleBits(decay) });
  for (const viewZoom of floats) for (const multiplier of floats)
    for (const limit of [false, true])
      map(`cap-${floatBits(viewZoom)}-${floatBits(multiplier)}-${limit}`,
        { viewZoom: floatBits(viewZoom), multiplier: floatBits(multiplier), limit });
  for (const bits of ['00000000', '80000000', '00000001', '80000001',
    '7f7fffff', 'ff7fffff', '7f800000', 'ff800000', '7fc01234']) {
    for (const incoming of [32769, 65537]) {
      map(`reset-bits-${bits}-${incoming}`, {
        incoming, accumulator: bits, latchA: bits, latchB: bits,
        x: [bits, bits, '7ff8000000001234', 1],
        y: [bits, bits, '8000000000000000', 1],
      });
    }
  }
  for (const present of [false, true]) for (const disabled of [false, true])
    for (const width of [0, -1920, 1920])
      bounds(`resource-${present}-${disabled}-${width}`, { present, disabled, width });
  const viewports = [[1920, 1080], [800, 1200], [3840, 1000], [1, 1],
    [0, 0], [0, 1080], [1920, 0], [-1920, 1080], [1920, -1080],
    [-1920, -1080], [2147483647, -2147483648]];
  const sizes = [[100, 100, 100, 100], [1, 1, 1, 1], [0, 0, 0, 0],
    [1920, 1, 1080, 1], [0xffffffff, 2, 0x80000000, 2],
    [0xffffffff, 0xffffffff, 0xfffffffe, 0xffffffff]];
  for (const [width, height] of viewports) for (const extents of sizes)
    for (const zoom of floats)
      bounds(`bounds-${width}-${height}-${extents.join('-')}-${floatBits(zoom)}`,
        { width, height, extents, zoom: floatBits(zoom) });
  for (const field of ['x', 'y']) for (const value of floats)
    bounds(`position-${field}-${floatBits(value)}`, { [field]: floatBits(value) });
  let seed = 0x2421ca;
  const random = () => {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    return seed;
  };
  const raw = () => random().toString(16).padStart(8, '0');
  for (let index = 0; index < 512; ++index) {
    map(`random-map-${index}`, {
      initialized: (random() & 1) !== 0, cached: random(), incoming: random(),
      multiplier: raw(), accumulator: raw(), viewZoom: raw(),
      profile: index % 4, decay: doubleBits((random() % 200000 - 100000) / 100),
      limit: (random() & 1) !== 0,
    });
    bounds(`random-bounds-${index}`, {
      width: random() | 0, height: random() | 0,
      extents: [random(), random(), random(), random()],
      x: raw(), y: raw(), zoom: raw(),
    });
  }
  for (let index = 0; index < 240; ++index) {
    map(`sequence-${index}`, {
      sequence: index, initialized: index !== 0, cached: 0xffffffff,
      incoming: [32769, 32769, 65537, 65537, 0, 32769][Math.floor(index / 40)],
      viewZoom: floatBits([0.25, 0.75, 1, 1.5][index % 4]),
      profile: index % 4, decay: doubleBits([0, 1, 16, -1][index % 4]),
      limit: index % 17 === 0,
      x: axis(-100, index * 12.5, 1000 + index * 16, true),
      y: axis(100, -index * 7, 1001 + index * 16, index % 3 !== 0),
    });
  }
  return rows;
}

function command(row) {
  if (row.kind === 'M') return ['M', Number(row.initialized), row.cached,
    row.incoming, row.multiplier, row.accumulator, row.viewZoom, row.profile,
    row.decay, Number(row.limit), row.latchA, row.latchB, ...row.x, ...row.y].join(' ');
  return ['B', Number(row.present), Number(row.disabled), row.width, row.height,
    ...row.extents, row.x, row.y, row.zoom].join(' ');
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
    imports[item.module] ??= {};
    imports[item.module][item.name] = (...args) => {
      hostCalls.push({ module: item.module, name: item.name, args: args.map(String) });
      throw new Error(`Unexpected original import ${item.module}.${item.name}`);
    };
  }
  const { exports: e } = await WebAssembly.instantiate(module, imports);
  const view = new DataView(e.Nf.buffer);
  const put = (at, value) => view.setUint32(at, value, true);
  const byte = (at, value) => view.setUint8(at, Number(value));
  const float = (at, bits) => put(at, Number.parseInt(bits, 16));
  const double = (at, bits) => view.setBigUint64(at, BigInt(`0x${bits}`), true);
  const bits32 = at => view.getUint32(at, true).toString(16).padStart(8, '0');
  const bits64 = at => view.getBigUint64(at, true).toString(16).padStart(16, '0');
  // Diagnostic-only storage, separate from the original static data and stack.
  const camera = 0x1000000, component = 0x1000100, resource = 0x1000200;
  const owner = 0x1000300, entity = 0x1000310, output = 0x1000350;
  const observations = [];
  const projectAxis = offset => [bits32(component + offset + 4),
    bits32(component + offset), bits64(component + offset + 8),
    String(view.getUint8(component + offset + 16))];
  for (const row of fixtures()) {
    if (row.kind === 'M') {
      if (row.sequence > 0) {
        const previous = observations.at(-1).expected;
        row.cached = Number(previous[0]);
        row.multiplier = previous[1];
        row.accumulator = previous[2];
        row.latchA = previous[3];
        row.latchB = previous[4];
        row.x[0] = previous[5];
        row.y[0] = previous[9];
      }
      byte(5315840, row.initialized); put(5315836, row.cached);
      put(6259968, 123); put(5438104, row.profile === 3 ? 124 : 123);
      byte(6259962, row.profile === 2 || row.profile === 3);
      byte(5774515, row.limit); double(5773992, row.decay);
      float(camera + 16, row.multiplier); float(camera + 12, row.accumulator);
      float(camera + 28, row.latchA); float(camera + 80, row.latchB);
      float(component + 160, row.viewZoom);
      put(owner, entity); put(entity + 28, row.incoming);
      for (const [index, axis] of [row.x, row.y].entries()) {
        const offset = component + (index ? 136 : 56);
        float(offset + 4, axis[0]); float(offset, axis[1]);
        double(offset + 8, axis[2]); byte(offset + 16, axis[3]);
      }
      e.camera_map(component, camera, 0, owner, output);
      observations.push({ ...row, expected: [
        String(view.getUint32(5315836, true)), bits32(camera + 16),
        bits32(camera + 12), bits32(camera + 28), bits32(camera + 80),
        ...projectAxis(56), ...projectAxis(136), bits32(output),
      ] });
      assert.equal(view.getUint8(5315840), 1);
    } else {
      put(camera + 20, row.width); put(camera + 24, row.height);
      float(camera + 4, row.x); float(camera + 8, row.y); float(camera + 12, row.zoom);
      [116, 124, 120, 128].forEach((offset, index) => put(resource + offset, row.extents[index]));
      byte(resource + 132, row.disabled);
      e.camera_map_bounds(row.present ? resource : 0, camera, 0, 0, 0);
      observations.push({ ...row, expected: [
        bits32(camera + 4), bits32(camera + 8), bits32(camera + 12),
      ] });
    }
  }
  assert.deepEqual(hostCalls, []);
  return { transformation: patched.transformation, observations, hostCalls };
}

function execute(command, args, env, input) {
  const result = spawnSync(command, args, {
    cwd: root, env, input, encoding: 'utf8', maxBuffer: 32 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function probeCameraMapOwner({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const original = await originalObservations();
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-camera-map-owner-'));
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
      '-fno-exceptions', '-fno-rtti', '-fno-fast-math', '-ffp-contract=off',
      '-fno-associative-math', '-fno-finite-math-only', '-Iclient', ...sources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const rows = execute(sdk ? process.execPath : executable,
      sdk ? [executable] : [], env,
      original.observations.map(command).join('\n') + '\n')
      .trimEnd().split('\n').map(line => line.trim().split(' '));
    assert.equal(rows.length, original.observations.length);
    const observations = original.observations.map((item, index) => {
      const candidate = rows[index];
      const matches = item.expected.length === candidate.length &&
        item.expected.every((value, field) =>
          (item.kind === 'M' && field === 0) ? value === candidate[field]
            : normalize(value) === normalize(candidate[field]));
      return { ...item, candidate, matches };
    });
    const mismatches = observations.filter(item => !item.matches);
    assert.deepEqual(await identities(), candidateSources,
      'Candidate source changed during verification');
    return {
      schema: 'client.camera-map-owner-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: original.transformation, hostCalls: original.hostCalls,
      runtime: sdk ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain,
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      environment: {
        node: process.version, v8: process.versions.v8, platform: process.platform,
        architecture: process.arch, osRelease: os.release(), endianness: os.endianness(),
      },
      candidateSources, observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'This executes four unchanged f2421 slices, not a complete f2421 frame or browser scene.',
        'Resolved resource/view owners, cached profile settings and renderer state are declared fixture inputs; their lifecycle is not accepted.',
        'The original lazy identity cache, complete owning handle comparison, profile predicate, cap/floor stores, reset writes and bounds branch execute unchanged.',
        'Candidate transition events are projected onto the two original renderer latch writes; renderer integration remains absent.',
        'NaN payloads are normalized; all other state and result bits must match exactly.',
        'Native standard pow may differ from Emscripten; a native pass is not a substitute for pinned SDK verification.',
        'No authorization, transport codec, credential or protection algorithm, server or browser is executed.',
        'No complete homepage, original pixels, map loading, final smoothing/shake, gameplay or production replacement is claimed.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const sdkIndex = process.argv.indexOf('--sdk');
  const report = await probeCameraMapOwner({
    sdk: sdkIndex >= 0 ? process.argv[sdkIndex + 1] : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} observations; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
