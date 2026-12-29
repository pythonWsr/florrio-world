import assert from 'node:assert/strict';
import test from 'node:test';
import { probeSettingsTranslationCredits } from '../../tools/client/recovery/settings-translation-credits-probe.mjs';

test('Credits translator builder matches the original supported text grammar', async () => {
  const report = await probeSettingsTranslationCredits();
  assert.equal(report.observations.length, 1570);
  assert.equal(report.mismatches.length, 0, JSON.stringify(report.mismatches.slice(0, 2)));
  assert.equal(report.result, 'local-differential-passed');
});
