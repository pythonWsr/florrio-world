import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probePetalCardMotion } from '../../tools/client/recovery/petal-card-motion-probe.mjs';

test('original shared card animation slices preserve float state and signed quantity gates', async () => {
  const report = await probePetalCardMotion();
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.transformation.slices.length, 3);
  assert.equal(report.observations.length, 1299);
  assert.deepEqual(report.mismatches, []);
  const sequence = report.observations.filter(row => row.name.startsWith('sequence-'));
  assert.equal(sequence.length, 360);
  assert.deepEqual(sequence[99].expected, sequence[119].expected);
});
