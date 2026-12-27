import assert from 'node:assert/strict';
import { mkdtemp, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { test } from 'node:test';
import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { openCandidate } from '../../tools/client/recovery/candidate-runner.mjs';
import { compareNativePath, nativePathCases, probeNativePath } from '../../tools/client/recovery/native-path-probe.mjs';
import { probeWebArrival } from '../../tools/client/recovery/world-probe.mjs';

test('native stroke observation changes exports only and is stable across three original runs', async () => {
  const reports = [];
  for (let repeat = 0; repeat < 3; ++repeat) reports.push(await probeNativePath());
  for (const report of reports) {
    assert.equal(report.observations.length, 31);
    assert.equal(report.transformation.codeAndDataUnchanged, true);
    assert.equal(report.transformation.kind, 'append-function-exports-only');
    assert(report.hostCalls.every(call => call.module === 'a' && call.name === 'Ka'));
    assert.equal(report.semanticAcceptance, false);
  }
  assert.deepEqual(reports[1].observations, reports[0].observations);
  assert.deepEqual(reports[2].observations, reports[0].observations);
});

test('independent round stroke and conic subdivision match original arrays in both builds', async () => {
  const world = await probeWebArrival({ captureGeometry: true });
  const geometry = world.observations[0].frames[0].geometry;
  const bytes = Buffer.from(geometry.pointsHex, 'hex');
  const web = { name: 'web', width: 3, cap: 1, join: 1, miterLimit: 1,
    points: Array.from({ length: geometry.pointCount }, (_, index) =>
      [bytes.readFloatLE(index * 8), bytes.readFloatLE(index * 8 + 4)]),
    verbs: [...Buffer.from(geometry.operationsHex, 'hex')] };
  const original = await probeNativePath({ cases: [...nativePathCases(), web] });
  const stroke = original.observations.at(-1);
  assert.deepEqual([stroke.pointCount, stroke.verbCount, stroke.conicCount], [855, 540, 156]);
  assert.deepEqual([stroke.flattened.pointCount, stroke.flattened.verbCount, stroke.flattened.conicCount],
    [1167, 696, 0]);
  const directory = await mkdtemp(path.join(tmpdir(), 'client-native-path-'));
  try {
    for (const config of ['diagnostic', 'release']) {
      const out = path.join(directory, config);
      await buildCandidate({ config, out });
      for (const flattened of [false, true]) {
        const comparison = await compareNativePath(out, original, { flattened });
        assert.equal(comparison.compared, 32);
        assert.deepEqual(comparison.mismatches, [], `${config}/${flattened}`);
      }
      const changed = structuredClone(original);
      changed.observations.at(-1).pointsHex = `00${stroke.pointsHex.slice(2)}`;
      const mismatch = await compareNativePath(out, changed);
      assert.deepEqual(mismatch.mismatches.map(({ name, field }) => ({ name, field })),
        [{ name: 'web', field: 'pointsHex' }]);
      const { exports: candidate } = await openCandidate(out);
      const points = candidate.Qf(8), verbs = candidate.Qf(2);
      new Uint8Array(candidate.Nf.buffer).set([0, 4], verbs);
      assert.throws(() => candidate.native_path_stroke_round(points, 1, verbs, 2, 3), WebAssembly.RuntimeError);
      candidate.Pf(points); candidate.Pf(verbs);
    }
  } finally {
    await rm(directory, { recursive: true, force: true });
  }
});

test('native round stroke preserves width guards and degenerate contours in both builds', async () => {
  const cases = [];
  const add = (name, points, verbs, width = 3) =>
    cases.push({ name, points, verbs, width, cap: 1, join: 1, miterLimit: 1 });
  for (const [name, width] of Object.entries({
    zero: 0, 'negative-zero': -0, negative: -3, 'rounded-zero': Number.MIN_VALUE,
    'negative-subnormal': -1.401298464324817e-45, 'negative-infinity': -Infinity, nan: NaN,
    'positive-infinity': Infinity, 'radius-underflow': 1.401298464324817e-45,
    'positive-subnormal': 2.802596928649634e-45,
  })) {
    add(`width/${name}`, [[0, 0], [10, 0]], [0, 1], width);
  }
  for (const [name, point] of [['nan', [NaN, 0]], ['infinity', [Infinity, 0]],
    ['negative-infinity', [-Infinity, 0]]]) {
    for (const width of [0, 3, NaN]) {
      add(`nonfinite/${name}/${width}`, [point, [10, 0]], [0, 1], width);
      add(`nonfinite-control/${name}/${width}`, [[0, 0], point, [10, 0]], [0, 2], width);
    }
  }
  for (const [name, points, verbs] of [
    ['move-close', [[3, 4]], [0, 5]],
    ['closed-zero-line', [[3, 4], [3, 4]], [0, 1, 5]],
    ['zero-quadratic', [[3, 4], [3, 4], [3, 4]], [0, 2]],
    ['closed-zero-quadratic', [[3, 4], [3, 4], [3, 4]], [0, 2, 5]],
    ['repeated-zero-line', [[3, 4], [3, 4], [3, 4]], [0, 1, 1]],
    ['leading-zero-line', [[0, 0], [0, 0], [10, 0]], [0, 1, 1]],
    ['trailing-zero-line', [[0, 0], [10, 0], [10, 0]], [0, 1, 1]],
    ['interior-zero-line', [[0, 0], [10, 0], [10, 0], [10, 10]], [0, 1, 1, 1]],
    ['closed-line', [[0, 0], [10, 0]], [0, 1, 5]],
    ['closed-vertical-line', [[0, 0], [0, 10]], [0, 1, 5]],
    ['closed-backtrack', [[0, 0], [10, 0], [0, 0]], [0, 1, 1, 5]],
    ['quadratic-backtrack', [[0, 0], [10, 0], [0, 0]], [0, 2]],
    ['quadratic-overshoot', [[0, 0], [15, 0], [10, 0]], [0, 2]],
    ['quadratic-reverse', [[0, 0], [-5, 0], [10, 0]], [0, 2]],
    ['quadratic-diagonal', [[0, 0], [15, 15], [10, 10]], [0, 2]],
  ]) add(name, points, verbs);
  const original = await probeNativePath({ cases });
  assert.deepEqual(original.observations.find(row => row.name === 'width/zero').verbs, [0, 1]);
  assert.equal(original.observations.find(row => row.name === 'move-close').conicCount, 4);
  assert.equal(original.observations.find(row => row.name === 'quadratic-backtrack').conicCount, 6);
  const directory = await mkdtemp(path.join(tmpdir(), 'client-native-path-boundary-'));
  try {
    for (const config of ['diagnostic', 'release']) {
      const out = path.join(directory, config);
      await buildCandidate({ config, out });
      for (const flattened of [false, true]) {
        const comparison = await compareNativePath(out, original, { flattened });
        assert.equal(comparison.compared, cases.length);
        assert.deepEqual(comparison.mismatches, [], `${config}/${flattened}`);
      }
    }
  } finally {
    await rm(directory, { recursive: true, force: true });
  }
});

test('native quadratic reduction preserves original farthest-pair threshold and extrema', async () => {
  const below = 0.022360676899552345;
  const threshold = 0.022360678762197495;
  const above = 0.022360680624842644;
  const cases = [
    ['near-collinear', [[0, 0], [5, 1e-10], [10, 0]], 10],
    ['near-collinear-negative', [[0, 0], [5, -1e-10], [10, 0]], 10],
    ['threshold-below', [[0, 0], [5, below], [10, 0]], 10],
    ['threshold', [[0, 0], [5, threshold], [10, 0]], 10],
    ['threshold-above', [[0, 0], [5, above], [10, 0]], 8],
    ['negative-threshold-below', [[0, 0], [5, -below], [10, 0]], 10],
    ['negative-threshold-above', [[0, 0], [5, -above], [10, 0]], 8],
    ['vertical-near', [[0, 0], [1e-10, 5], [0, 10]], 10],
    ['vertical-threshold-below', [[0, 0], [below, 5], [0, 10]], 10],
    ['vertical-threshold-above', [[0, 0], [above, 5], [0, 10]], 8],
    ['diagonal-near', [[0, 0], [5, 5.00001], [10, 10]], 8],
    ['diagonal-outside', [[0, 0], [5, 5.1], [10, 10]], 8],
    ['translated-near', [[100, -50], [105, -49.99999], [110, -50]], 10],
    ['scaled-near', [[0, 0], [500, 0.001], [1000, 0]], 10],
    ['collinear', [[0, 0], [5, 0], [10, 0]], 8],
    ['uneven-collinear', [[0, 0], [2, 0], [10, 0]], 8],
    ['overshoot-near', [[0, 0], [15, 1e-5], [10, 0]], 14],
    ['overshoot-inside', [[0, 0], [15, 0.01], [10, 0]], 14],
    ['overshoot-outside', [[0, 0], [15, 0.1], [10, 0]], 18],
    ['reverse-near', [[0, 0], [-5, 1e-5], [10, 0]], 14],
    ['reverse-outside', [[0, 0], [-5, 0.1], [10, 0]], 19],
    ['coincident-ends', [[0, 0], [10, 1e-5], [0, 0]], 14],
    ['first-control-degenerate', [[0, 0], [0, 0], [10, 0]], 8],
    ['last-control-degenerate', [[0, 0], [10, 0], [10, 0]], 8],
    ['ordinary-quadratic', [[0, 0], [5, 1], [10, 0]], 8],
  ].map(([name, points, expectedVerbs]) => ({
    name, points, verbs: [0, 2], width: 3, cap: 1, join: 1, miterLimit: 1, expectedVerbs,
  }));
  const original = await probeNativePath({ cases });
  for (const row of original.observations) assert.equal(row.verbCount, row.input.expectedVerbs, row.name);
  const thresholdRows = original.observations.slice(3, 5);
  assert.equal(thresholdRows[0].verbs.includes(2), false);
  assert.equal(thresholdRows[1].verbs.includes(2), true);
  const directory = await mkdtemp(path.join(tmpdir(), 'client-native-path-reduction-'));
  try {
    for (const config of ['diagnostic', 'release']) {
      const out = path.join(directory, config);
      await buildCandidate({ config, out });
      for (const flattened of [false, true]) {
        const comparison = await compareNativePath(out, original, { flattened });
        assert.equal(comparison.compared, cases.length);
        assert.deepEqual(comparison.mismatches, [], `${config}/${flattened}`);
      }
    }
  } finally {
    await rm(directory, { recursive: true, force: true });
  }
});
