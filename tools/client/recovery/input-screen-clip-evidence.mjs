import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { addFunctionExports, openOriginal, sections } from './original-runner.mjs';
import { ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { Reader } from './wasm-inventory.mjs';
import { openSettingsContentOriginal } from './settings-content-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const identity = [1, 0, 0, 1, 0, 0];
const exportsAdded = {
  observe_rectangle: 418, observe_register: 426,
  observe_pathCache: 471, observe_pathHit: 949, observe_copyPath: 2489,
  observe_destroyPathStorage: 371, observe_free: 362,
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

function appendCaptureObserver(wasm) {
  const inventory = sections(wasm);
  const functions = inventory.find(item => item.id === 3);
  const code = inventory.find(item => item.id === 10);
  const types = inventory.find(item => item.id === 1);
  const typeReader = new Reader(wasm, types.payload, types.end);
  const signatures = typeReader.vector(reader => {
    assert.equal(reader.byte(), 0x60);
    return {
      parameters: reader.vector(item => item.byte()),
      results: reader.vector(item => item.byte()),
    };
  });
  typeReader.done();
  assert.deepEqual(signatures[8], { parameters: [], results: [0x7f] });
  assert.deepEqual(signatures[11], { parameters: [], results: [] });
  const functionReader = new Reader(wasm, functions.payload, functions.end);
  const count = functionReader.unsigned(), entries = functionReader.offset;
  const codeReader = new Reader(wasm, code.payload, code.end);
  assert.equal(codeReader.unsigned(), count);
  const bodiesBegin = codeReader.offset, bodyHashes = [];
  let locals;
  for (let index = 0; index < count; ++index) {
    const length = codeReader.unsigned(), start = codeReader.offset;
    codeReader.take(length);
    bodyHashes.push(sha256(wasm.subarray(start, start + length)));
    if (index + 362 === 1925) {
      assert.equal(start, 1693916);
      assert.equal(start + length, 1715998);
      const reader = new Reader(wasm, start, start + length);
      assert.deepEqual(reader.vector(item => [item.unsigned(), item.byte()]),
        [[15, 0x7f], [3, 0x7e], [8, 0x7d], [6, 0x7c]]);
      assert.equal(reader.offset, 0x19d8e5);
      locals = wasm.subarray(start, reader.offset);
    }
  }
  codeReader.done();
  assert(locals);
  const regions = [
    { role: 'original-stack-allocation', begin: 0x19d8e5, end: 0x19d8ef },
    { role: 'original-retained-capture-branch', begin: 0x19ef0b, end: 0x19f004 },
  ];
  const instructions = regions.map(region => wasm.subarray(region.begin, region.end));
  assert.equal(instructions[0].toString('hex'), '230041c0046b22042400');
  const epilogue = Buffer.concat([
    Buffer.from([0x20, 4, 0x41]), leb(576),
    Buffer.from([0x6a, 0x24, 0, 0x20, 8, 0x0b]),
  ]);
  const body = Buffer.concat([locals, ...instructions, epilogue]);
  const replacements = new Map([
    [3, Buffer.concat([leb(count + 1),
      wasm.subarray(entries, functions.end), leb(8)])],
    [10, Buffer.concat([leb(count + 1), wasm.subarray(bodiesBegin, code.end),
      leb(body.length), body])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(item => {
    const payload = replacements.get(item.id);
    return payload ? Buffer.concat([Buffer.from([item.id]), leb(payload.length), payload])
      : wasm.subarray(item.start, item.end);
  })]);
  const patched = addFunctionExports(appended, {
    ...exportsAdded, observe_retainedCapture: 362 + count,
  });
  const after = sections(patched.bytes);
  const preservedSections = inventory.filter(item => ![3, 7, 10].includes(item.id))
    .map(item => {
      const next = after.find(candidate => candidate.id === item.id);
      const digest = sha256(wasm.subarray(item.start, item.end));
      assert.equal(sha256(patched.bytes.subarray(next.start, next.end)), digest);
      return { section: item.id, sha256: digest };
    });
  const nextCode = after.find(item => item.id === 10);
  const reader = new Reader(patched.bytes, nextCode.payload, nextCode.end);
  assert.equal(reader.unsigned(), count + 1);
  for (const expected of bodyHashes)
    assert.equal(sha256(reader.take(reader.unsigned())), expected);
  assert.equal(sha256(reader.take(reader.unsigned())), sha256(body));
  reader.done();
  return {
    bytes: patched.bytes,
    transformation: {
      kind: 'append-original-retained-capture-branch-and-test-exports',
      originalFunctionBodiesUnchanged: true, originalBodyCount: count,
      originalBodyIdentitiesSha256: sha256(Buffer.from(bodyHashes.join('\n'))),
      capturedFunction: 1925,
      regions: regions.map((region, index) => ({
        ...region, instructionsSha256: sha256(instructions[index]),
      })),
      helperType: 8, helperBodySha256: sha256(body),
      epilogueHex: epilogue.toString('hex'), preservedSections,
      instrumentedSha256: sha256(patched.bytes),
    },
  };
}

async function openCaptureOriginal() {
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = appendCaptureObserver(wasm);
  const module = await WebAssembly.compile(patched.bytes);
  const imports = {}, hostCalls = [];
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      hostCalls.push({ module: entry.module, name: entry.name, args: args.map(String) });
      throw new Error(`Unexpected host import ${entry.module}.${entry.name}`);
    };
  }
  const instance = await WebAssembly.instantiate(module, imports);
  return { instance, hostCalls, transformation: patched.transformation };
}

function access(instance) {
  const e = instance.exports;
  const view = () => new DataView(e.Nf.buffer);
  const bytes = () => new Uint8Array(e.Nf.buffer);
  const put = (at, value) => view().setUint32(at, value, true);
  const get = at => view().getUint32(at, true);
  const float = (at, value) => view().setFloat32(at, value, true);
  const alloc = size => {
    const at = e.Qf(size);
    assert(at > 0);
    bytes().fill(0, at, at + size);
    return at;
  };
  const context = alloc(240), point = alloc(8);
  const rectangle = (rect, matrix = identity) => {
    const at = alloc(432);
    matrix.forEach((value, index) => float(context + index * 4, value));
    e.observe_rectangle(at, context, ...rect);
    return at;
  };
  const cache = pathAt => {
    const at = alloc(16);
    e.observe_pathCache(at, pathAt, 0);
    return at;
  };
  const hit = (cached, xy) => {
    xy.forEach((value, index) => float(point + index * 4, value));
    return e.observe_pathHit(cached, point);
  };
  const releaseCache = cached => {
    const storage = get(cached);
    if (storage) {
      const count = get(storage);
      assert(count > 0);
      put(storage, count - 1);
      if (count === 1) {
        e.observe_destroyPathStorage(storage + 4);
        e.observe_free(storage);
      }
      put(cached, 0);
    }
    e.observe_free(cached);
  };
  const pathData = pathAt => {
    const pointsAt = get(pathAt + 256), pointCount = get(pathAt + 260);
    const verbsAt = get(pathAt + 300), verbCount = get(pathAt + 304);
    assert(pointCount <= 256 && verbCount <= 256);
    return {
      pointCount, verbCount,
      points: Array.from({ length: pointCount }, (_, index) => [
        view().getFloat32(pointsAt + index * 8, true),
        view().getFloat32(pointsAt + index * 8 + 4, true),
      ]),
      pointBits: Array.from({ length: pointCount }, (_, index) => [
        get(pointsAt + index * 8), get(pointsAt + index * 8 + 4),
      ]),
      verbs: Array.from(bytes().subarray(verbsAt, verbsAt + verbCount)),
    };
  };
  const register = (target, region, clip) => {
    e.observe_copyPath(5439712, clip + 4);
    bytes()[5440140] = 1;
    put(5438124, 0);
    e.observe_register(target, region);
    assert.equal(get(5438124), 1);
    return cache(target + 8);
  };
  return { e, view, bytes, put, get, float, alloc, rectangle, cache, hit,
    pathData, register, releaseCache };
}

async function observeCorners() {
  const original = await openOriginal(exportsAdded);
  const state = access(original.instance);
  const { alloc, rectangle, register, hit, pathData, releaseCache } = state;
  const floatBits = value => {
    const buffer = new ArrayBuffer(4), view = new DataView(buffer);
    view.setFloat32(0, value, true);
    return view.getUint32(0, true);
  };
  const rows = [];
  for (const [name, regionRect, clipRect, matrix] of [
    ['contained', [0, 0, 30, 30], [5, 5, 20, 20], identity],
    ['partial', [0, 0, 30, 30], [20, 10, 20, 20], identity],
    ['scale-1.25-separated', [0, 0, 30, 30], [20, 10, 20, 20],
      [1.25, 0, 0, 1.25, 16, 32]],
    ['scale-1.25-positive', [0, 0, 30, 30], [20, 40, 20, 20],
      [1.25, 0, 0, 1.25, 16, 32]],
    ['scale-0.75', [0, 0, 30, 30], [20, 10, 20, 20], [0.75, 0, 0, 0.75, 12.5, 8.75]],
    ['credits-partial', [15, 481.39996337890625, 290, 30],
      [10, 10, 620, 490], identity],
    ['touching-edge', [0, 0, 10, 10], [10, 0, 10, 10], identity],
    ['touching-corner', [0, 0, 10, 10], [10, 10, 10, 10], identity],
    ['zero-width', [0, 0, 20, 20], [5, 0, 0, 20], identity],
    ['zero-height', [0, 0, 20, 20], [0, 5, 20, 0], identity],
    ['nan-clip-width', [0, 0, 20, 20], [0, 0, NaN, 20], identity],
  ]) {
    const region = rectangle(regionRect, matrix), clip = rectangle(clipRect);
    const target = alloc(640), cached = register(target, region, clip);
    const live = pathData(target + 8);
    const source = pathData(region + 4), scissor = pathData(clip + 4);
    const canonical = [];
    if (source.points.length === 4 && scissor.points.length === 4 &&
        [...source.points.flat(), ...scissor.points.flat()].every(Number.isFinite)) {
      const left = Math.max(Math.min(...source.points.map(xy => xy[0])),
        Math.min(...scissor.points.map(xy => xy[0])));
      const top = Math.max(Math.min(...source.points.map(xy => xy[1])),
        Math.min(...scissor.points.map(xy => xy[1])));
      const right = Math.min(Math.max(...source.points.map(xy => xy[0])),
        Math.max(...scissor.points.map(xy => xy[0])));
      const bottom = Math.min(Math.max(...source.points.map(xy => xy[1])),
        Math.max(...scissor.points.map(xy => xy[1])));
      if (left < right && top < bottom)
        canonical.push([left, top], [right, top], [right, bottom], [left, bottom]);
    }
    const points = [...live.points, ...canonical, [0, 0], [10, 10], [25, 25]];
    if (canonical.length)
      points.push([Math.fround((canonical[0][0] + canonical[2][0]) / 2),
        Math.fround((canonical[0][1] + canonical[2][1]) / 2)]);
    const canonicalBits = canonical.map(xy => xy.map(floatBits));
    assert.deepEqual(live.pointBits, canonicalBits, `${name} live point order/bits`);
    rows.push({ name, region: regionRect, clip: clipRect, matrix, live,
      canonical, canonicalBits, orderedCanonicalMatch: true,
      hits: points.map(xy => ({ point: xy, hit: hit(cached, xy) })) });
    releaseCache(cached);
  }
  assert.deepEqual(original.hostCalls, []);
  return { transformation: original.transformation, rows, hostCalls: original.hostCalls };
}

async function observeCapture() {
  const original = await openCaptureOriginal();
  const state = access(original.instance);
  const { e, alloc, rectangle, register, hit, pathData, bytes, put, get,
    releaseCache } = state;
  const region = rectangle([0, 0, 20, 20]);
  const normalClip = rectangle([5, 5, 10, 10]);
  const emptyClip = rectangle([5, 5, 0, 10]);
  const target = alloc(640);
  const valid = register(target, region, normalClip);
  assert.equal(hit(valid, [10, 10]), 1);
  releaseCache(valid);
  const empty = register(target, region, emptyClip);
  const emptyHits = [[0, 0], [5, 5], [10, 10], [5, 15]].map(point => ({
    point, hit: hit(empty, point),
  }));
  assert(emptyHits.every(item => item.hit === 0));
  const rows = [];
  for (const [name, retained, targetGeneration, released, expectedSelected] of [
    ['current-held-after-empty-clip', true, 37, false, true],
    ['stale-held-after-empty-clip', true, 36, false, false],
    ['stale-release-after-empty-clip', true, 36, true, true],
    ['capture-disabled-after-empty-clip', false, 37, false, false],
  ]) {
    bytes().fill(0, target + 436, target + 640);
    bytes()[target + 436] = 1;
    bytes()[target + 445] = Number(retained);
    put(target + 448, targetGeneration);
    put(5438088, target);
    put(5438104, 37);
    bytes()[5774513] = 0;
    bytes()[5774514] = 0;
    bytes()[5775025] = Number(released);
    const selected = e.observe_retainedCapture();
    assert.equal(selected, expectedSelected ? target : 0);
    assert.equal(hit(empty, [10, 10]), 0);
    const after = {
      primaryDown: Boolean(bytes()[target + 436]),
      released: Boolean(bytes()[target + 440]),
      hovered: Boolean(bytes()[target + 442]), generation: get(target + 448),
    };
    if (expectedSelected) {
      assert.equal(after.hovered, true);
      assert.equal(after.generation, 37);
      assert.equal(after.primaryDown, !released);
      assert.equal(after.released, released);
    }
    rows.push({ name, retained, targetGeneration, released, selected: Boolean(selected), after });
  }
  assert.deepEqual(original.hostCalls, []);
  const emptyPath = pathData(target + 8);
  releaseCache(empty);
  return { transformation: original.transformation, emptyPath,
    emptyHits, rows, hostCalls: original.hostCalls };
}

async function observeCreditsLifetime() {
  const original = await openSettingsContentOriginal({
    observationExports: {
      observe_pathCache: 471, observe_pathHit: 949,
      observe_destroyPathStorage: 371, observe_free: 362,
    },
  });
  const { e, alloc, view, put, get } = original.state;
  const state = access({ exports: e });
  const roots = [1672, 2392].map(offset => original.contentRoots[3] + offset);
  const point = alloc(8), rows = [];
  let previousPoints = [];
  for (const [name, limits] of [
    ['normal', [640, 608, 640, 608]],
    ['partial', [640, 510, 640, 510]],
    ['zero-after-valid', [0, 0, 0, 0]],
    ['zero-again', [0, 0, 0, 0]],
    ['normal-again', [640, 608, 640, 608]],
    ['nan-layout-width', [NaN, 608, NaN, 608]],
    ['normal-after-nan', [640, 608, 640, 608]],
  ]) {
    put(5438124, 0);
    for (const at of roots) state.bytes()[at + 628] = 0;
    original.measure({ selected: 3, target: 'content', render: true, limits });
    const inlinePoints = roots.map(at => Array.from({ length: 4 }, (_, index) => [
      view().getFloat32(at + 8 + index * 8, true),
      view().getFloat32(at + 12 + index * 8, true),
    ]));
    const positions = [...inlinePoints, ...previousPoints].flatMap(points => [
      ...points,
      [Math.fround(points.reduce((sum, xy) => sum + xy[0], 0) / 4),
        Math.fround(points.reduce((sum, xy) => sum + xy[1], 0) / 4)],
    ]);
    positions.push([0, 0], [10, 10], [100, 100], [320, 480], [320, 510]);
    const targets = roots.map((at, index) => {
      const cached = alloc(16);
      e.observe_pathCache(cached, at + 8, 0);
      const registered = Boolean(state.bytes()[at + 628]);
      const live = state.pathData(at + 8);
      const hits = positions.map(xy => {
        xy.forEach((value, axis) => view().setFloat32(point + axis * 4, value, true));
        return { point: xy, hit: e.observe_pathHit(cached, point) };
      });
      state.releaseCache(cached);
      return { registered, live, inlinePoints: inlinePoints[index], hits,
        routedRegion: !registered ? null : hits.some(item => item.hit) ? live.points : [] };
    });
    previousPoints = inlinePoints;
    rows.push({ name, limits, registrations: get(5438124), targets });
  }
  return { transformation: original.transformation, rows };
}

export async function probeInputScreenClipEvidence() {
  const corners = await observeCorners();
  const capture = await observeCapture();
  const creditsLifetime = await observeCreditsLifetime();
  return {
    schema: 'client.input-screen-clip-original-evidence/1',
    originalSha256: ORIGINAL_SHA,
    probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    functions: { rectangle: 418, register: 426, pathCache: 471, pathHit: 949,
      copyPath: 2489, destroyPathStorage: 371, free: 362,
      retainedCapture: 1925, creditsRender: 3710 },
    temporaryPathCacheLifetime: 'fresh-cache-released-after-each-observation',
    corners, capture, creditsLifetime,
    limitations: [
      'Local original Wasm only; ordinary shell probes, not REA Evidence.',
      'Corner observations are bounded to finite axis-aligned Settings scale/translation geometry.',
      'The capture observer copies only original f1925 retained-capture instructions, not full input routing.',
      'Capture press/secondary flags are false; null release-touch storage is caller-prepared.',
      'Credits uses retained original constructor regions and controlled layout/host metrics.',
      'No natural browser/frame/touch/account flow is executed.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 3, 'Pass a new report JSON path');
  const report = await probeInputScreenClipEvidence();
  await fs.writeFile(process.argv[2], `${JSON.stringify(report, (_, value) =>
    Number.isNaN(value) ? 'NaN' : value, 2)}\n`, { flag: 'wx' });
  console.log(JSON.stringify({
    output: path.resolve(process.argv[2]),
    corners: report.corners.rows.map(row => ({
      name: row.name, live: row.live.points,
      orderedCanonicalMatch: row.orderedCanonicalMatch,
    })),
    capture: report.capture.rows,
    lifetime: report.creditsLifetime.rows.map(row => ({
      name: row.name, targets: row.targets.map(target => ({
        registered: target.registered, livePoints: target.live.points,
        routedRegion: target.routedRegion,
      })),
    })),
  }, null, 2));
}
