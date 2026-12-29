import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeHomeProfileTail } from '../../tools/client/recovery/home-profile-tail-probe.mjs';

test('original f2545 tail preserves sparse framing, typed widths and native fallbacks', async () => {
  const result = await probeHomeProfileTail();
  assert.equal(result.transformation.kind, 'append-function-exports-only');
  assert.equal(result.transformation.codeAndDataUnchanged, true);
  assert.deepEqual(Object.keys(result.hostCalls), ['a.Ka']);
  assert(result.hostCalls['a.Ka'] > 0);
  assert(result.caseCount >= 80);
  const byName = new Map(result.observations.map(item => [item.name, item]));
  assert(byName.has('complete-typed-tail'));
  assert(byName.has('duplicate-replacement-and-shop-retention'));
  assert(byName.has('tag16-short-present-signed'));
  assert(byName.has('unknown-tag-has-no-generic-payload-skip'));
  assert.deepEqual(byName.get('retains-on-unknown-selector').output, [84, 9, 2]);
  assert.deepEqual(byName.get('mob-type-85-is-invalid').output, [0, 0, 2]);
});
