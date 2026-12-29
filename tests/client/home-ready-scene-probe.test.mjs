import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeHomeReadyScene } from '../../tools/client/recovery/home-ready-scene-probe.mjs';

test('semantic Ready scene matches original text, shapes, styles and measurements', async () => {
  const result = await probeHomeReadyScene();
  assert.equal(result.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(result.observations.length, 12);
  assert.equal(result.mismatches.length, 0, JSON.stringify(
    result.mismatches.map(({ index, options, measurementMatches, drawingMatches }) =>
      ({ index, options, measurementMatches, drawingMatches }))));
});
