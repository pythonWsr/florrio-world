import assert from 'node:assert/strict';
import test from 'node:test';
import { probeHomeDiscovery } from '../../tools/client/recovery/home-discovery-probe.mjs';

test('native discovery echoes and counters match unchanged original functions', async () => {
  const report = await probeHomeDiscovery();
  assert.equal(report.scenarios, 315);
  assert.equal(report.sortObservations.length, 12);
  assert.equal(report.mismatches.length, 0,
    JSON.stringify(report.mismatches.slice(0, 1)));
  assert.equal(report.result, 'local-differential-passed');
  const suffix = report.observations.find(row =>
    row.input.previous === 8 && row.input.payload.length === 4 &&
    row.input.readyState === 1 && !row.input.throws);
  assert.equal(suffix.expected.received, 9);
  assert.deepEqual(suffix.expected.events, [
    ['attempt', '00'], ['send', '00'], ['result', '1'],
    ['attempt', '00010203'], ['send', '00010203'], ['result', '1'],
  ]);
});
