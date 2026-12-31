import assert from 'node:assert/strict';
import test from 'node:test';
import { probeAccountPanelLayout } from '../../tools/client/recovery/account-panel-layout-probe.mjs';

test('Account first header capture and independent wrapper cache lifetimes match original', async () => {
  const report = await probeAccountPanelLayout();
  assert.equal(report.scenarioCount, 12);
  assert.equal(report.observations.length, 4344);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
});
