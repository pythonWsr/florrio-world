import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { settingsProfileCases } from './settings-profile-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const original = {
  settings: 6244116, initialized: 6245084, account: 5662544, profileReady: 5662554,
};

export const snapshotBooleanFields = [
  ['auto_activate_bonus', 0], ['equip_drops', 908],
  ['track_achievements_automatically', 924], ['auto_join_squads', 926],
  ['show_damage_numbers', 928], ['receive_squad_invites', 930],
  ['inventory_stack', 932], ['anonymize_scoreboard_names', 934],
  ['hide_other_petals', 936], ['fixed_joystick', 938], ['screen_shake', 940],
  ['local_chat', 942], ['whispers', 944], ['invert_attack', 946],
  ['invert_defend', 948], ['auto_save_loadout', 950], ['live_icons', 952],
  ['auto_search_petals', 954], ['movement_helper', 956],
  ['keyboard_movement', 958], ['touch_controls', 960], ['squad_chat', 962],
  ['guild_chat', 964],
].map(([name, offset]) => ({ name, offset }));

const booleanTags = [1, 3, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17,
  18, 19, 20, 21, 22, 23, 24, 25];

export function snapshotUnsigned(value) {
  const bytes = [];
  do {
    const byte = value & 127;
    value >>>= 7;
    bytes.push(byte | (value ? 128 : 0));
  } while (value);
  return Buffer.from(bytes);
}

function floatBits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(value >>> 0);
  return bytes;
}

function descriptor(type, rarity = 0) {
  return Buffer.concat([snapshotUnsigned(type), ...(type ? [Buffer.from([rarity])] : [])]);
}

function loadouts(petal = () => [0, 0], zoom = () => 0x3f800000) {
  return Buffer.concat(Array.from({ length: 20 }, (_, loadout) => Buffer.concat([
    ...Array.from({ length: 20 }, (_, slot) => descriptor(...petal(loadout, slot))),
    floatBits(zoom(loadout)),
  ])));
}

export function orderedSettingsSnapshot(overrides = new Map(), boolean = 0) {
  return Buffer.concat(Array.from({ length: 25 }, (_, index) => {
    const tag = index + 1;
    const value = overrides.get(tag) ?? (tag === 2 || tag === 4
      ? Buffer.alloc(0) : Buffer.from([boolean]));
    return Buffer.concat([snapshotUnsigned(value.length), value]);
  }));
}

const normalLoadouts = () => loadouts(
  (loadout, slot) => [1 + (loadout * 20 + slot) % 118, (loadout * 20 + slot) % 10],
  loadout => 0x3f000000 + loadout * 0x80000);

export function settingsSnapshotCases() {
  const cases = settingsProfileCases().map(item => ({ ...item }));
  const add = (name, bytes, cursor = 0, bit = 0) => cases.push({ name, bytes, cursor, bit });
  const complete = orderedSettingsSnapshot(new Map([
    [2, normalLoadouts()], [4, Buffer.concat([Buffer.from([1]), snapshotUnsigned(141)])],
  ]), 1);
  add('complete-distinct-loadouts', complete);
  add('all-twenty-three-booleans-on', orderedSettingsSnapshot(new Map(), 255));
  for (const tag of booleanTags) {
    add(`boolean-field-${tag}`, orderedSettingsSnapshot(new Map([[tag, Buffer.from([1])]])));
  }
  for (let length = 0; length <= complete.length; ++length) {
    add(`complete-prefix-${length}`, complete.subarray(0, length));
  }
  for (const bits of [
    0, 0x80000000, 1, 0x007fffff, 0x80000001, 0x807fffff,
    0x00800000, 0x80800000, 0x3f800000, 0xbf800000, 0x7f7fffff, 0xff7fffff,
    0x7f800000, 0xff800000, 0x7fc01234, 0xffc01234,
  ]) {
    add(`zoom-bits-${bits.toString(16)}`,
      orderedSettingsSnapshot(new Map([[2, loadouts(() => [0, 0], () => bits)]])));
  }
  for (const [type, rarity] of [
    [0, 0], [1, 0], [118, 9], [119, 0], [255, 9], [256, 5], [257, 2],
    [1, 10], [118, 255], [0xffffffff, 3],
  ]) {
    add(`descriptor-${type}-${rarity}`,
      orderedSettingsSnapshot(new Map([[2, loadouts(() => [type, rarity])]])));
  }
  for (const hex of [
    '', '00', '02', '01', '0300', '01ffffffff0f', '0180',
    '01ffffffff7f', '01ffffffff80', '0101aabb', '01ffffff',
  ]) {
    add(`tracked-achievement-${hex || 'empty'}`,
      orderedSettingsSnapshot(new Map([[4, Buffer.from(hex, 'hex')]])));
  }
  add('nested-declared-length-exceeds-packet', Buffer.from([1, 1, 0xff, 0xff, 0xff, 0xff, 15, 1]));
  add('trailing-complete-fields', Buffer.concat([complete, Buffer.from([0xaa, 0xbb])]));
  add('complete-aligned-cursor', Buffer.concat([Buffer.from([0xaa, 0xbb]), complete]), 2);
  add('complete-packed-alignment', Buffer.concat([Buffer.from([0xaa]), complete]), 0, 7);
  return cases;
}

export function settingsSnapshotReconciliationCases() {
  const complete = normalLoadouts();
  const base = orderedSettingsSnapshot(new Map([
    [2, complete], [4, Buffer.from([1, 141, 1])],
  ]), 1);
  const cases = [];
  const add = (name, incoming, initialized = true, edits = {}) =>
    cases.push({ name, current: base, incoming, initialized, edits });
  add('first-install-complete', base, false);
  add('first-install-empty', Buffer.alloc(0), false);
  add('equal-complete', base);
  add('conflict-retains-complete-current', Buffer.from([1, 0]));
  add('equal-noncanonical-low-bits', orderedSettingsSnapshot(new Map([
    [2, complete], [4, Buffer.from([3, 141, 1, 0xaa])],
  ]), 255));
  for (const tag of booleanTags) {
    add(`conflict-boolean-${tag}`, orderedSettingsSnapshot(new Map([
      [2, complete], [4, Buffer.from([1, 141, 1])], [tag, Buffer.from([0])],
    ]), 1));
  }
  for (let loadout = 0; loadout < 20; ++loadout) {
    for (let slot = 0; slot < 20; ++slot) {
      const at = loadout * 20 + slot;
      for (const part of ['type', 'rarity']) {
        const changed = loadouts((row, column) => {
          const index = row * 20 + column;
          return [
            1 + (index + (index === at && part === 'type' ? 1 : 0)) % 118,
            (index + (index === at && part === 'rarity' ? 1 : 0)) % 10,
          ];
        }, row => 0x3f000000 + row * 0x80000);
        add(`conflict-loadout-${loadout}-petal-${slot}-${part}`,
          orderedSettingsSnapshot(new Map([[2, changed], [4, Buffer.from([1, 141, 1])]]), 1));
      }
    }
    add(`conflict-loadout-${loadout}-zoom`, base, true, {
      zooms: [[loadout, 0x40000000]],
    });
  }
  add('conflict-achievement-presence',
    orderedSettingsSnapshot(new Map([[2, complete], [4, Buffer.from([0])]]), 1));
  add('conflict-achievement-value',
    orderedSettingsSnapshot(new Map([[2, complete], [4, Buffer.from([1, 140, 1])]]), 1));
  const zeroZoom = orderedSettingsSnapshot(new Map([
    [2, loadouts((row, column) => [1 + (row * 20 + column) % 118, (row * 20 + column) % 10],
      row => row ? 0x3f000000 + row * 0x80000 : 0)],
    [4, Buffer.from([1, 141, 1])],
  ]), 1);
  add('equal-zoom-signed-zero-retains-current-bits', zeroZoom, true, { zooms: [[0, 0x80000000]] });
  add('conflict-zoom-nan-preserves-current-payload', base, true, { zooms: [[0, 0x7fc01234]] });
  add('writer-zoom-infinity-preserves-current-bits', base, true, { zooms: [[19, 0xff800000]] });
  add('writer-empty-descriptors-omit-inactive-rarity', Buffer.from([1, 0]), true, {
    allPetals: [0, 255],
  });
  add('writer-complete-uint8-descriptor-domain', Buffer.from([1, 0]), true, {
    allPetals: [255, 255], trackedAchievement: 0xffffffff,
  });
  return cases;
}

function projection(heap, pointer) {
  const bytes = [];
  for (const field of snapshotBooleanFields) bytes.push(heap[pointer + field.offset]);
  for (let loadout = 0; loadout < 20; ++loadout) {
    const at = pointer + 4 + loadout * 44;
    bytes.push(...heap.subarray(at, at + 44));
  }
  const present = heap[pointer + 916];
  bytes.push(present, ...(present ? heap.subarray(pointer + 912, pointer + 916) : [0, 0, 0, 0]));
  return Buffer.from(bytes).toString('hex');
}

export async function probeSettingsSnapshot() {
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const changed = addFunctionExports(wasm, { observe_settings: 1281, observe_dispatch: 2418 });
  const module = await WebAssembly.compile(changed.bytes);
  const imports = {};
  let exports;
  let memcpyCalls = 0;
  for (const item of WebAssembly.Module.imports(module)) {
    assert.equal(item.kind, 'function');
    imports[item.module] ??= {};
    imports[item.module][item.name] = (...args) => {
      if (item.module === 'a' && item.name === 'Ka') {
        ++memcpyCalls;
        new Uint8Array(exports.Nf.buffer).copyWithin(args[0], args[1], args[1] + args[2]);
        return 0;
      }
      throw new Error(`Undeclared original import ${item.module}.${item.name}`);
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
  const source = allocate(8192), reader = allocate(16);
  const owner = allocate(65536), renderer = allocate(65536), queue = allocate(2048);
  view.setUint32(owner + 1388, renderer, true);
  view.setUint32(renderer, queue, true);
  const prepareReader = (bytes, cursor = 0, bit = 0) => {
    assert(bytes.length <= 8192);
    heap.fill(0, source, source + 8192);
    heap.set(bytes, source);
    view.setUint32(reader, source, true);
    view.setUint32(reader + 4, bytes.length, true);
    view.setUint32(reader + 8, cursor, true);
    view.setUint32(reader + 12, bit, true);
  };
  const decode = (bytes, cursor = 0, bit = 0) => {
    prepareReader(bytes, cursor, bit);
    exports.observe_settings(original.settings, reader);
  };
  const edit = edits => {
    if (edits.allPetals) {
      for (let row = 0; row < 20; ++row) for (let slot = 0; slot < 20; ++slot) {
        heap.set(edits.allPetals, original.settings + 4 + row * 44 + slot * 2);
      }
    }
    for (const [row, bits] of edits.zooms ?? []) {
      view.setUint32(original.settings + 44 + row * 44, bits, true);
    }
    if (Object.hasOwn(edits, 'trackedAchievement')) {
      heap[original.settings + 916] = 1;
      view.setUint32(original.settings + 912, edits.trackedAchievement, true);
    }
  };
  const dispatch = payload => {
    prepareReader(Buffer.concat([Buffer.from([90]), snapshotUnsigned(payload.length), payload]));
    exports.observe_dispatch(owner, reader, 0);
    assert.equal(view.getUint32(reader + 8, true),
      1 + snapshotUnsigned(payload.length).length + payload.length);
    assert.equal(view.getUint32(reader + 12, true), 0);
    const count = view.getUint32(queue + 1408, true);
    assert(count <= 1);
    if (!count) return '';
    const entries = view.getUint32(queue + 1416, true);
    const command = view.getUint32(entries + 8, true);
    const length = view.getUint32(command + 16, true);
    const data = view.getUint32(command + 24, true);
    assert(length <= 1338 && data + length <= heap.length);
    const result = Buffer.from(heap.subarray(data, data + length)).toString('hex');
    exports.Pf(data);
    exports.Pf(command);
    exports.Pf(entries);
    heap.fill(0, queue, queue + 2048);
    return result;
  };
  const parsed = [];
  for (const item of settingsSnapshotCases()) {
    decode(item.bytes, item.cursor, item.bit);
    const value = projection(heap, original.settings);
    const finalCursor = view.getUint32(reader + 8, true);
    const finalBit = view.getUint32(reader + 12, true);
    heap[original.initialized] = 1;
    const commandHex = dispatch(Buffer.from([1, heap[original.settings] ? 0 : 1]));
    assert(commandHex, item.name);
    assert.equal(projection(heap, original.settings), value, item.name);
    assert.equal(heap[original.account], 0);
    assert.equal(heap[original.profileReady], 0);
    parsed.push({ name: item.name, inputHex: item.bytes.toString('hex'),
      cursor: item.cursor, bit: item.bit, projectionHex: value, commandHex, finalCursor, finalBit });
  }
  const reconciled = [];
  for (const item of settingsSnapshotReconciliationCases()) {
    decode(item.current);
    edit(item.edits);
    heap[original.initialized] = item.initialized ? 1 : 0;
    const commandHex = dispatch(item.incoming);
    assert.equal(heap[original.initialized], 1, item.name);
    assert.equal(heap[original.account], 0, item.name);
    assert.equal(heap[original.profileReady], 0, item.name);
    reconciled.push({ name: item.name, resolution: !item.initialized ? 'installed'
      : commandHex ? 'reply_current' : 'unchanged', initialized: true,
    projectionHex: projection(heap, original.settings), commandHex });
  }
  for (const pointer of [queue, renderer, owner, reader, source]) exports.Pf(pointer);
  return { schema: 'client.settings-snapshot-original/1', build: BUILD,
    originalSha256: ORIGINAL_SHA, transformation: changed.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    functions: { decoder: 1281, commandDispatcher: 2418 }, snapshotBooleanFields,
    parsed, reconciled, hostCalls: { memcpy: memcpyCalls, undeclared: 0 },
    scope: 'Complete ordered settings values, cursor boundaries, original complete command-90 '
      + 'conflict bytes, initialization and equality. Test-only raw edits exercise signed zero, '
      + 'NaN payload retention and the writer uint8 domain. Rendering, persistent storage and '
      + 'the natural authenticated browser workflow are not accepted.' };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  process.stdout.write(`${JSON.stringify(await probeSettingsSnapshot(), null, 2)}\n`);
}
