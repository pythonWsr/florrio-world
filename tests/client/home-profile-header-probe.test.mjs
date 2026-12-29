import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeHomeProfileHeader } from '../../tools/client/recovery/home-profile-header-probe.mjs';

test('original f2545 preserves recovered header values, fallback behavior and inventory boundary', async () => {
  const result = await probeHomeProfileHeader();
  assert.equal(result.caseCount, 33);
  assert.equal(result.transformation.kind, 'append-function-exports-only');
  assert.equal(result.transformation.codeAndDataUnchanged, true);
  assert.deepEqual(Object.keys(result.hostCalls), ['a.Ka']);
  assert(result.hostCalls['a.Ka'] > 0);
  const byName = new Map(result.observations.map(item => [item.name, item]));
  assert.equal(byName.get('truncated-header-2').header, null);
  assert.equal(byName.get('truncated-header-3').header.publicHandle, 'h');
  assert.equal(byName.get('truncated-header-9').header.banUntil, '44');
  assert.equal(byName.get('truncated-header-12').header.firstSignedCounter, '-1');
  assert.equal(byName.get('truncated-header-14').header.experience, '-8');
  assert.equal(byName.get('unsigned-ban-maximum').header.banUntil, '18446744073709551615');
  assert.equal(byName.get('owned-strings-256').header.nickname.length, 256);
  for (const item of result.observations.filter(item => item.inputBytes > item.headerBoundary)) {
    assert.deepEqual(item.firstInventoryCounters, [0x12345, 0x1abcde]);
    assert(item.nativeFinalCursor > item.headerBoundary);
  }
});
