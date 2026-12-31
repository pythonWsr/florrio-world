import assert from 'node:assert/strict';
import test from 'node:test';
import { probeAccountHeader } from '../../tools/client/recovery/account-header-probe.mjs';

test('Account header drawing, feedback, releases and cache match unchanged original', async () => {
  const report = await probeAccountHeader();
  assert.equal(report.observations.length, 708);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformation.kind, 'append-function-exports-only');
});
