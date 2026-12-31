import assert from 'node:assert/strict';
import test from 'node:test';

import { probeCameraMapOwner } from '../../tools/client/recovery/camera-map-owner-probe.mjs';

test('map identity reset, local zoom and bounds match unchanged original slices', async () => {
  const report = await probeCameraMapOwner();
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.transformation.slices.length, 4);
  assert.equal(report.transformation.observers.length, 2);
  assert.deepEqual(report.hostCalls, []);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.observations.length, 4236);
  assert.equal(report.observations.filter(item => item.sequence !== undefined).length, 240);
});
