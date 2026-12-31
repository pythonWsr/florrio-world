import assert from 'node:assert/strict';
import test from 'node:test';
import { probeHomeDiscoveryTerminal } from '../../tools/client/recovery/home-discovery-terminal-probe.mjs';

test('discovery terminal selection and close removal match unchanged original functions', async () => {
  const report = await probeHomeDiscoveryTerminal();
  assert.equal(report.scenarios, 39);
  assert.equal(report.mismatches.length, 0);
  assert.equal(report.orderingMismatches.length, 15,
    'std::sort is an explicitly rejected library experiment, not accepted client behavior');
  const winner = report.observations.find(row =>
    row.scenario.mode === 'win' && row.scenario.count === 3 && row.scenario.winner === 2);
  assert.deepEqual(winner.original.events, [
    ['complete', 'r2'], ['close', 2], ['close', 1], ['close', 0],
  ]);
  const close = report.observations.find(row =>
    row.scenario.mode === 'close' && row.scenario.count === 3 &&
    row.scenario.order[0] === 2);
  assert.deepEqual(close.original.events, [
    ['close', 2], ['close', 1], ['close', 0], ['complete', null],
  ]);
  assert.deepEqual(close.original.states, [
    { complete: false, live: [0, 1] },
    { complete: false, live: [0] },
    { complete: true, live: [] },
  ]);
});
