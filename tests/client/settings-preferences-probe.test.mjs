import assert from 'node:assert/strict';
import test from 'node:test';
import { probeSettingsPreferences } from '../../tools/client/recovery/settings-preferences-probe.mjs';

test('typed Settings preferences match bounded original reactions and failures', async () => {
  const report = await probeSettingsPreferences();
  assert.equal(report.result, 'bounded-exact', JSON.stringify(report.mismatches.slice(0, 2)));
  assert.equal(report.scenarios, 19);
  assert(report.observations.length > 50);
  assert.equal(report.mismatches.length, 0);
  const writeFailure = report.observations.find(item => item.scenario === 'realm-write-fault');
  assert.equal(writeFailure.candidate.after.realmPrevious, 1);
  assert.equal(writeFailure.candidate.after.realm, '');
  const saved = report.observations.find(item =>
    item.scenario === 'quality-coalescing' && item.action.kind === 'save');
  assert.equal(saved.candidate.after.qualityDirty, false);
  assert.equal(saved.candidate.after.storage.florrio_settings, 'AQAAgD8BAA==');
  const leadingNul = report.observations.find(item =>
    item.scenario === 'language-c-string-leading-nul');
  assert.deepEqual(leadingNul.candidate.events, [
    { operation: 'delete', key: 'florrio_lang' },
  ]);
});
