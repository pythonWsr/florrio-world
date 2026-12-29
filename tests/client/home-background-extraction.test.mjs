import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import test from 'node:test';
import { fileURLToPath } from 'node:url';

import {
  extractHomeBackgroundResources,
  generateHomeBackgroundResources,
  probeHomeBackgroundOriginal,
} from '../../tools/client/recovery/import-home-background.mjs';

const root = fileURLToPath(new URL('../../', import.meta.url));

test('grass resources retain original ordered fills and binary32 path commands', async () => {
  const observed = await extractHomeBackgroundResources();
  const generated = generateHomeBackgroundResources(observed);
  assert(observed.transformation.codeAndDataUnchanged);
  assert.deepEqual(observed.resources.map(entry => [entry.fills, entry.commands]),
    [[18, 114], [18, 114], [18, 114], [18, 114]]);
  assert.equal(await fs.readFile(path.join(root, 'client/assets/tiles/grass_paths.hpp'), 'utf8'),
    generated.header);
  assert.deepEqual(JSON.parse(await fs.readFile(
    path.join(root, 'client/assets/tiles/provenance.json'), 'utf8')), generated.provenance);
  for (const [name, svg] of observed.files) {
    assert.deepEqual(await fs.readFile(path.join(root, 'client/assets/tiles', name)), svg);
  }
});

test('original background chooses all 81 coordinate-seeded variants reproducibly', async () => {
  const observed = await probeHomeBackgroundOriginal();
  assert(observed.transformation.codeAndDataUnchanged);
  assert.equal(observed.semanticAcceptance, false);
  assert.equal(observed.cases.length, 81);
  assert.deepEqual(observed.resources.map(entry => entry.pathCount), [18, 18, 18, 18]);
  assert.deepEqual(observed.cases.map(entry => entry.variant), [
    0, 2, 2, 0, 2, 3, 2, 3, 3,
    3, 1, 1, 2, 1, 1, 2, 2, 0,
    2, 3, 2, 2, 2, 1, 0, 3, 2,
    1, 1, 3, 1, 1, 2, 0, 0, 0,
    3, 1, 3, 1, 0, 0, 1, 3, 1,
    2, 2, 2, 3, 2, 1, 2, 3, 3,
    0, 1, 1, 0, 3, 2, 0, 2, 2,
    2, 0, 1, 0, 2, 1, 0, 2, 3,
    0, 0, 2, 0, 1, 0, 1, 3, 1,
  ]);
  assert.deepEqual(observed.motionCases.map(entry => entry.yBits),
    [0, 1067701953, 1102740110, 3263831578, 3267732789]);
  assert.deepEqual(JSON.parse(await fs.readFile(
    path.join(root, 'reports/client/home-background-original.json'), 'utf8')), observed);
});
