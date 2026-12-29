import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import test from 'node:test';

import { floatLiteral, generateHomeIconPaths, normalizedPathBytes } from '../../tools/client/recovery/import-home-icon-paths.mjs';
import { normalizedHomeIconPaths, probeVectorIconCache } from '../../tools/client/recovery/vector-icon-cache-probe.mjs';

const root = fileURLToPath(new URL('../../', import.meta.url));

test('hexfloat coordinates preserve original binary32 signs and precision', () => {
  assert.equal(floatLiteral(0), '0x0p+0f');
  assert.equal(floatLiteral(0x80000000), '-0x0p+0f');
  assert.equal(floatLiteral(0x3f800000), '0x1p+0f');
  assert.equal(floatLiteral(0xbf800001), '-0x1.000002p+0f');
  assert.equal(floatLiteral(1), '0x0.000002p-126f');
  assert.equal(floatLiteral(0x7f7fffff), '0x1.fffffep+127f');
  assert.throws(() => floatLiteral(0x7f800000));
  assert.throws(() => floatLiteral(0xffc00000));
});

test('all static SVG path data reproduces original f410 -> f382 output', async () => {
  const observed = await normalizedHomeIconPaths();
  assert(observed.transformation.codeAndDataUnchanged);
  const generated = generateHomeIconPaths(observed.paths);
  assert.equal(await fs.readFile(path.join(root, 'client/ui/home_icon_paths.hpp'), 'utf8'),
    generated.header);
  assert.equal(await fs.readFile(path.join(root, 'client/ui/home_icon_paths.cpp'), 'utf8'),
    generated.cpp);
  assert.equal(observed.paths.reduce((count, entry) => count + entry.commands.length, 0), 407);
  for (const entry of observed.paths) {
    assert(normalizedPathBytes(entry.commands).length > entry.commands.length);
    assert.equal(entry.fillRule, 'nonzero');
  }
  assert(observed.hostCalls.every(call => call.module === 'a' && call.name === 'Ka'));
});

test('original f787 selection fixtures retain ranking, grayscale, ties, and compaction', async () => {
  const observed = await probeVectorIconCache();
  assert.deepEqual(observed.cases.map(entry => entry.chosen), [4, 1, 1, 1, 0, 1, 2]);
  assert.deepEqual(observed.cases.at(-1).remaining, [1, 2]);
  assert.deepEqual(observed.rasterCases.map(entry => entry.raster?.width ?? null),
    [564, 2253, 41114, 1, 1, null, 1]);
  assert(observed.transformation.codeAndDataUnchanged);
  assert.equal(observed.semanticAcceptance, false);
});
