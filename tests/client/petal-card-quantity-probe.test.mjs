import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probePetalCardQuantity } from '../../tools/client/recovery/petal-card-quantity-probe.mjs';

test('original card quantity composition preserves C-string prefixes, cache gates and placement', async () => {
  const report = await probePetalCardQuantity();
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert(report.observations.length > 2000);
  assert.deepEqual(report.mismatches, []);
});
