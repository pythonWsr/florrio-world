import assert from 'node:assert/strict';
import test from 'node:test';
import { probeLocalStorage } from '../../tools/client/recovery/local-storage-probe.mjs';

test('shared native storage preserves original cache, effects and failure ordering', async () => {
  const report = await probeLocalStorage();
  assert.equal(report.scenarios, 36);
  assert(report.operations > 1200);
  assert.equal(report.mismatches.length, 0,
    JSON.stringify(report.mismatches.slice(0, 1)));
  assert.equal(report.result, 'local-differential-passed');
  const fault = report.observations.find(row =>
    row.name === 'availability-failure-keeps-prior-write');
  assert.equal(fault.expected[1].failed, true);
  assert.equal(fault.expected[2].value, Buffer.from('value').toString('hex'));
  assert.deepEqual(fault.expected[2].events, []);
});
