import test from 'node:test';
import assert from 'node:assert/strict';
import { probeSettingsDropdownPaintCandidate } from '../../tools/client/recovery/settings-dropdown-paint-candidate-probe.mjs';

test('typed dropdown row and closed paint match the complete original Canvas stream', async () => {
  const report = await probeSettingsDropdownPaintCandidate();
  assert.deepEqual(report.counts, { closed: 6750, row: 8748 });
  assert.equal(report.mismatches.length, 0,
    JSON.stringify(report.mismatches.slice(0, 2), null, 2));
});
