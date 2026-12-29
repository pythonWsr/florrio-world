#!/usr/bin/env node

import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { dataSegments } from './import-content-keys.mjs';
import { normalizedPathBytes } from './import-home-icon-paths.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';
import { decodePathCommands, openVectorIconOriginal } from './vector-icon-cache-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const resources = [
  { name: 'passkey', pointer: 421799, length: 550,
    sha256: '45af555e28ab8b5e0eb16f938747a4ff9dea719fcee811bd6d59297ee086cb7b' },
  { name: 'apple', pointer: 316762, length: 303,
    sha256: 'af1c9772cd3e9613572bbadfb503fb0b8452065966d6c0aaa0f0dd52710ab0a7' },
];

export async function probeLoginIcons() {
  const runtime = await openVectorIconOriginal({
    observe_passkey: 1452,
    observe_discord: 1578,
    observe_apple: 2037,
    observe_stroke: 403,
  });
  const exports = runtime.exports;
  const bytes = new Uint8Array(exports.Nf.buffer);
  const view = new DataView(bytes.buffer);
  const allocate = size => {
    const pointer = exports.Qf(size);
    assert(pointer > 0 && pointer + size <= bytes.length);
    bytes.fill(0, pointer, pointer + size);
    return pointer;
  };
  const clear = () => view.setUint32(4648944, 0, true);
  const materialize = (name, pointer) => {
    clear();
    const handlePointer = exports.observe_materialize_path(pointer);
    const handle = view.getUint32(handlePointer, true);
    const commands = decodePathCommands(runtime.commands(), handle);
    clear();
    exports.observe_fill_path(0, handle, bytes[pointer + 388] ? 0 : 1);
    const fill = decodeCanvasCommands(runtime.commands());
    assert.equal(fill.length, 1);
    assert.equal(fill[0].opcode, 10);
    return { name, commands,
      fillRule: fill[0].operands[2].value ? 'nonzero' : 'even_odd' };
  };

  const triangle = runtime.parsePath(
    'M1 0L-0.5000000596046448 0.8660253882408142'
    + 'L-0.49999991059303284 -0.866025447845459Z');
  const guestFill = { name: 'guest_fill', commands: triangle.commands,
    fillRule: triangle.fillRule };
  const stroked = allocate(512);
  exports.observe_stroke(stroked, triangle.pointer, 1, 1, 1, 1);
  const guestOutline = materialize('guest_outline', stroked);

  const direct = [];
  for (const name of ['passkey', 'discord', 'apple']) {
    const context = allocate(272);
    for (const offset of [0, 12, 24, 36])
      view.setFloat32(context + offset, 1, true);
    clear();
    exports[`observe_${name}`](context);
    const raw = runtime.commands();
    const decoded = decodeCanvasCommands(raw);
    const created = decoded.filter(command => command.opcode === 61);
    assert.equal(created.length, 1, name);
    const handle = created[0].operands[0].value;
    const geometry = decoded.filter(command =>
      command.opcode >= 61 && command.opcode <= 70
      && command.operands[0].value === handle);
    const commands = decodePathCommands(Buffer.concat(geometry.map(command =>
      raw.subarray(command.offset, command.offset + command.bytes))), handle);
    const fill = decoded.filter(command => command.opcode === 10
      && command.operands[1].value === handle);
    assert.equal(fill.length, 1, name);
    direct.push({ name, commands,
      fillRule: fill[0].operands[2].value ? 'nonzero' : 'even_odd',
      transforms: decoded.filter(command => command.opcode === 6)
        .map(command => command.operands.map(operand => operand.value)),
      drawCommands: decoded.filter(command => command.opcode === 36)
        .map(command => command.operands.map(operand => operand.value)) });
  }

  const segments = dataSegments(
    await fs.readFile(path.join(root, 'reference/52618cae/client.wasm')));
  for (const resource of resources) {
    const segment = segments.find(segment => resource.pointer >= segment.offset
      && resource.pointer + resource.length < segment.offset + segment.data.length);
    assert(segment, resource.name);
    const start = resource.pointer - segment.offset;
    assert.equal(segment.data.indexOf(0, start), start + resource.length);
    const text = segment.data.subarray(start, start + resource.length);
    assert.equal(hash(text), resource.sha256);
    const parsed = runtime.parsePath(text.toString('ascii'));
    const observed = direct.find(entry => entry.name === resource.name);
    assert.deepEqual(parsed.commands, observed.commands);
    assert.equal(parsed.fillRule, observed.fillRule);
    observed.resourceSha256 = resource.sha256;
  }
  const paths = [guestFill, guestOutline, ...direct];
  const counts = [5, 29, 47, 44, 16];
  paths.forEach((entry, index) => {
    assert.equal(entry.commands.length, counts[index], entry.name);
    assert.equal(entry.fillRule, 'nonzero', entry.name);
    entry.normalizedSha256 = hash(normalizedPathBytes(entry.commands));
  });
  return {
    schema: 'client.login-icon-probe/1',
    originalSha256: '049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42',
    transformation: runtime.transformation,
    paths,
    hostCalls: runtime.hostCalls,
    scope: 'Original-only icon geometry and identity-context drawing; no homepage visual acceptance.',
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 || (args.length === 2 && args[0] === '--out' && args[1]),
    'Usage: node tools/client/recovery/login-icon-probe.mjs [--out report.json]');
  const text = `${JSON.stringify(await probeLoginIcons(), null, 2)}\n`;
  if (args.length) {
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, text);
    console.log(output);
  } else {
    console.log(text);
  }
}
