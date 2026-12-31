import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeInventoryContent } from '../../tools/client/recovery/inventory-content-probe.mjs';

test('whole original Inventory update preserves both stores and surviving scale state', async () => {
  const report = await probeInventoryContent();
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert.equal(report.observations.length, 78);
  assert.deepEqual(report.mismatches, []);
  for (const row of report.observations.filter(row => row.frame === 'empty-keeps-every-node'))
    assert.equal(row.expected.types.length, 4);
});
