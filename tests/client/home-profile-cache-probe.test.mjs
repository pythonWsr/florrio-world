import assert from 'node:assert/strict';
import { test } from 'node:test';
import { probeHomeProfileCache } from '../../tools/client/recovery/home-profile-cache-probe.mjs';

test('original successful profile72 applies freshness before canonical cache persistence', async () => {
  const result = await probeHomeProfileCache();
  assert.equal(result.result, 'observed-not-accepted');
  assert(result.transformation.codeAndDataUnchanged);
  const available = result.modes.find(row => row.mode === 'available');
  assert.deepEqual(available.events.map(event => event.kind),
    ['storage-access', 'storage-write', 'storage-write']);
  assert(available.events.every(event => event.accountPresent && event.profileReady));
  assert.equal(available.events[1].key, 'cached_account_data');
  assert.equal(available.events[1].profileVersion, 12);
  assert(available.events[1].snapshotBytes > 42);
  assert.equal(available.observations[1].events.length, 0);
  assert.equal(available.observations[3].events.length, 0);
  const unavailable = result.modes.find(row => row.mode === 'unavailable');
  assert.deepEqual(unavailable.events.map(event => event.kind), ['storage-access']);
  assert(unavailable.observations.every(row => row.failure === null && row.profileReady));
  const fails = result.modes.find(row => row.mode === 'write-fails');
  assert.deepEqual(fails.events.map(event => event.kind), ['storage-access', 'storage-write']);
  assert.deepEqual(fails.observations[0].failure,
    { name: 'Error', message: 'fixture storage write failure' });
  assert.equal(fails.observations[0].profileReady, true);
});
