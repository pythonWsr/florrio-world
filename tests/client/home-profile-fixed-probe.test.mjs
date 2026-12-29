import assert from 'node:assert/strict';
import { test } from 'node:test';

import { homeProfileFixedCases, probeHomeProfileFixed } from '../../tools/client/recovery/home-profile-fixed-probe.mjs';

test('original f2545 fixed fields preserve typed values, truncations and extension boundary', async () => {
  const result = await probeHomeProfileFixed();
  assert.equal(result.caseCount, homeProfileFixedCases().length);
  assert.equal(result.transformation.kind, 'append-function-exports-only');
  assert.equal(result.transformation.codeAndDataUnchanged, true);
  assert.deepEqual(Object.keys(result.hostCalls), ['a.Ka']);
  assert(result.hostCalls['a.Ka'] > 0);
  const byName = new Map(result.observations.map(item => [item.name, item]));
  assert.equal(byName.get('unsupported-version').fields, null);
  assert.equal(byName.get('unterminated-first-string').fields, null);
  assert.equal(byName.get('signed-counter--9223372036854775808').fields
    .signedCounterAfterProgress, '-9223372036854775808');
  assert.equal(byName.get('signed-counter-9223372036854775807').fields
    .signedCounterAfterProgress, '9223372036854775807');
  assert.equal(byName.get('truncated-signed-counter-1').fields
    .signedCounterAfterProgress, '-64');
  assert.equal(byName.get('truncated-signed-counter-9').fields
    .signedCounterAfterProgress, '-4611686018427387904');
  assert.deepEqual(byName.get('packed-flags-15').fields.packedFlags,
    [true, true, true, true]);
  assert.deepEqual(byName.get('truncated-progress-142').fields.packedFlags,
    [false, false, false, false]);
  assert.equal(byName.get('overflowing-inventory-keeps-extension-boundary').fields
    .inventorySamples[0].value, 0xf0000000);
  const withExtension = result.observations.filter(item =>
    item.inputBytes > item.fixedBoundary && item.fields);
  assert(withExtension.length > 16);
  for (const item of withExtension) {
    assert.equal(item.nativeFinalCursor, item.fixedBoundary + 5, item.name);
  }
});
