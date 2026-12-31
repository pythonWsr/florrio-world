import assert from 'node:assert/strict';
import test from 'node:test';

import { probeSessionFrame } from '../../tools/client/recovery/session-frame-probe.mjs';

test('session transitions, root scene latches and camera projection match original', async () => {
  const report = await probeSessionFrame();
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.transformation.slices.length, 6);
  assert.deepEqual(report.hostCalls, []);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.observations.length, 4872);
});
