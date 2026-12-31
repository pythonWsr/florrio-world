import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probePetalCardQuantityRenderer } from '../../tools/client/recovery/petal-card-quantity-renderer-probe.mjs';
import { decodeCanvasCommands } from '../../tools/client/recovery/canvas-commands.mjs';

test('original quantity branch preserves motion, formatting, drawing and parent alpha', async () => {
  const report = await probePetalCardQuantityRenderer();
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert(report.observations.length > 600);
  assert(report.cases.some(item => item.name === 'continuous-retention'));
  assert(report.cases.some(item => item.name === 'live-host-mutation-false'));
  assert.deepEqual(report.mismatches, []);
  const commands = name => decodeCanvasCommands(Buffer.from(
    report.observations.find(row => row.name === name).expected[6], 'hex'));
  const full = commands('alpha-0.75-1').filter(command => command.opcode === 25);
  const partial = commands('alpha-0.75-0.5').filter(command => command.opcode === 25);
  assert.equal(full.length, 1, 'Opaque quantity still restores alpha after drawing');
  assert.equal(partial.length, 2, 'Translucent quantity emits multiply and restore');
});
