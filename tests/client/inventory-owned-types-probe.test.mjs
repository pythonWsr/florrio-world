import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeInventoryOwnedTypes } from '../../tools/client/recovery/inventory-owned-types-probe.mjs';

test('typed owned-type cursor matches original f833 semantics', async () => {
  const result = await probeInventoryOwnedTypes();
  assert.equal(result.transformation.codeAndDataUnchanged, true);
  assert.equal(result.orders.length, 3);
  assert.equal(result.observations.length, 435);
  assert.equal(result.comparison.endSentinel, 118);
  assert.deepEqual(result.mismatches, []);
});
