import assert from 'node:assert/strict';
import test from 'node:test';
import { probeAccountContentLayout } from '../../tools/client/recovery/account-content-layout-probe.mjs';

test('Account content root and fourteen cell measurements match unchanged original', async () => {
  const report = await probeAccountContentLayout();
  assert.equal(report.observations.length, 832);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformation.codeAndDataUnchanged, true);
});
