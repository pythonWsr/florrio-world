import assert from 'node:assert/strict';
import { test } from 'node:test';

import {
  probeHomeWorldPresence,
} from '../../tools/client/recovery/home-world-presence-probe.mjs';

test('original biome-choice world gate follows time-component lifetime', async () => {
  const result = await probeHomeWorldPresence();
  assert.equal(result.transformation.codeAndDataUnchanged, true);
  assert.equal(result.observations.length, 12);
  const named = name => result.observations.find(item => item.name === name);
  assert.equal(named('constructed-before-epoch').activeOwner, true);
  assert.equal(named('constructed-before-epoch').timePresent, false);
  assert.equal(named('empty-world-snapshot').timePresent, false);
  assert.equal(named('shop-does-not-establish-time').shopPresent, true);
  assert.equal(named('shop-does-not-establish-time').unlockedChoices, false);
  assert.equal(named('unix-field-establishes-time').unlockedChoices, true);
  assert.equal(named('deleting-shop-retains-time').unlockedChoices, true);
  assert.equal(named('deleting-time-clears-consumer-gate').unlockedChoices, false);
  assert.equal(named('component-list-default-time').unixSeconds, 0);
  assert.equal(named('monotonic-field-establishes-time').timePresent, true);
  assert.equal(named('unix-updates-lock-clock').lockedChoices, true);
  assert.equal(named('inactive-owner-hides-time').unlockedChoices, false);
  assert.equal(named('epoch-registry-reset-clears-time').timePresent, false);
});
