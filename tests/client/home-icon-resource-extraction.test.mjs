import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import test from 'node:test';

import { extractHomeIconResources, generateHomeIconResources } from
  '../../tools/client/recovery/import-home-icons.mjs';

test('named toolbar path resources retain exact original static bytes', async () => {
  const wasm = await fs.readFile(new URL('../../reference/52618cae/client.wasm', import.meta.url));
  const entries = extractHomeIconResources(wasm);
  assert.equal(entries.length, 10);
  assert.equal(new Set(entries.map(entry => entry.name)).size, 10);
  assert.equal(entries.reduce((sum, entry) => sum + entry.length, 0), 7702);
  const generated = generateHomeIconResources(entries);
  for (const [key, name] of [['header', 'home_icon_resources.hpp'], ['cpp', 'home_icon_resources.cpp']]) {
    assert.equal(await fs.readFile(new URL(`../../client/ui/${name}`, import.meta.url), 'utf8'),
      generated[key], name);
  }
  const changed = Buffer.from(wasm);
  changed[0] ^= 1;
  assert.throws(() => extractHomeIconResources(changed), /frozen original client.wasm/);
});
