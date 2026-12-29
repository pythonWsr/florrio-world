import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { openOriginal } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';

const fields = [
  { tag: 3, name: 'equip_drops', originalOffset: 908 },
  { tag: 6, name: 'auto_join_squads', originalOffset: 926 },
  { tag: 7, name: 'show_damage_numbers', originalOffset: 928 },
  { tag: 8, name: 'receive_squad_invites', originalOffset: 930 },
  { tag: 11, name: 'hide_other_petals', originalOffset: 936 },
  { tag: 12, name: 'fixed_joystick', originalOffset: 938 },
  { tag: 13, name: 'screen_shake', originalOffset: 940 },
  { tag: 16, name: 'invert_attack', originalOffset: 946 },
  { tag: 17, name: 'invert_defend', originalOffset: 948 },
  { tag: 18, name: 'auto_save_loadout', originalOffset: 950 },
  { tag: 19, name: 'live_icons', originalOffset: 952 },
  { tag: 20, name: 'auto_search_petals', originalOffset: 954 },
  { tag: 21, name: 'movement_helper', originalOffset: 956 },
  { tag: 22, name: 'keyboard_movement', originalOffset: 958 },
  { tag: 23, name: 'touch_controls', originalOffset: 960 },
];

function unsigned(value) {
  const bytes = [];
  do {
    const byte = value & 127;
    value >>>= 7;
    bytes.push(byte | (value ? 128 : 0));
  } while (value);
  return Buffer.from(bytes);
}

function snapshot(overrides = new Map(), fieldLength = 1) {
  return Buffer.concat(Array.from({ length: 25 }, (_, index) => {
    const tag = index + 1;
    const payload = overrides.get(tag) ??
      (tag === 2 || tag === 4 ? Buffer.alloc(0) : Buffer.alloc(fieldLength));
    return Buffer.concat([unsigned(payload.length), payload]);
  }));
}

export function settingsProfileCases() {
  const cases = [];
  const add = (name, bytes, cursor = 0, bit = 0) =>
    cases.push({ name, bytes, cursor, bit });
  add('empty', Buffer.alloc(0));
  const empty = snapshot(new Map(), 0);
  const zeros = snapshot();
  const ones = snapshot(new Map(fields.map(({ tag }) => [tag, Buffer.from([0xff])])));
  add('zero-length-fields', empty);
  add('zero-booleans', zeros);
  add('all-checkboxes-enabled', ones);
  for (const value of [2, 3, 254, 255]) {
    add(`low-bit-${value}`,
      snapshot(new Map(fields.map(({ tag }) => [tag, Buffer.from([value, 0xa5, 0x5a])]))));
  }
  for (const { tag, name } of fields) {
    add(`single-${name}`, snapshot(new Map([[tag, Buffer.from([1])]])));
  }
  for (let length = 0; length <= ones.length; ++length) {
    add(`prefix-${length}`, ones.subarray(0, length));
  }
  add('opaque-nested-fields',
    snapshot(new Map([[2, Buffer.alloc(128, 0xff)], [4, Buffer.from([1, 0x80, 1])]])));
  add('trailing-bytes', Buffer.concat([ones, Buffer.from([0xee, 0xab])]));
  add('aligned-nonzero-cursor', Buffer.concat([Buffer.from([0xee, 0xab]), ones]), 2);
  add('packed-alignment', Buffer.concat([Buffer.from([0xee]), ones]), 0, 3);
  add('overlong-first-length', Buffer.from([0xff, 0xff, 0xff, 0xff, 0x0f, 1]));
  add('partial-first-length', Buffer.from([0x80]));
  add('partial-second-length', Buffer.from([0, 0x80]));
  return cases;
}

export async function probeSettingsProfile() {
  const original = await openOriginal({ observe_settings_profile: 1281 });
  const exports = original.instance.exports;
  const heap = new Uint8Array(exports.Nf.buffer);
  const view = new DataView(heap.buffer);
  const allocate = size => {
    const pointer = exports.Qf(size);
    assert(pointer > 0 && pointer + size <= heap.length);
    heap.fill(0, pointer, pointer + size);
    return pointer;
  };
  const output = allocate(1024), reader = allocate(16), input = allocate(4096);
  const observations = [];
  for (const item of settingsProfileCases()) {
    assert(item.bytes.length <= 4096);
    heap.fill(0xa5, output, output + 1024);
    heap.fill(0, input, input + 4096);
    heap.set(item.bytes, input);
    view.setUint32(reader, input, true);
    view.setUint32(reader + 4, item.bytes.length, true);
    view.setUint32(reader + 8, item.cursor, true);
    view.setUint32(reader + 12, item.bit, true);
    exports.observe_settings_profile(output, reader);
    assert(heap.subarray(output + 967, output + 1024).every(value => value === 0xa5),
      `Original settings constructor exceeded its observed output extent: ${item.name}`);
    observations.push({
      name: item.name, inputHex: item.bytes.toString('hex'), cursor: item.cursor, bit: item.bit,
      values: fields.map(field => heap[output + field.originalOffset]).join(''),
      finalCursor: view.getUint32(reader + 8, true),
      finalBit: view.getUint32(reader + 12, true),
    });
  }
  exports.Pf(input); exports.Pf(reader); exports.Pf(output);
  assert.deepEqual(original.hostCalls, []);
  return {
    schema: 'client.settings-profile-original/1', build: BUILD,
    originalSha256: ORIGINAL_SHA, function: 1281,
    transformation: original.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    fields, observations, hostCalls: original.hostCalls,
    limitation: 'Only the fifteen recovered checkbox values and reader boundary are accepted. '
      + 'Nested saved-loadout values, other booleans, storage, rendering and the natural account workflow are not accepted.',
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const result = await probeSettingsProfile();
  process.stdout.write(`${JSON.stringify(result, null, 2)}\n`);
}
