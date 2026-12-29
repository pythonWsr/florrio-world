import assert from 'node:assert/strict';
import { test } from 'node:test';

import {
  probeHomeProfileReplacement, rejectedHomeProfileInputs,
} from '../../tools/client/recovery/home-profile-replacement-probe.mjs';

test('original rejected profile replacement clears account data but retains freshness', async () => {
  const result = await probeHomeProfileReplacement();
  assert.equal(result.transformation.kind, 'append-function-exports-only');
  assert.equal(result.transformation.codeAndDataUnchanged, true);
  assert.deepEqual(result.hostCalls, { 'a.Ka': 40 });
  assert.equal(result.caseCount, 20);
  for (const observation of result.observations) {
    assert(rejectedHomeProfileInputs.includes(observation.inputHex));
    assert.equal(observation.accountPresent, !observation.effects);
    assert.equal(observation.profileReady, observation.priorReady);
    assert.equal(observation.outerCursor, observation.envelopeBytes);
  }
});
