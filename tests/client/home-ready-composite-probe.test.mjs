import assert from 'node:assert/strict';
import test from 'node:test';

import {
  normalizeHomeReadyCommands, probeHomeReadyComposite,
} from '../../tools/client/recovery/home-ready-composite-probe.mjs';

test('Ready command normalization preserves context state and path transforms', () => {
  const commands = [
    { opcode: 6, operands: [77, 2, 0, 0, 2, 10, 20] },
    { opcode: 30, operands: [77, 1, 2, 3, 4, 5, 5, 5, 5] },
    { opcode: 21, operands: [77, 10, 20, 30] },
    { opcode: 25, operands: [77, 0.5] },
    { opcode: 8, operands: [77] },
    { opcode: 3, operands: [77] },
    { opcode: 6, operands: [77, 1, 0, 0, 1, 5, 6] },
    { opcode: 42, operands: [77, 24] },
    { opcode: 43, operands: [77, 1] },
    { opcode: 33, operands: [77, 3] },
    { opcode: 22, operands: [77, 1, 2, 3] },
    { opcode: 41, operands: [77, 7, 8, 'A'] },
    { opcode: 4, operands: [77] },
    { opcode: 40, operands: [77, 9, 10, 'B'] },
    { opcode: 40, operands: [9, 0, 0, 'measurement-only'] },
  ];
  assert.deepEqual(normalizeHomeReadyCommands(commands), [
    {
      kind: 'rounded_rect', transform: [2, 0, 0, 2, 10, 20],
      rect: [1, 2, 3, 4], radii: [5, 5, 5, 5], color: [10, 20, 30], alpha: 0.5,
    },
    {
      kind: 'stroke_text', transform: [1, 0, 0, 1, 5, 6], at: [7, 8], text: 'A',
      fontSize: 24, textAlign: 1, color: [1, 2, 3], alpha: 0.5, lineWidth: 3,
    },
    {
      kind: 'fill_text', transform: [2, 0, 0, 2, 10, 20], at: [9, 10], text: 'B',
      fontSize: 10, textAlign: 0, color: [10, 20, 30], alpha: 0.5,
    },
  ]);
  assert.throws(() => normalizeHomeReadyCommands([{ opcode: 4, operands: [77] }]),
    /Unbalanced Canvas restore/);
});

test('original complete Ready constructor and drawing retain all twelve controlled cases', async () => {
  const report = await probeHomeReadyComposite();
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.observations.length, 12);
  for (const observation of report.observations) {
    const { mask, locked, guestLimited } = observation.options;
    const width = guestLimited ? 558 : locked ? 278 : mask === 31 ? 262 : 225.75;
    const height = guestLimited
      ? locked ? 194.79998779296875 : mask === 31 ? 270.3999938964844
        : mask === 2 ? 236.39999389648438 : 172.39999389648438
      : locked ? 152.39999389648438 : mask === 31 ? 228 : mask === 2 ? 194 : 130;
    assert.deepEqual(observation.measured, [width, height, width, height, width, height]);
    const labels = observation.drawCommands.filter(command => command.kind === 'fill_text');
    assert.deepEqual(labels.map(command => command.text), [
      guestLimited ? 'Guest' : 'A', 'Ready',
      ...(locked ? ['You are stuck in Hel for 1 second.']
        : mask === 31 ? ['Garden', 'Desert', 'Ocean', 'Jungle', 'Hel']
          : mask === 2 ? ['Garden', 'Desert'] : []),
      ...(guestLimited
        ? ['You can choose a nickname once you link an account or reach level 10.'] : []),
    ]);
    assert(labels.every(command => command.textAlign === 1 && command.alpha === 1));
    assert.deepEqual(labels.find(command => command.text === 'Ready'), {
      kind: 'fill_text',
      transform: [1, 0, 0, 1, (width - 225.75) / 2 + (guestLimited ? 32 : 0) + 106,
        55.75],
      at: [40.375, 28.875], text: 'Ready', fontSize: 27.5,
      textAlign: 1, color: [255, 255, 255], alpha: 1,
    });
    if (locked) {
      const text = labels.find(command => command.text.startsWith('You are stuck'));
      assert.deepEqual(text.color, [255, 51, 51]);
      assert.deepEqual(text.transform, [1, 0, 0, 1, (width - 278) / 2, 130]);
    }
    const rounded = observation.drawCommands.filter(command =>
      command.kind === 'rounded_rect');
    assert.equal(rounded.length, locked || mask === 0 ? 2 : mask === 2 ? 7 : 13);
    assert.deepEqual(rounded[0].color, [23, 169, 33]);
    assert.deepEqual(rounded[1].color, [29, 209, 41]);
    assert.deepEqual(rounded[0].rect, [-3, -3, 136.75, 56]);
    assert.deepEqual(rounded[1].rect, [3, 3, 124.75, 44]);
  }
});
