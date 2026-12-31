import assert from 'node:assert/strict';
import test from 'node:test';

import { probeInventoryPage } from '../../tools/client/recovery/inventory-page-probe.mjs';

test('Inventory page owner keeps semantic state and explicit card boundary', async () => {
  const report = await probeInventoryPage();
  assert.equal(report.schema, 'client.inventory-page-owner/1');
  assert.equal(report.frozenOuterOwner, 'f_rve/3969');
  assert.equal(report.result.rendered, true);
  assert.equal(report.result.supported, true);
  assert.equal(report.result.visibleCells, 2);
  assert.equal(report.result.drawCalls, 2);
  assert.equal(report.result.typeGroups, 2);
});
