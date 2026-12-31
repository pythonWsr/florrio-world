import assert from 'node:assert/strict';
import test from 'node:test';
import { probeAccountPanel } from '../../tools/client/recovery/account-panel-probe.mjs';

test('Account header and desktop/touch wrapper measurements match unchanged original', async () => {
  const report = await probeAccountPanel();
  assert.equal(report.observations.length, 6336);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformation.codeAndDataUnchanged, true);
});
