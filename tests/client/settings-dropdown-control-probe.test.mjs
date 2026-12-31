import assert from 'node:assert/strict';
import test from 'node:test';
import { probeSettingsDropdownControl } from '../../tools/client/recovery/settings-dropdown-control-probe.mjs';

test('dropdown control focus, activation and collapse match the original renderer', async () => {
  const report = await probeSettingsDropdownControl();
  assert.equal(report.observations.length, 2880);
  assert.deepEqual(report.mismatches, []);
});
