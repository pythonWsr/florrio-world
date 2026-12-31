import assert from 'node:assert/strict';
import test from 'node:test';
import { probeOAuth2BrowserEffects } from '../../tools/client/recovery/oauth2-browser-effects-probe.mjs';

test('OAuth browser effects match original selectors including empty, duplicate and failure behavior', async () => {
  const report = await probeOAuth2BrowserEffects();
  assert.equal(report.observations.length, 40);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.observations.find(row =>
    row.input.operation === 'state' && row.input.location.includes('state=&'))
    .candidate.result, '');
  assert(report.observations.some(row =>
    row.input.historyFailure && row.candidate.effects.at(-1)?.effect === 'error' &&
    row.candidate.error === null));
  assert(report.observations.some(row =>
    row.input.operation === 'encode' && row.candidate.error?.name === 'URIError'));
});
