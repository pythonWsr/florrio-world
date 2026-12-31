import assert from 'node:assert/strict';
import test from 'node:test';
import { probeOAuth2Host } from '../../tools/client/recovery/oauth2-host-probe.mjs';

test('typed OAuth host matches original native URI bridge and real JS string helpers', async () => {
  const report = await probeOAuth2Host();
  assert(report.observations.length >= 50);
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert.deepEqual(report.mismatches, []);
  assert.equal(Object.keys(report.originalHelperSources).length, 6);
  assert(report.observations.some(row => row.expected.error?.name === 'URIError'));
  assert(report.observations.some(row =>
    row.input.operation === 'state' && row.expected.result?.length === 0));
});
