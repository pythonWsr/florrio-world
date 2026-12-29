import assert from 'node:assert/strict';
import test from 'node:test';

import { probeHomeAuthorizationGates } from '../../tools/client/recovery/home-authorization-gates-probe.mjs';

test('original homepage scene/category gates cover every typed snapshot', async () => {
  const report = await probeHomeAuthorizationGates();
  assert.equal(report.gateCases.length, 512);
  assert.equal(report.gateResultsFnv1a64, 'e1723985a64926e5');
  assert.equal(report.callbackCases.length, 124);
  assert.deepEqual(report.hostCalls, []);
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert.deepEqual(report.transformation.exports, {
    observe_home_scene_gate: 891,
    observe_home_category_gate: 664,
    observe_passkey_login_callback: 5333,
  });
  for (let mask = 0; mask < 256; ++mask) {
    assert.equal(report.gateCases[mask].sceneGate,
      report.gateCases[mask + 256].sceneGate);
    assert.deepEqual(report.gateCases[mask].categoryGates,
      report.gateCases[mask + 256].categoryGates);
  }
  const initial = report.gateCases.find(value =>
    value.sceneActive && value.mask === 0);
  assert.deepEqual(initial.categoryGates, [1, 0, 1, 0, 0]);
  const currentFlaggedScene = report.gateCases.find(value =>
    value.sceneActive && value.mask === 232);
  assert.deepEqual(currentFlaggedScene.categoryGates, [1, 1, 0, 0, 0]);
});
