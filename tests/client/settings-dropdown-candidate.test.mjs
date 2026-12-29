import assert from 'node:assert/strict';
import test from 'node:test';

import { probeSettingsDropdownCandidate } from '../../tools/client/recovery/settings-dropdown-candidate-probe.mjs';

test('typed Settings dropdown construction, sizes, hover and focus match original', async () => {
  const report = await probeSettingsDropdownCandidate();
  assert.equal(report.schema, 'client.settings-dropdown-candidate-differential/1');
  assert.equal(report.result, 'local-differential-passed');
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformations.every(item =>
    item.originalFunctionBodiesUnchanged && item.originalBodyCount === 7572), true);
  assert.equal(report.counts.construction, 9);
  assert.equal(report.counts.measure, 7560);
  assert.equal(report.counts['focus-release'], 45);
  assert.equal(report.counts.keyboard, 5760);
});
