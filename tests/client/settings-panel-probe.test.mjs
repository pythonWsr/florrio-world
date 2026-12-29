import assert from 'node:assert/strict';
import test from 'node:test';

import { probeSettingsPanel } from '../../tools/client/recovery/settings-panel-probe.mjs';

test('Settings panel expressions retain native animation, mode and measurement', async () => {
  const report = await probeSettingsPanel();
  assert.equal(report.result, 'local-differential-passed');
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.mismatches.length, 0,
    JSON.stringify(report.mismatches.slice(0, 4), null, 2));
  assert(report.observations.length > 500);
});
