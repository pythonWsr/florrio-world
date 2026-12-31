import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeInventoryUsedQuantities } from '../../tools/client/recovery/inventory-used-quantities-probe.mjs';

test('typed Inventory usage and raw-predecessor resolution match whole original functions', async () => {
  const result = await probeInventoryUsedQuantities();
  assert.equal(result.transformation.codeAndDataUnchanged, true);
  assert.deepEqual(result.comparison.wholeFunctions, [581, 1080]);
  assert(result.observations.length > 5000);
  assert.equal(result.metadata.sha256,
    'a717c83321e55662dde8eefa5cc65d0130de532c058571975d83643e82b9ca62');
  assert.deepEqual(result.mismatches, []);
  assert.deepEqual(result.fatalBoundary.original.abortCalls, [['a', 'b']]);
  assert.equal(result.fatalBoundary.original.wasmUnreachable, true);
  assert.equal(result.fatalBoundary.candidate.noResult, true);
  assert(result.fatalBoundary.candidate.signal ||
    result.fatalBoundary.candidate.status !== 0);
});
