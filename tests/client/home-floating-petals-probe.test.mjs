import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeHomeFloatingPetalsDifferential } from '../../tools/client/recovery/home-floating-petals-differential.mjs';

test('floating petals match original model and six recovered circle paths', async () => {
  const result = await probeHomeFloatingPetalsDifferential();
  assert.equal(result.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(result.transformation.originalBodyCount, 7572);
  assert.equal(result.observations.length, 352);
  assert.equal(result.thresholdObservations.length, 690);
  assert.equal(result.thresholdObservations.filter(item => !item.matches).length, 0);
  assert.equal(result.mismatches.length, 0, JSON.stringify(
    result.mismatches.slice(0, 1).map(item => ({
      name: item.name, input: item.input,
      modelMatches: item.modelMatches, drawingMatches: item.drawingMatches,
    }))));
  for (const type of [2, 7, 10, 12]) {
    for (let rarity = 0; rarity < 10; ++rarity) {
      const forced = result.observations.filter(item =>
        item.name.startsWith(`circle-${type}-${rarity}-`));
      assert.equal(forced.length, 4);
      for (const scenario of forced) {
        assert(scenario.frames.some(frame => frame.petals.some(petal =>
          petal.descriptor === (type | rarity << 8))));
      }
    }
  }
});
