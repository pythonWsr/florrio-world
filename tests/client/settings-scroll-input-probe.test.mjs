import assert from 'node:assert/strict';
import test from 'node:test';

import { probeSettingsScrollInput } from '../../tools/client/recovery/settings-scroll-input-probe.mjs';

test('Settings single-pointer capture and absolute content frame match the original', async () => {
  const report = await probeSettingsScrollInput();
  assert.equal(report.result, 'local-differential-passed');
  assert.equal(report.observations.length, 563);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformations.capture.originalBodyCount, 7572);
  assert.equal(report.transformations.geometry.originalBodyCount, 7572);
});
