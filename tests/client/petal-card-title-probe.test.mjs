import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probePetalCardTitle } from '../../tools/client/recovery/petal-card-title-probe.mjs';

test('original card title fit preserves float quantization and measurement cache order', async () => {
  const report = await probePetalCardTitle();
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert(report.observations.length > 700);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.cases.filter(item => item.repeats > 1).length, 8);
});
