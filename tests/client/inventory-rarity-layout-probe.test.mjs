import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeInventoryRarityLayout } from '../../tools/client/recovery/inventory-rarity-layout-probe.mjs';

test('whole original Inventory rarity headers, grid and vertical store agree', async () => {
  const report = await probeInventoryRarityLayout();
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.suites.length, 5);
  assert(report.observations.length > 2000);
  const header = report.observations.find(row =>
    row.suite === '8-10' && row.name === 'header-with-no-member-cell');
  assert.equal(header.expected.headers[0], 1);
  assert.equal(header.expected.groups[0].grid[5], 0);
});
