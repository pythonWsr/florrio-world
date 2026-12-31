import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeOAuth2AccountRequest } from '../../tools/client/recovery/oauth2-account-request-probe.mjs';

test('stored account command92 precedes pending command24 and preserves raw scalar bits', async () => {
  const report = await probeOAuth2AccountRequest();
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert.equal(report.observations.length, 148);
  assert.deepEqual(report.mismatches, []);
  const stored = report.observations.find(row =>
    row.input.stored && row.input.pending && row.input.active);
  assert.equal(stored.expected.commands[0].slice(0, 2), '5c');
  assert.equal(stored.expected.commands[1].slice(0, 2), '18');
  const negativeZero = report.observations.find(row =>
    row.input.scalarBits === '0x8000000000000000');
  assert(negativeZero.expected.commands[0].endsWith('0000000000000080'));
});
