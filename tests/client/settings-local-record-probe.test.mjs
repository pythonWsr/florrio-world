import assert from 'node:assert/strict';
import test from 'node:test';
import { probeSettingsLocalRecord } from '../../tools/client/recovery/settings-local-record-probe.mjs';

test('complete local settings records preserve original values and favorites', async () => {
  const result = await probeSettingsLocalRecord();
  assert.equal(result.transformation.codeAndDataUnchanged, true);
  assert(result.scenarios > 1200);
  assert.deepEqual(result.mismatches, []);
  assert.equal(result.result, 'bounded-value-semantics');
});
