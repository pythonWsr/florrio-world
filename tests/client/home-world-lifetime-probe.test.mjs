import assert from 'node:assert/strict';
import test from 'node:test';
import { probeHomeWorldLifetime } from '../../tools/client/recovery/home-world-lifetime-probe.mjs';

test('world references retain pending identities and scene bytes match original', async () => {
  const report = await probeHomeWorldLifetime();
  assert.equal(report.scenarios, 32);
  assert.equal(report.frames, 1324);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.instrumentation.kind, 'exports-only');
  const step = name => report.observations.find(row => row.name === name).expected;
  assert.equal(step('full-pending-and-generation/0').views[0].follow, 0);
  assert.equal(step('full-pending-and-generation/1').views[0].follow, 32770);
  assert.equal(step('full-pending-and-generation/4').views[0].follow, 0);
  assert.equal(step('full-pending-and-generation/6').views[0].follow, 32770);
  assert.deepEqual(step('scene-three-bytes/256').entities[0].scene, [255, 0, 126]);
});
