import assert from 'node:assert/strict';
import test from 'node:test';

import { probeSettingsScroll } from '../../tools/client/recovery/settings-scroll-probe.mjs';

test('Settings width-fit scroll motion matches the original', async () => {
  const report = await probeSettingsScroll();
  assert.equal(report.result, 'local-differential-passed');
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.observations.length, 1692);
});
