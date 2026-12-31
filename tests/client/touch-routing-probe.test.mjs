import assert from 'node:assert/strict';
import test from 'node:test';
import { probeTouchRouting } from '../../tools/client/recovery/touch-routing-probe.mjs';

test('button, gesture, wheel and non-text focus match original instructions frame by frame', async () => {
  const report = await probeTouchRouting();
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.observations.length, 159);
  assert.deepEqual(report.mismatches, []);
  assert.deepEqual(report.excludedCases, []);
});
