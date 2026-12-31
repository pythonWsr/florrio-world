import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeInventorySearch } from '../../tools/client/recovery/inventory-search-probe.mjs';

test('whole original Inventory search matches every descriptor in all seven locales', async () => {
  const result = await probeInventorySearch();
  assert.equal(result.transformation.codeAndDataUnchanged, true);
  assert.equal(result.descriptorCount, 1190);
  assert.equal(result.observations.length, 7);
  assert(result.caseCount > 500000);
  assert.equal(result.mismatchCount, 0);
  assert.deepEqual(result.mismatches, []);
});
