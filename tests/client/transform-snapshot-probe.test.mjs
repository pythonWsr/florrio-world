import assert from 'node:assert/strict';
import test from 'node:test';

import { probeTransformSnapshot } from '../../tools/client/recovery/transform-snapshot-probe.mjs';

test('typed transform snapshots match original detach rebasing and clock order', async () => {
  const report = await probeTransformSnapshot();
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert.equal(report.scenarios, 128);
  assert.equal(report.frames, 512);
  assert.equal(report.mismatches.length, 0,
    JSON.stringify(report.mismatches.slice(0, 1)));
});
