#!/usr/bin/env node

import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, JS_SHA, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports, root } from './original-runner.mjs';

// These source-bound locations are only for observing the frozen artifact.
// No location in this table is used by the recovered typed implementation.
const original = Object.freeze({
  profilePresent: 5662544,
  publicHandle: 5650736,
  supportPin: 5650748,
  nickname: 5650760,
  banUntil: 5650776,
  banPresent: 5650784,
  flagAfterBan: 5650793,
  firstSignedCounter: 5650800,
  experience: 5650808,
  inventory: 5650824,
});

function unsigned(value) {
  const bytes = [];
  do {
    const next = Number(value & 127n);
    value >>= 7n;
    bytes.push(next | (value ? 128 : 0));
  } while (value);
  return bytes;
}

function signed(value) {
  return unsigned(BigInt.asUintN(64, (value << 1n) ^ (value >> 63n)));
}

function headerBytes(fields) {
  const bytes = [12];
  for (const name of ['publicHandle', 'supportPin', 'nickname']) {
    bytes.push(...Buffer.from(fields[name], 'latin1'), 0);
  }
  if (fields.banUntil !== null) {
    bytes.push(1, ...unsigned(BigInt(fields.banUntil)),
      fields.flagAfterBan ? 1 : 0);
  } else {
    bytes.push(fields.flagAfterBan ? 2 : 0);
  }
  bytes.push(...signed(BigInt(fields.firstSignedCounter)),
    ...signed(BigInt(fields.experience)));
  return Buffer.from(bytes);
}

function inventoryTail() {
  const bytes = [...unsigned(0x12345n), ...unsigned(0x1abcden)];
  bytes.push(...Array(1188).fill(0), ...Array(142).fill(0), 0, 0, 0, 1);
  return Buffer.from(bytes);
}

const emptyFields = () => ({
  publicHandle: 'h', supportPin: '', nickname: '', banUntil: null,
  flagAfterBan: false, firstSignedCounter: '0', experience: '0',
});

export function homeProfileHeaderCases() {
  const cases = [];
  const add = (name, bytes, expected, inventory = [0, 0],
    headerBoundary = bytes.length) => {
    cases.push({ name, bytes, expected, inventory, headerBoundary });
  };
  const full = (name, changes) => {
    const expected = { ...emptyFields(), supportPin: 'pin', nickname: 'name', ...changes };
    const header = headerBytes(expected);
    add(name, Buffer.concat([header, inventoryTail()]), expected,
      [0x12345, 0x1abcde], header.length);
  };

  full('absent-ban-false-flag', {});
  full('absent-ban-true-flag', { flagAfterBan: true });
  full('present-zero-ban', { banUntil: '0' });
  full('present-multibyte-ban', { banUntil: '1700000000', flagAfterBan: true,
    firstSignedCounter: '-65', experience: '1234567' });
  full('unsigned-ban-maximum', { banUntil: '18446744073709551615',
    firstSignedCounter: '-9223372036854775808', experience: '9223372036854775807' });
  full('signed-counters-opposite-limits', { firstSignedCounter: '9223372036854775807',
    experience: '-9223372036854775808' });
  for (const length of [0, 10, 11, 32, 256]) {
    full(`owned-strings-${length}`, { publicHandle: 'h'.repeat(length),
      supportPin: 'p'.repeat(length), nickname: 'n'.repeat(length) });
  }
  full('raw-string-bytes', { publicHandle: '\xff\xc0\x80',
    supportPin: '\xff\xc0\x80', nickname: '\xff\xc0\x80' });

  const truncated = Buffer.from([12, 104, 0, 112, 0, 110, 0,
    1, 0xac, 2, 1, 0x81, 1, 0x8f, 1]);
  for (let length = 0; length <= truncated.length; ++length) {
    let expected = null;
    if (length >= 3) {
      expected = emptyFields();
      if (length >= 4) expected.supportPin = 'p';
      if (length >= 6) expected.nickname = 'n';
      if (length >= 8) expected.banUntil = length >= 10 ? '300'
        : length >= 9 ? '44' : '0';
      expected.flagAfterBan = length >= 11;
      if (length >= 12) expected.firstSignedCounter = length >= 13 ? '-65' : '-1';
      if (length >= 14) expected.experience = length >= 15 ? '-72' : '-8';
    }
    add(`truncated-header-${length}`, truncated.subarray(0, length), expected);
  }
  add('unsupported-version', Buffer.from([11, 104, 0]), null);
  add('unterminated-first-string', Buffer.from([12, 104]), null);
  add('minimal-installed-header', Buffer.from([12, 0]),
    { ...emptyFields(), publicHandle: '' });
  const noncanonical = headerBytes({ ...emptyFields(), supportPin: 'pin', nickname: 'name' });
  add('noncanonical-version', Buffer.concat([Buffer.from([0x8c, 0]), noncanonical.subarray(1)]),
    { ...emptyFields(), supportPin: 'pin', nickname: 'name' });
  add('overflowing-version-low-u32-twelve',
    Buffer.concat([Buffer.from([0x8c, 0x80, 0x80, 0x80, 0x10]), noncanonical.subarray(1)]),
    { ...emptyFields(), supportPin: 'pin', nickname: 'name' });
  return cases;
}

export async function probeHomeProfileHeader() {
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
      assert.equal(name, 'a.Ka', `Undeclared profile-header import ${name}`);
      // client.js line 241: P.copyWithin(a,b,b+c).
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
  const string = at => {
    const allocated = view.getInt8(at + 11) < 0;
    const length = allocated ? view.getUint32(at + 4, true) : bytes[at + 11];
    const pointer = allocated ? view.getUint32(at, true) : at;
    assert(pointer + length <= bytes.length);
    return Buffer.from(bytes.slice(pointer, pointer + length)).toString('latin1');
  };
  const observations = [];
  for (const fixture of homeProfileHeaderCases()) {
    const input = allocate(fixture.bytes.length);
    bytes.set(fixture.bytes, input);
    const reader = allocate(16);
    view.setUint32(reader, input, true);
    view.setUint32(reader + 4, fixture.bytes.length, true);
    exports.observe_home_profile(reader);
    const header = bytes[original.profilePresent] ? {
      publicHandle: string(original.publicHandle),
      supportPin: string(original.supportPin),
      nickname: string(original.nickname),
      banUntil: bytes[original.banPresent]
        ? view.getBigUint64(original.banUntil, true).toString() : null,
      flagAfterBan: bytes[original.flagAfterBan] !== 0,
      firstSignedCounter: view.getBigInt64(original.firstSignedCounter, true).toString(),
      experience: view.getBigInt64(original.experience, true).toString(),
    } : null;
    assert.deepEqual(header, fixture.expected, fixture.name);
    const inventory = header ? [view.getUint32(original.inventory, true),
      view.getUint32(original.inventory + 4, true)] : null;
    if (header) assert.deepEqual(inventory, fixture.inventory, fixture.name);
    observations.push({
      name: fixture.name,
      inputBytes: fixture.bytes.length,
      inputSha256: sha256(fixture.bytes),
      headerWireHex: fixture.bytes.subarray(0, fixture.headerBoundary).toString('hex'),
      headerBoundary: fixture.headerBoundary,
      nativeFinalCursor: view.getUint32(reader + 8, true),
      nativeFinalBitCursor: view.getUint32(reader + 12, true),
      header,
      firstInventoryCounters: inventory,
    });
    exports.Pf(reader);
    exports.Pf(input);
  }
  return {
    schema: 'world.client-home-profile-header-observation/1',
    build: BUILD,
    originalSha256: sha256(wasm),
    jsSha256: sha256(js),
    transformation: patched.transformation,
    declaredHostImports: { 'a.Ka': 'original complete-memory copyWithin' },
    hostCalls: Object.fromEntries(hostCalls),
    boundary: 'after two ZigZag signed i64 fields, before 1190 inventory counters',
    caseCount: observations.length,
    observations,
    limits: [
      'Isolated original f2545 execution, not browser startup or server authorization.',
      'The original finishes its full profile reader; headerBoundary is the recovered stopping boundary.',
      'Only the first two inventory counters are observed to corroborate that boundary.',
      'No codec, encryption, profile readiness, or complete account-data claim is made.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 || (args.length === 2 && args[0] === '--out' && args[1]),
    'Usage: node tools/client/recovery/home-profile-header-probe.mjs [--out report.json]');
  const text = `${JSON.stringify(await probeHomeProfileHeader(), null, 2)}\n`;
  if (args.length) {
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, text);
    console.log(output);
  } else {
    process.stdout.write(text);
  }
}
