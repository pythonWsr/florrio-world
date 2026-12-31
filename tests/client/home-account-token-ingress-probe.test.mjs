import assert from 'node:assert/strict';
import test from 'node:test';
import { probeHomeAccountTokenIngress } from '../../tools/client/recovery/home-account-token-ingress-probe.mjs';

test('account token ingress retains bounded strings before skip and storage effects', async () => {
  const report = await probeHomeAccountTokenIngress();
  assert.equal(report.cases, 54);
  assert.equal(report.dispatches, 76);
  assert.equal(report.mismatches.length, 0,
    JSON.stringify(report.mismatches.slice(0, 1)));
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  const truncated = report.observations.find(row =>
    row.scenario.name === 'unterminated-skip0-bit7').original;
  assert.equal(truncated.cached, Buffer.from('new-account').toString('hex'));
  assert.equal(truncated.dispatches[0].tail, '');
  const failed = report.observations.find(row =>
    row.scenario.name === 'failure2-skip0-prime1').original;
  assert.equal(failed.dispatches[0].failed, true);
  assert.deepEqual(failed.dispatches[1].events, []);
  assert.equal(failed.browser, Buffer.from('old-account').toString('hex'));
  assert.equal(failed.cached, Buffer.from('new-account').toString('hex'));
});
