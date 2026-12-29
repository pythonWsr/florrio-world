import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import test from 'node:test';
import { parse } from 'acorn';

import { buildCanvasHost } from '../../tools/client/recovery/canvas-runtime-build.mjs';
import { extractCommandInterpreter } from '../../tools/client/recovery/canvas-command-replay.mjs';

const hash = bytes => createHash('sha256').update(bytes).digest('hex');

test('retained canvas host contains exact original function and state slices without eval', async () => {
  const original = await fs.readFile(new URL('../../reference/52618cae/client.js', import.meta.url));
  const bridge = await fs.readFile(new URL('../../client/host/canvas_runtime.mjs', import.meta.url));
  const built = buildCanvasHost(original, bridge);
  const packed = await fs.readFile(
    new URL('../../client/host/original_canvas/canvas-host.mjs', import.meta.url));
  const packedIdentity = JSON.parse(await fs.readFile(
    new URL('../../client/host/original_canvas/identity.json', import.meta.url), 'utf8'));
  assert.deepEqual(packed, built.module);
  assert.deepEqual(packedIdentity, built.manifest);
  const extracted = extractCommandInterpreter(original);
  assert.deepEqual(built.manifest.functions, extracted.functions);
  assert.deepEqual(built.manifest.declarations.map(value => value.name),
    ['ac', 'rb', 'x', 'ma', 'ta', 'wa', 'xg', 'wb', 'Ia']);
  const generated = built.module.toString('utf8');
  const text = original.toString('utf8');
  const functions = new Map();
  const declarations = new Map();
  const visit = node => {
    if (!node || typeof node !== 'object') return;
    if (node.type === 'FunctionDeclaration') {
      functions.set(node.id.name, generated.slice(node.start, node.end));
    }
    if (node.type === 'VariableDeclarator' && node.id?.type === 'Identifier') {
      declarations.set(node.id.name, generated.slice(node.start, node.end));
    }
    for (const value of Object.values(node)) {
      if (Array.isArray(value)) value.forEach(visit);
      else if (value && typeof value === 'object') visit(value);
    }
  };
  visit(parse(generated, { ecmaVersion: 'latest', sourceType: 'module' }));
  for (const identity of built.manifest.functions) {
    assert.equal(functions.get(identity.name), text.slice(identity.start, identity.end));
    assert.equal(hash(functions.get(identity.name)), identity.sha256);
  }
  for (const identity of built.manifest.declarations) {
    assert.equal(declarations.get(identity.name), text.slice(identity.start, identity.end));
    assert.equal(hash(declarations.get(identity.name)), identity.sha256);
  }
  assert(!/\bnew Function\b|\beval\s*\(/.test(generated + bridge));
  assert.equal(built.manifest.module.sha256, hash(built.module));
  assert.equal(built.manifest.bridge.sha256, hash(bridge));
  const changed = Buffer.from(original);
  changed[0] ^= 1;
  assert.throws(() => buildCanvasHost(changed, bridge), /frozen original/);
});
