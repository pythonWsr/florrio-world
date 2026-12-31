import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeInventoryTypeLayout } from '../../tools/client/recovery/inventory-type-layout-probe.mjs';

test('whole original Inventory type-grid measurement and backdrop gates agree', async () => {
  const report = await probeInventoryTypeLayout();
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.suites.length, 6);
  assert(report.observations.length > 2000);
  const reserved = report.observations.find(row =>
    row.suite === 1 && row.name === 'all-reserved-still-shows-backdrop');
  assert.deepEqual(reserved.expected.backdrops, [1]);
  assert.equal(reserved.expected.cells[0][4], 1116471296);
});
