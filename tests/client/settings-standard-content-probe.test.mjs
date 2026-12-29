import assert from 'node:assert/strict';
import test from 'node:test';
import {
  probeSettingsStandardContent,
} from './settings-standard-content-probe.mjs';

test('Game, Graphics and Controls content match the original renderer', async () => {
  const report = await probeSettingsStandardContent();
  assert.equal(report.observations.length, 360);
  assert.equal(report.mismatches.length, 0,
    JSON.stringify(report.mismatches.slice(0, 1)));
  assert(report.transformations.every(item =>
    item.originalFunctionBodiesUnchanged && item.originalBodyCount === 7572));
});
