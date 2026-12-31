import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeRarityPalette } from '../../tools/client/recovery/rarity-palette-probe.mjs';

test('the shared rarity palette matches the unchanged original color providers', async () => {
  const report = await probeRarityPalette();
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert.equal(report.observations.length, 2563);
  assert.deepEqual(report.mismatches, []);
  assert.deepEqual(report.observations[0].expected, [126, 239, 109]);
  assert.deepEqual(report.observations[9].expected, [85, 85, 85]);
  for (const row of report.observations.filter(row => row.input.common))
    assert.deepEqual(row.expected, [126, 239, 109]);
});
