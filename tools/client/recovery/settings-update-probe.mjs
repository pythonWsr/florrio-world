import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import {
  orderedSettingsSnapshot, snapshotBooleanFields, snapshotUnsigned,
} from './settings-snapshot-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const original = {
  current: 6244116, initialized: 6245084, profileSettings: 5661344,
  account: 5662544, profileReady: 5662554,
};
const booleanTags = [1, 3, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17,
  18, 19, 20, 21, 22, 23, 24, 25];
const modifiedOffsets = [1, 884, 909, 920,
  ...snapshotBooleanFields.slice(2).map(field => field.offset + 1)];
const byte = value => Buffer.from([value]);
const field = bytes => Buffer.concat([snapshotUnsigned(bytes.length), bytes]);
const floatBits = bits => {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(bits >>> 0);
  return bytes;
};
const loadout = (type = 1, rarity = 0, zoom = 0x3f800000) =>
  Buffer.concat([Buffer.concat(Array.from({ length: 20 }, () =>
    Buffer.concat([snapshotUnsigned(type), ...(type ? [byte(rarity)] : [])]))),
  floatBits(zoom)]);
const currentLoadouts = Buffer.concat(Array.from({ length: 20 }, (_, index) =>
  loadout(index + 1, index % 10, 0x3f000000 + index * 0x80000)));
export const settingsUpdateCurrent = orderedSettingsSnapshot(new Map([
  [2, currentLoadouts], [4, Buffer.from([1, 141, 1])],
]), 1);

export function sparseSettingsFields(entries, terminate = true) {
  let previous = 0;
  return Buffer.concat([...entries.flatMap(([tag, bytes]) => {
    const delta = (tag - previous) >>> 0;
    previous = tag;
    return [snapshotUnsigned((delta ^ 1) >>> 0), ...(bytes === null ? [] : [field(bytes)])];
  }), ...(terminate ? [byte(1)] : [])]);
}

export function settingsUpdateCases() {
  const cases = [];
  const add = (name, bytes, initialized = true, cursor = 0, bit = 0) =>
    cases.push({ name, bytes, initialized, cursor, bit });
  for (const tag of booleanTags) {
    for (const value of [0, 1, 2, 3, 254, 255]) {
      add(`boolean-${tag}-${value}`, sparseSettingsFields([[tag, byte(value)]]));
    }
    for (const bytes of [Buffer.alloc(0), Buffer.from([0, 1]), Buffer.from([255, 0, 7])]) {
      add(`boolean-${tag}-bytes-${bytes.toString('hex') || 'empty'}`,
        sparseSettingsFields([[tag, bytes]]));
    }
    add(`boolean-${tag}-missing-length`,
      sparseSettingsFields([[tag, null]], false));
    add(`boolean-${tag}-oversized-field`,
      Buffer.concat([snapshotUnsigned(tag ^ 1), snapshotUnsigned(0xffffffff), byte(255)]));
  }
  for (let index = 1; index <= 20; ++index) {
    const entries = Buffer.concat([snapshotUnsigned(index ^ 1), loadout(118, 9, 0xc0200000), byte(1)]);
    add(`loadout-${index}`, sparseSettingsFields([[2, entries]]));
    for (let length = 0; length <= 44; ++length) {
      const entry = Buffer.concat([snapshotUnsigned(index ^ 1),
        loadout(1, 0, 0x3fc00000).subarray(0, length)]);
      add(`loadout-${index}-short-${length}`, sparseSettingsFields([[2, entry]]));
    }
  }
  for (const bits of [0, 0x80000000, 1, 0x807fffff, 0x00800000,
    0x80800000, 0x7f7fffff, 0xff7fffff, 0x7f800000, 0xff800000, 0x7fc01234]) {
    add(`loadout-zoom-${bits.toString(16)}`, sparseSettingsFields([[2,
      Buffer.concat([byte(0), loadout(0, 0, bits), byte(1)])]]));
  }
  for (const [type, rarity] of [[0, 255], [118, 9], [119, 0], [1, 10],
    [255, 255], [256, 5], [257, 2], [0xffffffff, 3]]) {
    add(`loadout-descriptor-${type}-${rarity}`, sparseSettingsFields([[2,
      Buffer.concat([byte(0), loadout(type, rarity), byte(1)])]]));
  }
  for (const bytes of [
    Buffer.alloc(0), byte(1), byte(0), byte(127), Buffer.from([20, 1, 0, 1]),
    Buffer.concat([snapshotUnsigned(0xffffffff), byte(2), loadout(2, 1)]),
    Buffer.concat([snapshotUnsigned(21 ^ 1), snapshotUnsigned((0xffffffeb ^ 1) >>> 0),
      byte(0), loadout(3, 2)]),
  ]) {
    add(`loadout-list-${bytes.toString('hex') || 'empty'}`, sparseSettingsFields([[2, bytes]]));
  }
  for (const hex of ['', '00', '02', '01', '0300', '01ffffffff0f',
    '0180', '01ffffffff7f', '01ffffffff80', '0101aabb', '01ffffff']) {
    add(`tracked-achievement-${hex || 'empty'}`,
      sparseSettingsFields([[4, Buffer.from(hex, 'hex')]]));
  }
  const all = sparseSettingsFields(Array.from({ length: 25 }, (_, index) => {
    const tag = index + 1;
    return [tag, tag === 2
      ? Buffer.concat(Array.from({ length: 20 }, () =>
        Buffer.concat([byte(0), loadout(84, 9, 0x40000000)])))
      : tag === 4 ? Buffer.from([1, 0xff, 0xff, 0xff, 0xff, 15]) : byte(tag & 1)];
  }));
  add('all-fields', all);
  for (let length = 0; length <= all.length; ++length) {
    add(`all-fields-prefix-${length}`, all.subarray(0, length));
  }
  add('all-fields-offset', Buffer.concat([Buffer.from([0xaa, 0xbb]), all]), true, 2);
  add('all-fields-packed-alignment', Buffer.concat([byte(0xaa), all]), true, 0, 7);
  for (const tag of [0, 26, 127, 128, 0x7fffffff, 0x80000000, 0xfffffffe, 0xffffffff]) {
    add(`unknown-${tag}`, sparseSettingsFields([[tag, null]], false));
    add(`unknown-${tag}-then-known-wrap`, sparseSettingsFields([
      [tag, null], [7, byte(0)],
    ]));
  }
  add('unknown-does-not-skip-length', Buffer.from([27, 1, 0, 1]));
  add('duplicate-with-explicit-wrap', sparseSettingsFields([
    [7, byte(0)], [0, null], [7, byte(1)],
  ]));
  for (const hex of ['', '01', '00', '80', '8180', 'ffffffff0f', 'ffffffff7f',
    'ffffffff80', '0080', '0000', '000101', '800101']) {
    add(`raw-${hex || 'empty'}`, Buffer.from(hex, 'hex'));
  }
  add('uninitialized-rejects-all-fields', all, false);
  add('uninitialized-rejects-empty', Buffer.alloc(0), false);
  return cases;
}

function projection(heap, pointer) {
  const bytes = snapshotBooleanFields.map(field => heap[pointer + field.offset]);
  for (let index = 0; index < 20; ++index) {
    bytes.push(...heap.subarray(pointer + 4 + index * 44, pointer + 48 + index * 44));
  }
  const present = heap[pointer + 916];
  bytes.push(present, ...(present ? heap.subarray(pointer + 912, pointer + 916) : [0, 0, 0, 0]));
  return Buffer.from(bytes).toString('hex');
}

export async function probeSettingsUpdate() {
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = addFunctionExports(wasm, {
    observe_settings: 1281, observe_dispatch: 2418, observe_home_profile: 2545,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const imports = {}, calls = new Map(), diagnostics = [];
  let exports;
  for (const item of WebAssembly.Module.imports(module)) {
    assert.equal(item.kind, 'function');
    imports[item.module] ??= {};
    imports[item.module][item.name] = (...args) => {
      const name = `${item.module}.${item.name}`;
      calls.set(name, (calls.get(name) ?? 0) + 1);
      if (name === 'a.La') {
        const heap = new Uint8Array(exports.Nf.buffer), view = new DataView(heap.buffer);
        const [descriptor, vectors, count, written] = args;
        assert.equal(descriptor, 2);
        let length = 0;
        const chunks = [];
        for (let index = 0; index < count; ++index) {
          const pointer = view.getUint32(vectors + index * 8, true);
          const size = view.getUint32(vectors + index * 8 + 4, true);
          assert(pointer + size <= heap.length);
          chunks.push(Buffer.from(heap.subarray(pointer, pointer + size)));
          length += size;
        }
        view.setUint32(written, length, true);
        diagnostics.push(Buffer.concat(chunks).toString('utf8'));
        return 0;
      }
      assert.equal(name, 'a.Ka', `Undeclared settings-update import ${name}`);
      new Uint8Array(exports.Nf.buffer).copyWithin(args[0], args[1], args[1] + args[2]);
      return 0;
    };
  }
  ({ exports } = await WebAssembly.instantiate(module, imports));
  const heap = new Uint8Array(exports.Nf.buffer), view = new DataView(heap.buffer);
  const allocate = size => {
    const pointer = exports.Qf(size);
    assert(pointer > 0 && pointer + size <= heap.length);
    heap.fill(0, pointer, pointer + size);
    return pointer;
  };
  const source = allocate(8192), reader = allocate(16), owner = allocate(65536);
  const prepareReader = (bytes, cursor = 0, bit = 0) => {
    assert(bytes.length <= 8192);
    heap.fill(0, source, source + 8192);
    heap.set(bytes, source);
    view.setUint32(reader, source, true);
    view.setUint32(reader + 4, bytes.length, true);
    view.setUint32(reader + 8, cursor, true);
    view.setUint32(reader + 12, bit, true);
  };
  const reset = initialized => {
    prepareReader(settingsUpdateCurrent);
    exports.observe_settings(original.current, reader);
    heap[original.initialized] = Number(initialized);
    for (const offset of modifiedOffsets) heap[original.current + offset] = 1;
    heap.fill(1, original.current + 885, original.current + 905);
  };
  const modifications = () => ({
    fields: modifiedOffsets.map(offset => Number(!heap[original.current + offset])),
    loadouts: Array.from({ length: 20 }, (_, index) =>
      Number(!heap[original.current + 885 + index])),
  });
  const updated = [];
  for (const item of settingsUpdateCases()) {
    reset(item.initialized);
    const envelope = Buffer.concat([byte(43),
      field(item.bytes.subarray(item.cursor + (item.bit ? 1 : 0)))]);
    prepareReader(envelope);
    exports.observe_dispatch(owner, reader, 0);
    assert.equal(view.getUint32(reader + 8, true), envelope.length, item.name);
    assert.equal(view.getUint32(reader + 12, true), 0, item.name);
    assert.equal(heap[original.initialized], Number(item.initialized), item.name);
    assert.equal(heap[original.account], 0, item.name);
    assert.equal(heap[original.profileReady], 0, item.name);
    updated.push({ name: item.name, initialized: item.initialized,
      projectionHex: projection(heap, original.current), ...modifications() });
  }
  const profileOwned = [];
  for (const initialized of [false, true]) for (const incoming of [
    Buffer.alloc(0), orderedSettingsSnapshot(new Map(), 0), settingsUpdateCurrent,
  ]) {
    reset(initialized);
    const before = Buffer.from(heap.subarray(original.current, original.current + 969));
    const fixed = Buffer.concat([
      Buffer.from([12, 104, 0, 112, 0, 110, 0, 2, 0, 0]),
      Buffer.alloc(1190 + 142 + 3),
    ]);
    const input = Buffer.concat([fixed, sparseSettingsFields([[15, incoming]])]);
    prepareReader(input);
    exports.observe_home_profile(reader);
    assert.equal(view.getUint32(reader + 8, true), input.length);
    assert.deepEqual(Buffer.from(heap.subarray(original.current, original.current + 969)), before);
    prepareReader(incoming);
    const expected = allocate(968);
    exports.observe_settings(expected, reader);
    assert.equal(projection(heap, original.profileSettings), projection(heap, expected));
    exports.Pf(expected);
    profileOwned.push({ initialized, incomingSha256: sha256(incoming),
      currentUnchanged: true, profileProjectionHex: projection(heap, original.profileSettings) });
  }
  for (const pointer of [owner, reader, source]) exports.Pf(pointer);
  return {
    schema: 'client.settings-update-original/1', build: BUILD,
    originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    casesSha256: sha256(Buffer.from(JSON.stringify(settingsUpdateCases()))),
    hostCalls: Object.fromEntries(calls), diagnostics, updated, profileOwned,
    scope: 'Settings command-43 current values and dirty acknowledgments, plus profile tag-15 '
      + 'ownership. UI, persistence, replay dispatch and authenticated browser behavior excluded.',
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  process.stdout.write(`${JSON.stringify(await probeSettingsUpdate(), null, 2)}\n`);
}
