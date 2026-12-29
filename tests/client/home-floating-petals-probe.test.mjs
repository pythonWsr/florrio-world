import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeHomeFloatingPetalsDifferential } from '../../tools/client/recovery/home-floating-petals-differential.mjs';

test('floating petals match original model and recovered Basic/Rose drawing', async () => {
  const result = await probeHomeFloatingPetalsDifferential();
  assert.equal(result.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(result.transformation.originalBodyCount, 7572);
  assert.equal(result.observations.length, 156);
  assert.equal(result.thresholdObservations.length, 690);
  assert.equal(result.thresholdObservations.filter(item => !item.matches).length, 0);
  assert.equal(result.mismatches.length, 0, JSON.stringify(
    result.mismatches.slice(0, 1).map(item => ({
      name: item.name, input: item.input,
      modelMatches: item.modelMatches, drawingMatches: item.drawingMatches,
    }))));
});
