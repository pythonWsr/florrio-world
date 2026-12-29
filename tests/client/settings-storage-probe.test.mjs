import assert from 'node:assert/strict';
import test from 'node:test';

import { probeSettingsStorage } from '../../tools/client/recovery/settings-storage-probe.mjs';

test('original Settings startup, persistence and reaction order are observed', async () => {
  const report = await probeSettingsStorage();
  assert.equal(report.schema, 'client.settings-storage-original/1');
  assert.equal(report.result, 'bounded-original-observed');
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.reactions.length, 3);
  assert.equal(report.startup.length, 5);
  assert.equal(report.startup.every(item => item.error === null), true);
  assert.deepEqual(report.startup.map(item => item.after.selected), [
    { realm: 0, quality: 2, language: 0 },
    { realm: 1, quality: 0, language: 2 },
    { realm: 2, quality: 1, language: 6 },
    { realm: 0, quality: 158, language: 0 },
    { realm: 0, quality: 2, language: 0 },
  ]);
  assert.deepEqual(report.startup.map(item => item.after.language),
    ['en_US', 'zh_CN', 'ja_JP', 'en_US', 'en_US']);
  assert.equal(report.startup[3].after.qualityScale, -1.9181981486278615e+26);
  assert.equal(report.startup[3].events.filter(item => item.operation === 'diagnostic')
    .map(item => item.text).join(''), 'Language unknown not found\n');
  assert.deepEqual(report.startup[0].events.slice(0, 4), [
    { operation: 'availability', unavailable: false },
    { operation: 'get', key: 'florrio_settings', value: null },
    { operation: 'get', key: 'florrio_lang', value: null },
    { operation: 'get', key: 'florrio_realm', value: null },
  ]);

  const [miami, unchanged, tokyo, automatic] = report.realmChanges;
  assert.deepEqual(miami.events, [
    { operation: 'set', key: 'florrio_realm', value: 'vultr-miami' },
  ]);
  assert.equal(miami.after.realmPrevious, 1);
  assert.equal(miami.after.realm, 'vultr-miami');
  assert.equal(miami.after.connection.realm, 'vultr-miami');
  assert.equal(miami.after.discoveryRequested, true);
  assert.equal(miami.after.realmNonempty, true);
  assert.deepEqual(unchanged.events, []);
  assert.equal(tokyo.after.connection.realm, 'vultr-tokyo');
  assert.deepEqual(automatic.events, [
    { operation: 'set', key: 'florrio_realm', value: '' },
  ]);
  assert.equal(automatic.after.realmNonempty, false);
  assert.equal(automatic.after.connection.realm, '');
  assert.equal(report.matchingRealmChange.after.realmOverride, 'forced-server');
  assert.equal(report.matchingRealmChange.after.discoveryRequested, false);
  assert.equal(report.clearingOverrideChange.after.realmOverride, '');
  assert.equal(report.clearingOverrideChange.after.discoveryRequested, true);

  assert.deepEqual(report.qualityChanges.map(item => item.events), [
    [], [{ operation: 'schedule', id: 0, delay: 0 }], [],
  ]);
  assert.deepEqual(report.qualityChanges.map(item => item.after.localQuality), [2, 0, 1]);
  assert.deepEqual(report.qualityChanges.map(item => item.after.qualityDirty), [false, true, true]);
  assert.deepEqual(report.qualitySaved.events, [
    { operation: 'set', key: 'florrio_settings', value: 'AQAAgD8BAA==' },
  ]);
  assert.equal(report.qualitySaved.after.qualityDirty, false);
  assert.deepEqual(report.qualityAfterSave.events, [{ operation: 'schedule', id: 1, delay: 0 }]);
  assert.deepEqual(report.qualitySavedAgain.events, [
    { operation: 'set', key: 'florrio_settings', value: 'AgAAgD8BAA==' },
  ]);
  assert.equal(report.qualityReload.error, null);
  assert.equal(report.qualityReload.after.localQuality, 2);
  assert.equal(report.qualityReload.after.qualityScale, 1);

  assert.deepEqual(report.languageChanges.map(item => item.events), [
    [{ operation: 'get', key: 'florrio_lang', value: null },
      { operation: 'set', key: 'florrio_lang', value: 'en_US' }],
    [],
    [{ operation: 'set', key: 'florrio_lang', value: 'zh_CN' }],
    [{ operation: 'delete', key: 'florrio_lang' }],
    [{ operation: 'get', key: 'florrio_lang', value: null }],
  ]);
  assert.equal(report.languageChanges.every(item => item.after.language === 'en_US'), true);
  assert.equal(report.unavailableChanges.every(item =>
    item.events.every(event => !['get', 'set', 'delete'].includes(event.operation))), true);
  assert.equal(report.unavailableChanges.at(-1).after.qualityDirty, false);

  const realmFault = report.faults.find(item => item.key === 'realm');
  assert.equal(realmFault.changed.error.message, 'Declared storage fault: set florrio_realm');
  assert.equal(realmFault.changed.after.realmPrevious, 1);
  assert.equal(realmFault.changed.after.realm, '');
  assert.equal(realmFault.changed.after.discoveryRequested, false);
  const qualityFault = report.faults.find(item => item.key === 'quality');
  assert.equal(qualityFault.changed.error, null);
  assert.equal(qualityFault.saved.error.message, 'Declared storage fault: set florrio_settings');
  assert.equal(qualityFault.saved.after.qualityDirty, false);
  const deleteFault = report.faults.find(item => item.key === 'language-delete');
  assert.equal(deleteFault.changed.error.message, 'Declared storage fault: delete florrio_lang');
  assert.equal(deleteFault.changed.after.storage.florrio_lang, 'zh_CN');
  for (const fault of report.startupFaults)
    assert.equal(fault.error.message, `Declared storage fault: get ${fault.key}`);
});
