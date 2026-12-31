import assert from 'node:assert/strict';
import test from 'node:test';

import { probePetalCardBackground } from '../../tools/client/recovery/petal-card-background-probe.mjs';

test('PetalCard frame, background shapes and category cache match original Wasm', async () => {
  const report = await probePetalCardBackground();
  assert.equal(report.result, 'local-differential-passed');
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.cases.length, 351);
  assert.equal(report.observations.length, 577);
});
