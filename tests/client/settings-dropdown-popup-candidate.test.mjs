import assert from 'node:assert/strict';
import test from 'node:test';

import { probeSettingsDropdownPopupCandidate } from '../../tools/client/recovery/settings-dropdown-popup-candidate-probe.mjs';

test('Settings dropdown popup bytes, selection and scroll state match the original', async () => {
  const report = await probeSettingsDropdownPopupCandidate();
  assert.equal(report.result, 'local-differential-passed');
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.observations.length, 6372);
  assert.equal(report.caseCounts['touch-hit-boundaries'], 495);
  assert.equal(report.caseCounts['carried-clip'], 252);
  assert.equal(report.caseCounts['scrollbar-density'], 432);
  assert(report.transformations.every(item =>
    item.originalFunctionBodiesUnchanged && item.originalBodyCount === 7572));
});
