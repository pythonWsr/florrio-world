import assert from 'node:assert/strict';
import test from 'node:test';
import { probeStoredAccountIngress } from '../../tools/client/recovery/stored-account-ingress-probe.mjs';

test('typed account ingress preserves original passkey, skip and failure ordering', async () => {
  const report = await probeStoredAccountIngress();
  assert.equal(report.cases, 22);
  assert.equal(report.mismatches.length, 0,
    JSON.stringify(report.mismatches.slice(0, 1)));
  assert.equal(report.result, 'local-differential-passed');
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  const failure = report.observations.find(row => row.input.fail);
  assert.equal(failure.expected.after.present, 1);
  assert.equal(failure.expected.after.pending, 1);
  assert.equal(failure.expected.after.mode, 1);
  const skipped = report.observations.find(row =>
    row.input.skip && !row.input.initialized);
  assert.equal(skipped.expected.after.initialized, 0);
  assert.deepEqual(skipped.expected.events, []);
});
