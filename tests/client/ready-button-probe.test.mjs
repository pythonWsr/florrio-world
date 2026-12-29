import assert from 'node:assert/strict';
import test from 'node:test';

import { probeReadyButtons } from '../../tools/client/recovery/ready-button-probe.mjs';

test('original Ready face and biome palette retain generation-gated input feedback', async () => {
  const observed = await probeReadyButtons();
  assert(observed.transformation.codeAndDataUnchanged);
  assert(observed.paletteHostCalls.length > 0);
  assert(observed.paletteHostCalls.every(call => call.module === 'a' && call.name === 'Ka'));
  assert.deepEqual(observed.drawHostCalls, []);
  assert.deepEqual(observed.palette, [
    { name: 'garden', color: [30, 167, 97] },
    { name: 'desert', color: [236, 220, 184] },
    { name: 'ocean', color: [87, 133, 186] },
    { name: 'jungle', color: [58, 160, 73] },
    { name: 'hel', color: [143, 56, 56] },
  ]);
  assert.deepEqual(observed.disabledColor, [119, 119, 119]);
  const idle = [29, 209, 41], hover = [51, 213, 62], down = [26, 188, 36];
  const expectedFaces = [idle, hover, down, down, down, down, down, down,
    idle, down, idle, down, idle];
  assert.equal(observed.cases.length, expectedFaces.length);
  observed.cases.forEach((entry, index) => {
    assert.deepEqual(entry.commands, [
      [14, 77],
      [6, 77, 1, 0, 0, 1, 0, 0],
      [30, 77, -3, -3, 186, 56, 12, 12, 12, 12],
      [21, 77, 23, 169, 33],
      [8, 77],
      [14, 77],
      [30, 77, 3, 3, 174, 44, 6, 6, 6, 6],
      [21, 77, ...expectedFaces[index]],
      [8, 77],
    ], entry.name);
  });
});
