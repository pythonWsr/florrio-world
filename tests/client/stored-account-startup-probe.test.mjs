import assert from 'node:assert/strict';
import test from 'node:test';
import { probeStoredAccountStartup } from '../../tools/client/recovery/stored-account-startup-probe.mjs';

test('stored startup reuses original decoder and preserves absent-load retries', async () => {
  const report = await probeStoredAccountStartup();
  assert.equal(report.cases, 341);
  assert.equal(report.decoderCases, 333);
  assert.equal(report.absentStartupCases, 8);
  assert.equal(report.mismatches.length, 0,
    JSON.stringify(report.mismatches.slice(0, 1)));
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  const retry = report.observations.find(row =>
    row.input.available && row.input.failure === 'read');
  assert.equal(retry.expected.attempts[0].initialized, 0);
  assert.equal(retry.expected.attempts[1].initialized, 1);
  assert.deepEqual(retry.expected.attempts[2].events, []);
});
