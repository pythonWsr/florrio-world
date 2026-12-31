import assert from 'node:assert/strict';
import test from 'node:test';
import { probeAccountText } from '../../tools/client/recovery/account-text-probe.mjs';

test('Account text, profile gates, locale and cache invalidation match unchanged original providers', async () => {
  const report = await probeAccountText();
  assert.equal(report.observations.length, 3024);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert(report.transformation.preservedSections.every(row =>
    row.originalSha256 === row.patchedSha256));
});
