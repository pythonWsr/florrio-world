import assert from 'node:assert/strict';
import test from 'node:test';

import { probeSettingsScrollLayout } from '../../tools/client/recovery/settings-scroll-layout-probe.mjs';

test('Settings retained-style scroll envelopes and cold content constraints match the original', async () => {
  const report = await probeSettingsScrollLayout();
  assert.equal(report.result, 'local-differential-passed');
  assert.equal(report.observations.length, 1584);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformation.originalBodyCount, 7572);
});
