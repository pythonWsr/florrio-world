#!/usr/bin/env node

import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, JS_SHA, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports, root } from './original-runner.mjs';

// Source-bound observation locations belong only to the frozen artifact.
// The typed implementation uses owned fields and never imports this table.
const original = Object.freeze({
  profilePresent: 5662544,
  inventory: 5650824,
  progressBytes: 5662400,
  packedFlags: 5662360,
  signedCounterAfterProgress: 5650816,
});
const header = Buffer.from([12, 104, 0, 112, 0, 110, 0, 2, 0x81, 1, 0x8f, 1]);
const extension = Buffer.from([7, 2, 0x34, 0x12, 1]);
const u32Boundaries = [0, 1, 127, 128, 16383, 16384, 2097152, 268435456, 0xffffffff];

function unsigned(value) {
  const bytes = [];
  do {
    const byte = Number(value & 127n);
    value >>= 7n;
    bytes.push(byte | (value ? 128 : 0));
  } while (value);
  return Buffer.from(bytes);
}

function signed(value) {
  return unsigned(BigInt.asUintN(64, (value << 1n) ^ (value >> 63n)));
}

function emptyFields() {
  return {
    inventory: Array(1190).fill(0),
    progressBytes: Array(142).fill(0),
    packedFlags: Array(4).fill(false),
    signedCounterAfterProgress: '0',
  };
}

function pattern() {
  const fields = emptyFields();
  fields.inventory = fields.inventory.map((_, index) =>
    u32Boundaries[index % u32Boundaries.length]);
  fields.progressBytes = fields.progressBytes.map((_, index) => (index * 73 + 19) & 255);
  return fields;
}

function inventoryBytes(fields) {
  return Buffer.concat([header,
    ...fields.inventory.map(value => unsigned(BigInt(value)))]);
}

function fixedBytes(fields, discarded = 0, padding = 0) {
  const flags = fields.packedFlags.reduce(
    (byte, flag, bit) => byte | (Number(flag) << bit), padding);
  return Buffer.concat([inventoryBytes(fields), Buffer.from(fields.progressBytes),
    Buffer.from([flags]), signed(BigInt(fields.signedCounterAfterProgress)),
    unsigned(BigInt(discarded))]);
}

export function homeProfileFixedCases() {
  const cases = [];
  const add = (name, bytes, expected, fixedBoundary = bytes.length,
    nativeFinalCursor = bytes.length) => {
    cases.push({ name, bytes, expected, fixedBoundary, nativeFinalCursor });
  };
  const full = (name, fields, discarded = 0, padding = 0, trailing = extension) => {
    const fixed = fixedBytes(fields, discarded, padding);
    add(name, Buffer.concat([fixed, trailing]), fields, fixed.length);
  };

  full('zero-fixed-no-extensions', emptyFields(), 0, 0, Buffer.alloc(0));
  full('all-u32-boundaries-and-raw-progress', pattern(), 0xffffffff, 0xf0);
  for (let flags = 0; flags < 16; ++flags) {
    const fields = pattern();
    fields.packedFlags = fields.packedFlags.map((_, bit) => Boolean((flags >> bit) & 1));
    fields.signedCounterAfterProgress = String(flags % 2 ? -65 : 64);
    full(`packed-flags-${flags}`, fields, flags % 2 ? 128 : 127, 0xf0);
  }
  for (const value of [-9223372036854775808n, -1n, 0n, 1n, 9223372036854775807n]) {
    const fields = pattern();
    fields.signedCounterAfterProgress = String(value);
    full(`signed-counter-${value}`, fields);
  }

  const fields = pattern();
  const inventory = inventoryBytes(fields);
  for (const index of [0, 1, 2, 3, 4, 7, 8, 1188, 1189]) {
    const before = Buffer.concat([header,
      ...fields.inventory.slice(0, index).map(value => unsigned(BigInt(value)))]);
    const encoded = unsigned(BigInt(fields.inventory[index]));
    for (let count = 0; count < encoded.length; ++count) {
      const expected = emptyFields();
      expected.inventory.splice(0, index, ...fields.inventory.slice(0, index));
      expected.inventory[index] = encoded.subarray(0, count).reduce(
        (value, byte, group) => value + ((byte & 127) * 2 ** (group * 7)), 0);
      add(`truncated-inventory-${index}-${count}`,
        Buffer.concat([before, encoded.subarray(0, count)]), expected);
    }
  }

  for (const count of [0, 1, 2, 63, 141, 142]) {
    const expected = emptyFields();
    expected.inventory = [...fields.inventory];
    expected.progressBytes.splice(0, count, ...fields.progressBytes.slice(0, count));
    add(`truncated-progress-${count}`,
      Buffer.concat([inventory, Buffer.from(fields.progressBytes.slice(0, count))]), expected);
  }

  const beforeSigned = Buffer.concat([inventory, Buffer.from(fields.progressBytes),
    Buffer.from([0xff])]);
  const signedMinimum = signed(-9223372036854775808n);
  for (let count = 0; count <= signedMinimum.length; ++count) {
    const expected = { ...fields, packedFlags: Array(4).fill(true) };
    expected.signedCounterAfterProgress = count === signedMinimum.length
      ? '-9223372036854775808' : count ? String(-(1n << BigInt(count * 7 - 1))) : '0';
    add(`truncated-signed-counter-${count}`,
      Buffer.concat([beforeSigned, signedMinimum.subarray(0, count)]), expected);
  }

  const beforeDiscarded = Buffer.concat([beforeSigned, signed(-65n)]);
  const discardedMaximum = unsigned(0xffffffffn);
  for (let count = 0; count <= discardedMaximum.length; ++count) {
    const expected = { ...fields, packedFlags: Array(4).fill(true),
      signedCounterAfterProgress: '-65' };
    add(`truncated-discarded-${count}`,
      Buffer.concat([beforeDiscarded, discardedMaximum.subarray(0, count)]), expected);
  }

  const invalidDiscarded = Buffer.concat([fixedBytes(emptyFields()).subarray(0, -1),
    Buffer.from([0x80, 0x80, 0x80, 0x80, 0xff])]);
  add('overflowing-discarded-keeps-extension-boundary',
    Buffer.concat([invalidDiscarded, extension]), emptyFields(), invalidDiscarded.length);
  const zero = fixedBytes(emptyFields());
  const invalidInventory = Buffer.concat([zero.subarray(0, header.length),
    Buffer.from([0x80, 0x80, 0x80, 0x80, 0xff]), zero.subarray(header.length + 1)]);
  const invalidExpected = emptyFields();
  invalidExpected.inventory[0] = 0xf0000000;
  add('overflowing-inventory-keeps-extension-boundary',
    Buffer.concat([invalidInventory, extension]), invalidExpected, invalidInventory.length);

  add('header-only-fixed-defaults', header, emptyFields());
  add('unsupported-version', Buffer.from([11, 0]), null, 1, 1);
  add('unterminated-first-string', Buffer.from([12, 104]), null);
  return cases;
}

function inventoryDigest(inventory) {
  const bytes = Buffer.alloc(inventory.length * 4);
  inventory.forEach((value, index) => bytes.writeUInt32LE(value, index * 4));
  return sha256(bytes);
}

export async function probeHomeProfileFixed() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, { observe_home_profile: 2545 });
  const module = await WebAssembly.compile(patched.bytes);
  const imports = {}, hostCalls = new Map();
  let exports;
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      const name = `${entry.module}.${entry.name}`;
      hostCalls.set(name, (hostCalls.get(name) ?? 0) + 1);
      assert.equal(name, 'a.Ka', `Undeclared profile-fixed import ${name}`);
      const [destination, source, length] = args;
      const bytes = new Uint8Array(exports.Nf.buffer);
      assert(destination >= 0 && source >= 0 && length >= 0);
      assert(destination + length <= bytes.length && source + length <= bytes.length);
      bytes.copyWithin(destination, source, source + length);
      return 0;
    };
  }
  exports = (await WebAssembly.instantiate(module, imports)).exports;
  const bytes = new Uint8Array(exports.Nf.buffer);
  const view = new DataView(bytes.buffer);
  const allocate = size => {
    const pointer = exports.Qf(Math.max(size, 16));
    assert(pointer > 0 && pointer + size <= bytes.length);
    bytes.fill(0, pointer, pointer + size);
    return pointer;
  };
  const observations = [];
  for (const fixture of homeProfileFixedCases()) {
    const input = allocate(fixture.bytes.length);
    bytes.set(fixture.bytes, input);
    const reader = allocate(16);
    view.setUint32(reader, input, true);
    view.setUint32(reader + 4, fixture.bytes.length, true);
    exports.observe_home_profile(reader);
    const fields = bytes[original.profilePresent] ? {
      inventory: Array.from({ length: 1190 }, (_, index) =>
        view.getUint32(original.inventory + index * 4, true)),
      progressBytes: Array.from(bytes.subarray(original.progressBytes,
        original.progressBytes + 142)),
      packedFlags: Array.from(bytes.subarray(original.packedFlags,
        original.packedFlags + 4), value => value !== 0),
      signedCounterAfterProgress:
        view.getBigInt64(original.signedCounterAfterProgress, true).toString(),
    } : null;
    assert.deepEqual(fields, fixture.expected, fixture.name);
    const nativeFinalCursor = view.getUint32(reader + 8, true);
    const nativeFinalBitCursor = view.getUint32(reader + 12, true);
    assert.equal(nativeFinalCursor, fixture.nativeFinalCursor, fixture.name);
    assert.equal(nativeFinalBitCursor, 0, fixture.name);
    observations.push({
      name: fixture.name,
      inputBytes: fixture.bytes.length,
      inputSha256: sha256(fixture.bytes),
      fixedBoundary: fixture.fixedBoundary,
      nativeFinalCursor,
      nativeFinalBitCursor,
      fields: fields ? {
        inventorySha256: inventoryDigest(fields.inventory),
        inventorySamples: [0, 1, 7, 8, 1188, 1189].map(index =>
          ({ index, value: fields.inventory[index] })),
        progressHex: Buffer.from(fields.progressBytes).toString('hex'),
        packedFlags: fields.packedFlags,
        signedCounterAfterProgress: fields.signedCounterAfterProgress,
      } : null,
    });
    exports.Pf(reader);
    exports.Pf(input);
  }
  return {
    schema: 'world.client-home-profile-fixed-observation/1',
    build: BUILD,
    originalSha256: sha256(wasm),
    jsSha256: sha256(js),
    transformation: patched.transformation,
    declaredHostImports: { 'a.Ka': 'original complete-memory copyWithin' },
    hostCalls: Object.fromEntries(hostCalls),
    boundary: 'after 1190 u32, 142 bytes, four bits, signed i64 and discarded u32; before first extension tag',
    caseCount: observations.length,
    observations,
    limits: [
      'Isolated original f2545 execution, not browser startup or server authorization.',
      'Full inventory arrays and raw progress bytes are asserted before compact digest reporting.',
      'The original continues through extensions; fixedBoundary is the intentionally earlier typed boundary.',
      'Packed flags and the signed counter retain neutral names pending native UI consumer evidence.',
      'No codec, cryptanalysis, profile readiness, or complete account-data claim is made.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 || (args.length === 2 && args[0] === '--out' && args[1]),
    'Usage: node tools/client/recovery/home-profile-fixed-probe.mjs [--out report.json]');
  const text = `${JSON.stringify(await probeHomeProfileFixed(), null, 2)}\n`;
  if (args.length) {
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, text);
    console.log(output);
  } else {
    process.stdout.write(text);
  }
}
