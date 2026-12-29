import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import test from 'node:test';

import { generateReadyIcons } from '../../tools/client/recovery/import-ready-icons.mjs';
import { probeReadyIcons } from '../../tools/client/recovery/ready-icon-probe.mjs';

const root = fileURLToPath(new URL('../../', import.meta.url));

test('Ready icons match original constructor and rounded width 0.48 outline', async () => {
  const observed = await probeReadyIcons();
  assert(observed.transformation.codeAndDataUnchanged);
  assert(observed.parserCrossCheck);
  assert.deepEqual(observed.hostCalls, []);
  assert.deepEqual(observed.constructor.packedPoints,
    ['1065353216', '4566003336427339777', '-4657368696132468739']);
  assert.deepEqual(observed.constructor.verbs, [0, 1, 1, 5]);
  assert.deepEqual(observed.constructor.stroke,
    { function: 403, width: Math.fround(0.48), cap: 1, join: 1, scale: 1 });
  assert.deepEqual(observed.paths.map(entry => entry.commands.length), [5, 29]);
  assert.deepEqual(observed.paths.map(entry => entry.normalizedSha256), [
    '5011e6440615be043bd632d061027ead04b3c02f79ae15367919be6ad8a0311d',
    '1ce4281d5882480e813f73195337b166dbec69f718ecb0fa1aeb8a1944eb8b51',
  ]);
  assert(observed.paths.every(entry => entry.fillRule === 'nonzero'));
  const generated = generateReadyIcons(observed.paths);
  assert.equal(await fs.readFile(path.join(root, 'client/ui/ready_icon_paths.hpp'), 'utf8'),
    generated.header);
  assert.equal(await fs.readFile(path.join(root, 'client/ui/ready_icon_paths.cpp'), 'utf8'),
    generated.cpp);
});
