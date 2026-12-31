import assert from 'node:assert/strict';
import test from 'node:test';
import { probeAccountControls } from '../../tools/client/recovery/account-controls-probe.mjs';

test('Account provider predicates and PIN reveal match original instruction slices', async () => {
  const report = await probeAccountControls();
  assert.equal(report.observations.length, 5320);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.slices.length, 4);
});
