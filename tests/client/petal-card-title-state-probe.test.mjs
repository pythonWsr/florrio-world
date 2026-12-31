import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probePetalCardTitleState } from '../../tools/client/recovery/petal-card-title-state-probe.mjs';

test('original title gates, full petal translation, independent caches and affine placement agree', async () => {
  const report = await probePetalCardTitleState();
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.transformation.slices.length, 2);
  assert(report.observations.length > 1000);
  assert.deepEqual(report.mismatches, []);
  assert(report.cases.some(item => item.frames.length > 1));
  assert(report.cases.some(item => item.frames.some(frame => frame.template === '')));
});
