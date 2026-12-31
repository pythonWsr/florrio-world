import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeInventoryCell } from '../../tools/client/recovery/inventory-cell-probe.mjs';

test('original Inventory cell prefix preserves signed gates and persistent scale motion', async () => {
  const report = await probeInventoryCell();
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.observations.length, 1948);
  assert.deepEqual(report.mismatches, []);
  const sequence = report.observations.filter(row => row.name.startsWith('sequence-'));
  assert.equal(sequence.length, 160);
  assert.equal(sequence[79].expected[2], 0);
  assert.equal(sequence[80].expected[2], 1);
});
