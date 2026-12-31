import assert from 'node:assert/strict';
import test from 'node:test';

import { probeCameraAnimation } from '../../tools/client/recovery/camera-animation-probe.mjs';

test('view wire animations and camera follow match unchanged original paths', async () => {
  const report = await probeCameraAnimation();
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.transformation.slices.length, 4);
  assert.deepEqual(report.mismatches, []);
});
