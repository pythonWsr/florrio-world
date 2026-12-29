import assert from 'node:assert/strict';
import test from 'node:test';

import { probeSettingsCredits } from '../../tools/client/recovery/settings-credits-probe.mjs';

test('Credits inner stack measurements match the original with explicit text dependencies', async () => {
  const report = await probeSettingsCredits();
  assert.equal(report.observations.length, 54);
  assert.equal(report.result, 'local-differential-passed');
  assert.deepEqual(report.mismatches, []);
  for (const transformation of report.transformations) {
    assert.equal(transformation.originalBodyCount, 7572);
    assert.equal(transformation.originalFunctionBodiesUnchanged, true);
    assert.equal(transformation.exports.observe_creditsContentMeasure, 2033);
  }
});
