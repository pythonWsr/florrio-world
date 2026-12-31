import assert from 'node:assert/strict';
import test from 'node:test';

import { probeSnapshotPlayback } from '../../tools/client/recovery/snapshot-playback-probe.mjs';

test('snapshot pacing matches the unchanged original scheduling prefix', async () => {
  const report = await probeSnapshotPlayback();
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.deepEqual(report.mismatches, []);
});
