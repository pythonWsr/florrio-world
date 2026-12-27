import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { addFunctionExports, root } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { openCandidate } from './candidate-runner.mjs';
import { probeWebArrival } from './world-probe.mjs';

export async function nativeWebPathCase() {
  const report = await probeWebArrival({ captureGeometry: true });
  const geometry = report.observations[0].frames[0].geometry;
  const points = Buffer.from(geometry.pointsHex, 'hex');
  return { name: 'web', width: 3, cap: 1, join: 1, miterLimit: 1,
    points: Array.from({ length: geometry.pointCount }, (_, index) =>
      [points.readFloatLE(index * 8), points.readFloatLE(index * 8 + 4)]),
    verbs: [...Buffer.from(geometry.operationsHex, 'hex')] };
}

export function nativePathCases() {
  const base = [
    { name: 'empty', points: [], verbs: [] },
    { name: 'move', points: [[4, 7]], verbs: [0] },
    { name: 'horizontal', points: [[0, 0], [40, 0]], verbs: [0, 1] },
    { name: 'vertical', points: [[0, 0], [0, 40]], verbs: [0, 1] },
    { name: 'diagonal', points: [[-4, 7], [30, -13]], verbs: [0, 1] },
    { name: 'zero-line', points: [[4, 7], [4, 7]], verbs: [0, 1] },
    { name: 'corner', points: [[0, 0], [40, 0], [40, 40]], verbs: [0, 1, 1] },
    { name: 'triangle', points: [[0, 0], [40, 0], [40, 40]], verbs: [0, 1, 1, 5] },
    { name: 'quadratic', points: [[0, 0], [20, -10], [40, 0]], verbs: [0, 2] },
    { name: 'closed-quadratic', points: [[0, 0], [20, -10], [40, 0], [20, 20], [0, 0]],
      verbs: [0, 2, 2, 5] },
  ].map(row => ({ width: 3, cap: 1, join: 1, miterLimit: 1, ...row }));
  return [...base, ...base.slice(2, 9).flatMap(row => [0.5, 6, 12].map(width => ({
    ...row, name: `${row.name}-${width}`, width,
  })))];
}

export async function openNativePathOriginal() {
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  const js = await fs.readFile(path.join(root, 'reference/52618cae/client.js'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, { observe_native_stroke: 403, observe_native_conic: 1561 });
  const module = await WebAssembly.compile(patched.bytes), imports = {}, hostCalls = [];
  let exports;
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      hostCalls.push({ module: entry.module, name: entry.name, args });
      if (entry.module === 'a' && entry.name === 'Ka') {
        const [destination, source, length] = args;
        const memory = new Uint8Array(exports.Nf.buffer);
        assert(destination + length <= memory.length && source + length <= memory.length);
        memory.copyWithin(destination, source, source + length);
        return 0;
      }
      throw new Error(`Undeclared original native-path import ${entry.module}.${entry.name}`);
    };
  }
  const instance = await WebAssembly.instantiate(module, imports);
  exports = instance.exports;
  const original = { instance, hostCalls, transformation: patched.transformation, originalSha256: sha256(wasm) };
  const heap = new Uint8Array(exports.Nf.buffer), view = new DataView(exports.Nf.buffer);
  const put = (at, value) => view.setUint32(at, value >>> 0, true);
  const allocate = size => {
    const pointer = exports.Qf(Math.max(size, 16));
    assert(pointer > 0 && pointer + size <= heap.length, 'Original native-path allocation failed');
    heap.fill(0, pointer, pointer + Math.max(size, 16));
    return pointer;
  };
  const read = at => view.getUint32(at, true);
  const conicInput = allocate(28), conicOutput = allocate(40);
  function flatten(observation) {
    const points = [], verbs = [];
    let point = 0, weight = 0, position;
    for (const verb of observation.verbs) {
      if (verb === 0 || verb === 1) {
        position = observation.points[point++];
        points.push(position); verbs.push(verb);
      } else if (verb === 2) {
        points.push(observation.points[point++]);
        position = observation.points[point++];
        points.push(position); verbs.push(2);
      } else if (verb === 3) {
        const control = observation.points[point++], end = observation.points[point++];
        [...position, ...control, ...end, observation.conicWeights[weight++]].forEach((value, coordinate) =>
          view.setFloat32(conicInput + coordinate * 4, value, true));
        assert.equal(exports.observe_native_conic(conicInput, conicOutput, 1), 2);
        for (let index = 1; index < 5; ++index) points.push([
          view.getFloat32(conicOutput + index * 8, true),
          view.getFloat32(conicOutput + index * 8 + 4, true),
        ]);
        verbs.push(2, 2);
        position = end;
      } else {
        assert.equal(verb, 5);
        verbs.push(verb);
      }
    }
    assert.equal(point, observation.points.length); assert.equal(weight, observation.conicWeights.length);
    const bytes = Buffer.alloc(points.length * 8);
    points.forEach((item, index) => item.forEach((value, coordinate) =>
      bytes.writeFloatLE(value, index * 8 + coordinate * 4)));
    return { pointCount: points.length, verbCount: verbs.length, conicCount: 0,
      pointsHex: bytes.toString('hex'), verbsHex: Buffer.from(verbs).toString('hex'), conicWeightsHex: '' };
  }
  function execute(row) {
    assert(Array.isArray(row.points) && Array.isArray(row.verbs));
    assert(row.points.length < 10000 && row.verbs.length < 10000);
    const input = allocate(432), output = allocate(432);
    const points = allocate(row.points.length * 8), verbs = allocate(row.verbs.length);
    const conics = allocate((row.conicWeights?.length ?? 0) * 4);
    row.points.forEach((point, index) => {
      assert.equal(point.length, 2);
      point.forEach((value, coordinate) => view.setFloat32(points + index * 8 + coordinate * 4, value, true));
    });
    heap.set(row.verbs, verbs);
    row.conicWeights?.forEach((value, index) => view.setFloat32(conics + index * 4, value, true));
    put(input + 256, points); put(input + 260, row.points.length); put(input + 264, row.points.length * 2);
    put(input + 300, verbs); put(input + 304, row.verbs.length); put(input + 308, row.verbs.length * 2);
    put(input + 376, conics); put(input + 380, row.conicWeights?.length ?? 0);
    put(input + 384, (row.conicWeights?.length ?? 0) * 2);
    put(input + 392, 4); put(input + 400, 0xffffffff);
    exports.observe_native_stroke(output, input, row.width, row.cap, row.join, row.miterLimit);
    const pointCount = read(output + 260), verbCount = read(output + 304), conicCount = read(output + 380);
    assert(pointCount < 100000 && verbCount < 100000 && conicCount < 100000);
    const outputPoints = Array.from({ length: pointCount }, (_, index) => [
      view.getFloat32(read(output + 256) + index * 8, true),
      view.getFloat32(read(output + 256) + index * 8 + 4, true),
    ]);
    const outputVerbs = [...heap.subarray(read(output + 300), read(output + 300) + verbCount)];
    const outputConics = Array.from({ length: conicCount }, (_, index) =>
      view.getFloat32(read(output + 376) + index * 4, true));
    const hex = (pointer, length) => Buffer.from(heap.subarray(pointer, pointer + length)).toString('hex');
    const observation = { name: row.name, input: row, pointCount, verbCount, conicCount, points: outputPoints,
      verbs: outputVerbs, conicWeights: outputConics,
      pointsHex: hex(read(output + 256), pointCount * 8),
      verbsHex: hex(read(output + 300), verbCount),
      conicWeightsHex: hex(read(output + 376), conicCount * 4) };
    return { ...observation, flattened: flatten(observation) };
  }
  return { execute, original };
}

export async function probeNativePath({ cases = nativePathCases() } = {}) {
  const { execute, original } = await openNativePathOriginal();
  const observations = cases.map(execute);
  assert(original.hostCalls.every(call => call.module === 'a' && call.name === 'Ka'));
  return { schema: 'client.native-path-observation/1', build: BUILD,
    functions: { stroke: 403, conicToQuadratics: 1561, recursiveConicChop: 1399 },
    mode: 'original-isolated-function', transformation: original.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    originalSha256: original.originalSha256, environment: { node: process.version, v8: process.versions.v8,
      platform: process.platform, architecture: process.arch, osRelease: os.release() },
    observations, hostCalls: original.hostCalls, semanticAcceptance: false,
    boundaries: ['Input is a typed externally prepared native path, not a natural full-client entry.',
      'The candidate scope is round caps and joins for line/quadratic contours at scale 1.',
      'Cubic/conic stroke inputs and non-round cap/join modes are not implemented or accepted.',
      'Observations are original point/verb/weight arrays, not candidate execution or pixels.'] };
}

export async function compareNativePath(candidateDirectory, original, { flattened = false } = {}) {
  original ??= await probeNativePath();
  const candidate = await openCandidate(candidateDirectory);
  const exports = candidate.exports, view = new DataView(exports.Nf.buffer);
  const heap = new Uint8Array(exports.Nf.buffer);
  const observations = [], mismatches = [];
  for (const originalObservation of original.observations) {
    const row = originalObservation.input, expected = flattened ? originalObservation.flattened : originalObservation;
    const points = exports.Qf(row.points.length * 8 + 8);
    const verbs = exports.Qf(row.verbs.length + 8);
    row.points.forEach((point, index) => point.forEach((value, coordinate) =>
      view.setFloat32(points + index * 8 + coordinate * 4, value, true)));
    heap.set(row.verbs, verbs);
    const entry = flattened ? exports.native_path_stroke_round_flattened : exports.native_path_stroke_round;
    const result = entry(points, row.points.length, verbs, row.verbs.length, row.width);
    const read = offset => view.getUint32(result + offset, true);
    const hex = (pointer, bytes) => Buffer.from(heap.subarray(pointer, pointer + bytes)).toString('hex');
    const observation = { name: row.name, pointCount: read(0), verbCount: read(4), conicCount: read(8),
      pointsHex: hex(read(12), read(0) * 8), verbsHex: hex(read(16), read(4)),
      conicWeightsHex: hex(read(20), read(8) * 4) };
    for (const key of ['pointCount', 'verbCount', 'conicCount', 'pointsHex', 'verbsHex', 'conicWeightsHex']) {
      if (observation[key] !== expected[key]) mismatches.push({ name: row.name, field: key,
        original: expected[key], candidate: observation[key] });
    }
    observations.push(observation);
    exports.Pf(points); exports.Pf(verbs);
  }
  return { schema: 'client.native-path-comparison/1', build: BUILD,
    candidateSha256: candidate.manifest.wasm.sha256, configuration: candidate.manifest.configuration, flattened,
    compared: observations.length, mismatches, observations, semanticAcceptance: false };
}

export async function recordNativePath({ out, candidates }) {
  assert(out && Array.isArray(candidates) && candidates.length > 0, 'Output and candidate directories are required');
  const directory = path.resolve(out);
  await fs.mkdir(path.dirname(directory), { recursive: true });
  await fs.mkdir(directory);
  const cases = [...nativePathCases(), await nativeWebPathCase()];
  const originals = [];
  for (let repeat = 0; repeat < 3; ++repeat) originals.push(await probeNativePath({ cases }));
  for (const original of originals.slice(1)) assert.deepEqual(original.observations, originals[0].observations);
  const comparisons = [];
  for (const candidate of candidates) {
    for (const flattened of [false, true]) {
      comparisons.push(await compareNativePath(candidate, originals[0], { flattened }));
    }
  }
  const files = [];
  const save = async (name, value) => {
    const bytes = Buffer.from(`${JSON.stringify(value, null, 2)}\n`);
    await fs.writeFile(path.join(directory, name), bytes, { flag: 'wx' });
    files.push({ path: name, bytes: bytes.length, sha256: sha256(bytes) });
  };
  for (const [index, original] of originals.entries()) await save(`original-${index + 1}.json`, original);
  for (const [index, comparison] of comparisons.entries()) await save(`comparison-${index + 1}.json`, comparison);
  const sourcePaths = ['tools/client/recovery/native-path-probe.mjs',
    'tools/client/recovery/world-probe.mjs', 'tools/client/recovery/original-runner.mjs',
    'tools/client/recovery/candidate-runner.mjs', 'tools/client/recovery/fixture.mjs',
    'client/render/native_path.cpp', 'client/render/native_path.hpp', 'tests/client/native-path.test.mjs'];
  const sources = [];
  for (const source of sourcePaths) sources.push({ path: source,
    sha256: sha256(await fs.readFile(path.join(root, source))) });
  const report = { schema: 'client.native-path-report/1', build: BUILD, originalSha256: ORIGINAL_SHA,
    jsSha256: JS_SHA, sources, candidateDirectories: candidates.map(candidate => path.relative(root, path.resolve(candidate))),
    repeats: originals.length, paths: cases.length, originalStable: true,
    comparisonCount: comparisons.reduce((count, comparison) => count + comparison.compared, 0),
    mismatches: comparisons.reduce((count, comparison) => count + comparison.mismatches.length, 0),
    configurations: [...new Set(comparisons.map(comparison => comparison.configuration))],
    semanticAcceptance: false, scope: originals[0].boundaries, files };
  await save('summary.json', report);
  assert.equal(report.mismatches, 0, 'Native path report contains candidate differences');
  return report;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  if (!args.length) console.log(JSON.stringify(await probeNativePath(), null, 2));
  else {
    assert.equal(args.length, 4, 'Usage: native-path-probe.mjs --out <new-directory> --candidates <comma-separated-directories>');
    assert.equal(args[0], '--out'); assert.equal(args[2], '--candidates');
    console.log(JSON.stringify(await recordNativePath({ out: args[1], candidates: args[3].split(',') }), null, 2));
  }
}
