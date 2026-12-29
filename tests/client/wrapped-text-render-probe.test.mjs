import assert from 'node:assert/strict';
import test from 'node:test';
import { probeWrappedTextRender } from '../../tools/client/recovery/wrapped-text-render-probe.mjs';

test('WrappedText preserves original clipping, transforms and render command bytes', async () => {
  const report = await probeWrappedTextRender();
  assert.equal(report.observations.length, 750);
  assert.equal(report.mismatches.length, 0, JSON.stringify(report.mismatches.slice(0, 2)));
});
