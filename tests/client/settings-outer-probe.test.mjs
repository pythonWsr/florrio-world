import assert from 'node:assert/strict';
import test from 'node:test';

import { probeSettingsOuter } from '../../tools/client/recovery/settings-outer-probe.mjs';

test('Settings outer composition matches the real original content trees', async () => {
  const report = await probeSettingsOuter();
  assert.equal(report.observations.length, 288);
  assert.equal(report.result, 'local-differential-passed');
  assert.deepEqual(report.mismatches, []);
  for (const transformation of report.transformations) {
    assert.equal(transformation.originalBodyCount, 7572);
    assert.equal(transformation.originalFunctionBodiesUnchanged, true);
    assert.equal(transformation.constructor.regions.length, 4);
  }
});
