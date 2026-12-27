import assert from 'node:assert/strict';
import { mkdtemp, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { test } from 'node:test';
import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { openCandidate } from '../../tools/client/recovery/candidate-runner.mjs';
import { probeWebArrival } from '../../tools/client/recovery/world-probe.mjs';

const nativeFrames = report => report.observations.map(scenario => ({
  ...scenario, frames: scenario.frames.map(({ geometry: ignored, ...frame }) => frame),
}));

test('path observer preserves every original Web frame and independent geometry matches both builds', async () => {
  const original = await probeWebArrival();
  const observed = await probeWebArrival({ captureGeometry: true });
  assert.deepEqual(nativeFrames(observed), nativeFrames(original));
  assert.equal(observed.instrumentation.function, 403);
  assert.equal(observed.instrumentation.originalInstructionsPreserved, true);
  assert.equal(observed.instrumentation.appendedGlobal, 1);
  const geometries = observed.observations.flatMap(scenario =>
    scenario.frames.map(frame => frame.geometry).filter(Boolean));
  assert.equal(geometries.length, 4320);
  const geometry = geometries[0];
  assert.equal(geometry.pointCount, 161);
  assert.equal(geometry.operationCount, 101);
  for (const value of geometries) {
    assert.equal(value.pointsHex, geometry.pointsHex);
    assert.equal(value.operationsHex, geometry.operationsHex);
    assert.equal(value.copies, 1);
  }
  const directory = await mkdtemp(path.join(tmpdir(), 'client-web-geometry-'));
  try {
    for (const config of ['diagnostic', 'release']) {
      const out = path.join(directory, config);
      await buildCandidate({ config, out });
      const { exports: candidate } = await openCandidate(out);
      const address = candidate.web_geometry_build();
      const view = new DataView(candidate.Nf.buffer);
      assert.equal(view.getUint32(address, true), geometry.pointCount);
      assert.equal(view.getUint32(address + 4, true), geometry.operationCount);
      const points = Buffer.from(candidate.Nf.buffer, address + 8, 161 * 8);
      const operations = Buffer.from(candidate.Nf.buffer, address + 1296, 101);
      assert.equal(points.toString('hex'), geometry.pointsHex, config);
      assert.equal(operations.toString('hex'), geometry.operationsHex, config);
      const moved = Buffer.from(points);
      moved[0] ^= 1;
      assert.notEqual(moved.toString('hex'), geometry.pointsHex);
      const missing = Buffer.from(operations);
      missing[1] = 1;
      assert.notEqual(missing.toString('hex'), geometry.operationsHex);
      assert.equal(candidate.web_geometry_build(), address, 'Immutable native geometry is reused');
    }
  } finally {
    await rm(directory, { recursive: true, force: true });
  }
});
