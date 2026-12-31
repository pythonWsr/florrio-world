import assert from 'node:assert/strict';
import test from 'node:test';

import { probeGameplayControls } from '../../tools/client/recovery/gameplay-controls-probe.mjs';

test('ordinary gameplay controls match unchanged original sampling slices', async () => {
  const report = await probeGameplayControls();
  assert(report.observations.length > 6000);
  assert.deepEqual(report.unexplainedMismatches, []);
  assert.equal(report.mismatches.length, report.hostLibcDifferences.length);
  assert.deepEqual(report.hostCalls, []);
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.transformation.slices.length, 7);
});
