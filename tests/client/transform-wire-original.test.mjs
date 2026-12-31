import assert from 'node:assert/strict';
import test from 'node:test';

import { probeTransformWireOriginal } from '../../tools/client/recovery/transform-wire-original.mjs';

test('frozen Transform wire timing and component27 reference lifetimes', async () => {
  const report = await probeTransformWireOriginal();
  assert.equal(report.result, 'original-observations-passed');
  assert.equal(report.instrumentation.kind, 'exports-only');
  assert.equal(report.scenarios, 11);
  assert.equal(report.frames, 62);
  assert(report.unchangedSections.some(section => section.id === 10));
  assert(report.unchangedSections.some(section => section.id === 11));
  for (const row of report.observations.filter(item =>
    item.scenario.startsWith('same-packet-'))) {
    assert.equal(row.entities[32769].wire.map, 32770);
    assert.deepEqual(row.entities[32769].links, { first: 32770, second: 32770 });
    assert.equal(row.entities[32770].inbound, 3);
  }
  for (const row of report.observations.filter(item =>
    item.scenario.startsWith('null-handle-'))) {
    assert.equal(row.entities[32769].wire.map, 0);
    assert.deepEqual(row.entities[32769].links, { first: 0, second: 0 });
  }
  const generation = report.observations.filter(item =>
    item.scenario === 'composition-pending-and-generation');
  assert.deepEqual(generation.map(row => row.entities[32769].after.x),
    [1, 11, 11, 11, 21]);
  const rotated = report.observations.filter(item =>
    item.scenario === 'rotated-changing-clock-detach');
  assert.equal(rotated.length, 5);
});
