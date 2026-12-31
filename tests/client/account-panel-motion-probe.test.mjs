import assert from 'node:assert/strict';
import test from 'node:test';
import { probeAccountPanelMotion } from '../../tools/client/recovery/account-panel-motion-probe.mjs';

test('Account root motion, gates and placement match original instruction slices', async () => {
  const report = await probeAccountPanelMotion();
  assert.equal(report.observations.length, 1688);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
});
