import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probePetalCardTitleState } from '../../tools/client/recovery/petal-card-title-state-probe.mjs';

test('original card title preparation, complete drawing and restoration agree together', async () => {
  const report = await probePetalCardTitleState({ draw: true });
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.transformation.slices.length, 1);
  assert.equal(report.transformation.excluded, 'none within the selected slice');
  assert(report.observations.length > 1000);
  assert.deepEqual(report.mismatches, []);
});
