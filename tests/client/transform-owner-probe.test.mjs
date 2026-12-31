import assert from 'node:assert/strict';
import test from 'node:test';

import { probeTransformOwner } from '../../tools/client/recovery/transform-owner-probe.mjs';

test('typed transform owner matches unchanged original composition and frame cache', async () => {
  const report = await probeTransformOwner();
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert.equal(report.scenarios, 192);
  assert.equal(report.observations.length, 576);
  assert.deepEqual(report.mismatches, []);
});
