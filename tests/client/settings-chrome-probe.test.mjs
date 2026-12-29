import assert from 'node:assert/strict';
import test from 'node:test';

import { probeSettingsChrome } from '../../tools/client/recovery/settings-chrome-probe.mjs';

test('Settings shared chrome retains measurements, culling, drawing and close geometry', async () => {
  const report = await probeSettingsChrome();
  assert.equal(report.result, 'local-differential-passed');
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.mismatches.length, 0,
    JSON.stringify(report.mismatches.slice(0, 4), null, 2));
  assert.equal(report.observations.length, 82);
  assert(report.observations.every(item =>
    item.measurementMatches && item.drawingMatches && item.resourcesMatch));
});
