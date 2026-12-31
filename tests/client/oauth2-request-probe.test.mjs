import assert from 'node:assert/strict';
import test from 'node:test';
import { probeOAuth2Request } from '../../tools/client/recovery/oauth2-request-probe.mjs';

test('OAuth login application bytes and one-shot initialization ordering match unchanged original', async () => {
  const report = await probeOAuth2Request();
  assert.equal(report.observations.length, 30);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert(report.transformation.preservedSections.every(row =>
    row.originalSha256 === row.patchedSha256));
  const withAdditional = report.observations.find(row =>
    row.input.values[3] === 'additional-fourth-owned-field');
  assert.equal(withAdditional.expected.commands[0], '1b');
  assert.deepEqual(
    Buffer.from(withAdditional.expected.commands[1], 'hex').subarray(1)
      .toString().split('\0'),
    ['provider', 'code', 'additional-fourth-owned-field', 'redirect', '']);
});
