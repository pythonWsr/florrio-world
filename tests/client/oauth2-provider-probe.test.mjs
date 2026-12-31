import assert from 'node:assert/strict';
import test from 'node:test';
import { probeOAuth2Provider } from '../../tools/client/recovery/oauth2-provider-probe.mjs';

test('OAuth provider data, selected redirect, encoding order and Apple form-post match original', async () => {
  const report = await probeOAuth2Provider();
  assert.equal(report.observations.length, 28);
  assert.equal(report.dataMatches, true);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert(report.transformation.preservedSections.every(row =>
    row.originalSha256 === row.patchedSha256));
});
