import assert from 'node:assert/strict';
import test from 'node:test';

import { probeSettingsScrollbars } from '../../tools/client/recovery/settings-scrollbars-probe.mjs';

test('Settings scrollbar painting, capture and finite hit geometry match the original', async () => {
  const report = await probeSettingsScrollbars();
  assert.equal(report.result, 'local-differential-passed');
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.observations.filter(item => item.input.padding === 0).length, 367);
  assert.equal(report.observations.filter(item => item.input.padding === 8).length, 92);
  assert(report.observations.some(item => !item.hitGeometryCompared));
});
