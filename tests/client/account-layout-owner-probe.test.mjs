import assert from 'node:assert/strict';
import test from 'node:test';
import { probeAccountLayoutOwner } from '../../tools/client/recovery/account-layout-owner-probe.mjs';

test('Account update and both measurement lifetimes match unchanged original', async () => {
  const report = await probeAccountLayoutOwner();
  assert.equal(report.scenarioCount, 21);
  assert.equal(report.observations.length, 6075);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformation.codeAndDataUnchanged, true);
});
