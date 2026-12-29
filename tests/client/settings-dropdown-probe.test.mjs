import assert from 'node:assert/strict';
import test from 'node:test';

import { probeSettingsDropdown } from '../../tools/client/recovery/settings-dropdown-probe.mjs';

test('original Settings dropdown construction and contracts are observed', async () => {
  const report = await probeSettingsDropdown();
  assert.equal(report.schema, 'client.settings-dropdown-original/1');
  assert.equal(report.result, 'bounded-original-observed');
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.constructor.regions.length, 5);
  assert.equal(report.measurements.length, 108);
  assert.equal(report.focusReleases.length, 15);
  assert.equal(report.popupKeyboard.length, 18);
  assert.equal(report.popupEdges.length, 45);
  assert.equal(report.pointerSelection.length, 36);

  assert.deepEqual(report.constructed.realm.options.map(option => ({
    label: option.label, value: option.value,
  })), [
    { label: 'Automatic', value: '' },
    { label: 'Juliett (US)', value: 'vultr-miami' },
    { label: 'Romeo (EU)', value: 'vultr-frankfurt' },
    { label: 'Sierra (ASIA)', value: 'vultr-tokyo' },
  ]);
  assert.deepEqual(report.constructed.quality.options.map(option => ({
    label: option.label, value: option.value,
  })), [
    { label: 'Low', value: 0 },
    { label: 'Medium', value: 1 },
    { label: 'High', value: 2 },
  ]);
  assert.deepEqual(report.constructed.language.options.map(option => ({
    label: option.label, value: option.value,
  })), [
    { label: 'Automatic', value: '' },
    { label: 'English (US)', value: 'en_US' },
    { label: '中文（简体）', value: 'zh_CN' },
    { label: '中文 (繁體)', value: 'zh_TW' },
    { label: 'Tiếng Việt', value: 'vi_VN' },
    { label: 'Português (Brasil)', value: 'pt_BR' },
    { label: '日本語', value: 'ja_JP' },
    { label: 'Русский', value: 'ru_RU' },
  ]);
  assert.equal(report.constructed.realm.selected, 0);
  assert.equal(report.constructed.quality.selected, 2);
  assert.equal(report.constructed.language.selected, 0);
  for (const dropdown of Object.values(report.constructed)) {
    assert.equal(dropdown.height, 20);
    assert.equal(dropdown.fontSize, 16);
    assert.equal(dropdown.outlineRatio, Math.fround(0.12));
  }

  const fillMeasurement = report.measurements.find(item =>
    item.key === 'realm' && item.fillWidth && item.selected === 0 &&
    item.limits.join(',') === '0,0,400,600');
  assert.deepEqual(fillMeasurement.size, [51, 22.399999618530273, 51,
    22.399999618530273, 51, 22.399999618530273]);
  assert.deepEqual(fillMeasurement.remaining, [0, 0, 349, 600]);
  assert.equal(report.focusReleases.every(item => item.after === 0), true);

  const popup = (key, selected, action) => report.popupKeyboard.find(item =>
    item.key === key && item.selected === selected &&
    (action === 'up' ? item.up : action === 'down' ? item.down : !item.up && !item.down));
  assert.equal(popup('realm', 0, 'up').after.hover, 3);
  assert.equal(popup('realm', 3, 'down').after.hover, 0);
  assert.equal(popup('quality', 2, 'up').after.hover, 1);
  assert.equal(popup('language', 0, 'up').after.hover, 7);
  assert.equal(popup('language', 7, 'down').after.hover, 0);
  assert.equal(popup('realm', 0, 'down').after.selected, 0);

  for (const item of report.popupEdges) {
    const count = report.constructed[item.key].options.length;
    assert.equal(item.after.selected, item.selected);
    if (item.focus === 'none') {
      assert.equal(item.after.hoverInitialized, false);
      assert.equal(item.commands.length, 0);
    } else if (!item.up && !item.down && !item.hoverInitialized) {
      assert.equal(item.after.hover, count - 1);
      assert.equal(item.after.hoverInitialized, true);
      assert(item.commands.length > 0);
    } else {
      let hover = item.hoverInitialized ? item.hover : item.selected;
      if (item.up) hover = hover === 0 ? count - 1 : (hover - 1) >>> 0;
      if (item.down) hover = (hover + 1) >>> 0;
      if (hover >= count) hover = 0;
      assert.equal(item.after.hover, hover);
    }
  }

  for (const item of report.pointerSelection) {
    const count = report.constructed[item.key].options.length;
    const hit = item.pointer[1] >= 25
      ? Math.floor((item.pointer[1] - 25) / 20) : -1;
    const selected = item.activateMouse && hit >= 0 && hit < count;
    assert.equal(item.after.selected, selected ? hit : 0);
    assert.equal(item.after.focus === 0, selected);
    assert.equal(item.imports.some(call =>
      ['a.a', 'a.c'].includes(call.name) &&
      [4624894, 4624956, 4625006].includes(call.args[0])), false);
  }
});
