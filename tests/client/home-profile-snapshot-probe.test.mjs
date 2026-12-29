import assert from 'node:assert/strict';
import test from 'node:test';
import { probeHomeProfileSnapshot } from '../../tools/client/recovery/home-profile-snapshot-probe.mjs';

test('canonical profile payload matches the unchanged original cache writer', async () => {
  const result = await probeHomeProfileSnapshot();
  assert(result.observations.length >= 150);
  assert.equal(result.imports.storageAccesses, 1);
  assert.equal(result.imports.storageWrites, 88);
  assert.deepEqual(result.canonicalTags, [1, 2, 5, 6, 7, 8, 9, 10, 11, 12, 13, 16]);
  assert.equal(result.result, 'canonical-payload-observed-not-homepage-accepted');
});
