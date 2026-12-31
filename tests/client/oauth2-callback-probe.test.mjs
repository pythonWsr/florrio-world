import assert from 'node:assert/strict';
import test from 'node:test';
import { probeOAuth2Callback } from '../../tools/client/recovery/oauth2-callback-probe.mjs';

test('typed OAuth callback cache preserves original optional values and host ordering', async () => {
  const report = await probeOAuth2Callback();
  assert.equal(report.observations.length, 106);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert(report.transformation.preservedSections.every(row =>
    row.originalSha256 === row.patchedSha256));
  const acceptedEmpty = report.observations.find(row =>
    row.input.stored === 'fixture-state' && row.input.state === 'fixture-state' &&
    row.input.code === '' && row.input.contains);
  assert.equal(acceptedEmpty.expected.first, '');
  assert.equal(acceptedEmpty.expected.second, '');
  assert.equal(report.observations.filter(row =>
    row.input.alternateCallback && row.expected.calls.includes('callback-query'))
    .length, 6);
});
