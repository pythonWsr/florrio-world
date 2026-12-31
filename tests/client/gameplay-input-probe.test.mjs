import assert from 'node:assert/strict';
import test from 'node:test';

import { probeGameplayInput } from '../../tools/client/recovery/gameplay-input-probe.mjs';

test('gameplay command, rotation and publication policy match unchanged original slices', async () => {
  const report = await probeGameplayInput();
  assert(report.observations.length > 1500);
  assert.deepEqual(report.mismatches, []);
  assert.deepEqual(report.hostCalls, []);
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.transformation.slices.length, 3);
});
