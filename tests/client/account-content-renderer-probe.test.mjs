import assert from 'node:assert/strict';
import test from 'node:test';
import { probeAccountContentRenderer } from '../../tools/client/recovery/account-content-renderer-probe.mjs';

test('Account complete content drawing and registration order match unchanged original', async () => {
  const report = await probeAccountContentRenderer();
  assert.equal(report.observations.length, 358);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert.equal(report.observations[0].candidate.imageDraws.length, 1);
  assert(report.observations.some(row =>
    row.input.name === 'pin-visibility-and-release' &&
    row.input.clip[0] === 10000 && row.candidate.imageDraws.length === 0));
  const sequence = report.observations.filter(row => row.input.name.startsWith('pin-sequence-'));
  assert.deepEqual(sequence.map(row => row.candidate.revealedAfter),
    [false, true, true, true, true, false, false]);
  const pin = sequence[0].input.pin;
  assert.deepEqual(sequence.map(row =>
    row.candidate.drawCommands.some(command => command.text?.includes(pin))),
  [false, false, true, false, true, false, false]);
});
