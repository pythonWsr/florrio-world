import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeHomeWorld } from '../../tools/client/recovery/home-world-probe.mjs';

test('owned homepage world matches original lifetime, singleton owners, and ticks', async () => {
  const report = await probeHomeWorld();
  assert.equal(report.exact, true);
  assert.equal(report.dependencies.some(row => row.path.startsWith('server/')), false);
  assert.equal(report.nativeCommand.includes('-Iserver'), false);
  assert.equal(report.nativeCommand.includes('-I.'), false);
  assert.equal(report.nativeCommand.includes('-fno-exceptions'), true);
  assert.equal(report.caseCount, 16);
  assert.equal(report.ordinaryHome.exact, true);
  assert.equal(report.ordinaryHome.original.mapHandle, 0);
  assert.equal(Object.hasOwn(report.ordinaryHome.original, 'parent'), false);
  assert.equal(report.ordinaryHome.original.shopOffers.length, 10);
  assert.equal(report.shopTimeObservations.length, 6);
  assert.equal(report.shopTimeObservations.every(row => row.exact), true);
  const independent = report.shopTimeObservations[0].original;
  assert.equal(independent.shopPresent && independent.timePresent, true);
  const deletedShop = report.shopTimeObservations[1].original;
  assert.equal(deletedShop.shopPresent, false);
  assert.equal(deletedShop.time.unixSeconds, 1800000000);
  const deletedTime = report.shopTimeObservations[4].original;
  assert.equal(deletedTime.timePresent, false);
  assert.equal(deletedTime.shop.nextRotation, 1800007200.5);
  assert.equal(report.unchangedSections.every(row => row.sha256.length === 64), true);
  const find = name => report.observations.find(row => row.name === name);
  assert.deepEqual(find('delete-middle-swaps-last').pool.map(row => row.handle),
    [32774, 32775]);
  assert.equal(find('same-slot-record-retains-live-identity').pool[0].handle, 32774);
  assert.equal(find('same-slot-record-retains-live-identity').pool[0].flags, 66);
  const old = find('old-tick-does-not-apply-deletion-or-fields');
  assert.equal(old.tick, 17);
  assert.equal(old.maximumTick, 18);
  assert.equal(old.acknowledgment, 23);
});
