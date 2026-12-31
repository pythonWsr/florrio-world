import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeMeasuredTextDraw } from '../../tools/client/recovery/measured-text-draw-probe.mjs';
import { decodeCanvasCommands } from '../../tools/client/recovery/canvas-commands.mjs';

test('whole original centered/rotated text preserves commands, measurements and parent state', async () => {
  const report = await probeMeasuredTextDraw({ rotated: true });
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert(report.observations.length > 700);
  assert(report.cases.some(item => item.name.startsWith('rotation-threshold')));
  assert(report.cases.some(item => item.name === 'synchronized-equal'));
  assert(report.cases.some(item => item.name.startsWith('changing-width')));
  assert.deepEqual(report.mismatches, []);
  const commands = name => decodeCanvasCommands(Buffer.from(
    report.observations.find(row => row.name === name).expected[0], 'hex'));
  assert(!commands('synchronized-equal').some(command => command.opcode === 6));
  assert(commands('synchronized-signed-zero').some(command => command.opcode === 6));
});
