import assert from 'node:assert/strict';
import test from 'node:test';

import { probeSettingsContentStack } from '../../tools/client/recovery/settings-content-stack-probe.mjs';

test('Settings plain rows and real content stack measurements match the original', async () => {
  const report = await probeSettingsContentStack();
  assert.equal(report.observations.length, 2052);
  assert.equal(report.result, 'local-differential-passed');
  assert.deepEqual(report.mismatches, []);
  for (const transformation of report.transformations) {
    assert.equal(transformation.originalBodyCount, 7572);
    assert.equal(transformation.originalFunctionBodiesUnchanged, true);
    assert.equal(transformation.constructor.regions.length, 4);
  }
});
