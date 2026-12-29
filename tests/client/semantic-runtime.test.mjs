import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { after, before, test } from 'node:test';

import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { openCandidate, experienceState } from '../../tools/client/recovery/candidate-runner.mjs';
import { decodeCanvasCommands } from '../../tools/client/recovery/canvas-commands.mjs';

let directory;
const candidates = {};

before(async () => {
  directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-client-semantic-'));
  for (const config of ['diagnostic', 'release']) {
    const out = process.env[`CLIENT_${config.toUpperCase()}_DIRECTORY`] ??
      path.join(directory, config);
    if (!process.env[`CLIENT_${config.toUpperCase()}_DIRECTORY`]) {
      await buildCandidate({ config, out });
    }
    candidates[config] = await openCandidate(out);
  }
});

after(async () => {
  if (directory) await fs.rm(directory, { recursive: true, force: true });
});

function readBytes(exports, pointer, length) {
  return Buffer.from(new Uint8Array(exports.Nf.buffer, pointer, length));
}

function writeUtf8(exports, pointer, value) {
  new Uint8Array(exports.Nf.buffer, pointer, value.length).set(Buffer.from(value));
}

function leb(value) {
  const bytes = [];
  do {
    const part = value & 0x7f;
    value >>>= 7;
    bytes.push(part | (value ? 0x80 : 0));
  } while (value);
  return Buffer.from(bytes);
}

function installPacket(exports, bytes) {
  const data = exports.Qf(bytes.length);
  const reader = exports.Qf(16);
  const heap = new Uint8Array(exports.Nf.buffer);
  heap.set(bytes, data);
  const view = new DataView(heap.buffer);
  view.setUint32(reader, data, true);
  view.setUint32(reader + 4, bytes.length, true);
  view.setUint32(reader + 8, 0, true);
  view.setUint32(reader + 12, 0, true);
  return { data, reader, view };
}

test('candidate manifests expose only the approved host boundary and semantic ABI', () => {
  for (const [config, candidate] of Object.entries(candidates)) {
    const imports = candidate.manifest.imports;
    assert.deepEqual(imports.filter(entry => entry.module !== 'wasi_snapshot_preview1'),
      config === 'diagnostic' ? [{ module: 'a', name: 'Ha', kind: 'function' }] : []);
    assert.deepEqual(imports.filter(entry => entry.module === 'wasi_snapshot_preview1')
      .map(entry => entry.name).sort(),
    (config === 'diagnostic'
      ? ['fd_close', 'fd_write', 'fd_seek', 'environ_sizes_get', 'environ_get']
      : ['fd_close', 'environ_sizes_get', 'environ_get']).sort());
    assert(imports.every(entry => entry.kind === 'function'));
    assert.deepEqual(candidate.manifest.abi.runtimeImports, {
      wasi: 'preview1', environment: 'empty', preopenedDirectories: [],
    });
    assert.equal(candidate.manifest.originalWasmRequired, false);
    assert.equal(candidate.manifest.maturity, 'subsystem-only');
    for (const name of [
      'experience_update', 'experience_state',
      'level_growth', 'level_base_health', 'level_body_damage',
      'level_health_with_talent',
      'tutorial_reset', 'tutorial_restore', 'tutorial_stage', 'tutorial_active',
      'tutorial_skip_completed', 'tutorial_advance_requested',
      'tutorial_request_advance', 'tutorial_advance', 'tutorial_finish',
      'tutorial_saved_key_size', 'tutorial_saved_key_copy',
      'tutorial_storage_key_copy',
      'settings_reset', 'settings_flush', 'settings_queue_read',
      'canvas_reset', 'canvas_command_size', 'canvas_command_data',
      'canvas_save', 'canvas_restore', 'canvas_fill_text',
      'canvas_create_path', 'canvas_release_path',
      'decimal_parse_signed32',
      'player_frame_render',
      'world_state_reset', 'world_entity_install', 'world_entity_remove',
      'world_entity_contains', 'world_entity_count', 'world_entity_sparse',
      'world_entity_last_unknown_field', 'world_entity_last_packet_failed',
      'world_entity_last_packet_cursor', 'world_player_full',
      'world_player_sparse', 'world_player_byte', 'world_player_owner',
      'world_vitals_sparse', 'world_vitals_present', 'world_vitals_health',
      'world_vitals_shield', 'world_vitals_flags', 'world_vitals_health_flags',
      'world_vitals_mana',
      'world_vitals_last_unknown_field', 'world_vitals_last_packet_failed',
      'world_recharge_sparse', 'world_recharge_present', 'world_recharge_counter',
      'world_recharge_health', 'world_recharge_index',
      'world_recharge_last_unknown_field', 'world_recharge_last_packet_failed',
      'world_transform_sparse', 'world_transform_present', 'world_transform_x',
      'world_transform_y', 'world_transform_angle',
      'world_transform_last_unknown_field', 'world_transform_last_packet_failed',
      'world_web_attach', 'world_web_sparse', 'world_web_begin_update',
      'world_web_remove', 'world_web_present', 'world_web_value',
      'world_web_count', 'world_web_handle', 'world_web_render',
      'world_set_selection', 'world_set_collection', 'world_set_group',
      'world_set_current_map', 'world_current_map_ready', 'world_frame_count',
    ]) {
      assert(candidate.manifest.abi.subsystemExports.includes(name), `${config}/${name}`);
      assert.equal(typeof candidate.exports[name], 'function', `${config}/${name}`);
    }
  }
});

test('experience state is owned by the candidate and resets through the Emscripten ABI', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    e.Of();
    e.experience_update(0n);
    assert.deepEqual(experienceState(e), {
      totalExperience: '0',
      displayedLevel: 1,
      experienceRemainder: '0',
    });
    e.experience_update(15n);
    assert.deepEqual(experienceState(e), {
      totalExperience: '15',
      displayedLevel: 2,
      experienceRemainder: '0',
    });
    e.Of();
    assert.deepEqual(experienceState(e), {
      totalExperience: '0',
      displayedLevel: 1,
      experienceRemainder: '0',
    });
  }
});

test('level statistics are available through the typed Emscripten ABI', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    assert.equal(e.level_growth(0, 0), 1);
    assert.equal(e.level_growth(1, 0), 1);
    assert.equal(e.level_base_health(1, 0), 200);
    assert.equal(e.level_body_damage(1, 0), 25);
    assert.equal(e.level_health_with_talent(1, 0, 0), 200);
    assert.equal(e.level_base_health(0, 1), 200);
    assert.equal(e.level_growth(55, 0), e.level_growth(200, 0));
    assert.equal(e.level_base_health(55, 1), e.level_base_health(200, 1));
    assert(e.level_growth(2, 0) > 1);
    assert(e.level_growth(2, 1) > 1);
    assert(e.level_health_with_talent(2, 3, 0) > e.level_base_health(2, 0));
  }
});

test('tutorial persistence and achievement progression stay typed across the ABI', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    const view = new DataView(e.Nf.buffer);
    const key = e.Qf(16);
    const output = e.Qf(32);
    const writeKey = value => {
      const bytes = Buffer.from(value);
      new Uint8Array(e.Nf.buffer, key, bytes.length).set(bytes);
      return bytes.length;
    };
    const readOutput = length =>
      Buffer.from(new Uint8Array(e.Nf.buffer, output, length)).toString();

    e.tutorial_reset();
    assert.deepEqual(
      [e.tutorial_stage(), e.tutorial_active(), e.tutorial_skip_completed(),
        e.tutorial_advance_requested()],
      [0, 1, 0, 0]);
    assert.equal(e.tutorial_storage_key_copy(output, 64), 16);
    assert.equal(readOutput(16), 'florrio_tutorial');

    e.tutorial_restore(key, writeKey('ach0'), 1);
    assert.deepEqual(
      [e.tutorial_stage(), e.tutorial_active(), e.tutorial_skip_completed()],
      [2, 1, 0]);
    assert.equal(e.tutorial_saved_key_size(), 4);
    assert.equal(e.tutorial_saved_key_copy(output, 4), 4);
    assert.equal(readOutput(4), 'ach0');

    assert.equal(e.tutorial_advance(1, 100), 0);
    assert.equal(e.tutorial_advance_requested(), 0);
    e.tutorial_request_advance();
    assert.equal(e.tutorial_advance_requested(), 1);
    assert.equal(e.tutorial_advance(0, 0), 1);
    assert.deepEqual(
      [e.tutorial_stage(), e.tutorial_skip_completed(),
        e.tutorial_advance_requested()],
      [3, 0, 0]);

    e.tutorial_restore(key, writeKey('ach6'), 1);
    e.tutorial_request_advance();
    assert.equal(e.tutorial_advance(0, 0), 1);
    assert.deepEqual([e.tutorial_stage(), e.tutorial_skip_completed()], [8, 1]);
    assert.equal(e.tutorial_advance(1, 100), 1);
    assert.deepEqual([e.tutorial_stage(), e.tutorial_skip_completed()], [9, 1]);
    assert.equal(e.tutorial_advance(1, 100), 1);
    assert.deepEqual([e.tutorial_stage(), e.tutorial_skip_completed()], [10, 1]);
    assert.equal(e.tutorial_finish(0), 1);
    assert.deepEqual([e.tutorial_stage(), e.tutorial_active()], [10, 0]);
    assert.equal(e.tutorial_saved_key_copy(output, 8), 8);
    assert.equal(readOutput(8), 'complete');

    e.tutorial_restore(key, 0, 0);
    assert.deepEqual(
      [e.tutorial_stage(), e.tutorial_active(), e.tutorial_skip_completed()],
      [0, 1, 1]);
    e.tutorial_restore(key, writeKey('complete'), 1);
    assert.deepEqual(
      [e.tutorial_stage(), e.tutorial_active(), e.tutorial_skip_completed()],
      [0, 0, 0]);
    e.Pf(key);
    e.Pf(output);
  }
});

test('Of clears candidate-owned player render commands', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    const descriptor = e.Qf(8);
    const holder = e.Qf(4);
    const context = e.Qf(256);
    const scale = e.Qf(4);
    const transform = e.Qf(408);
    const rgb = e.Qf(4);
    const view = new DataView(e.Nf.buffer);
    const heap = new Uint8Array(e.Nf.buffer);
    for (const [pointer, size] of [[descriptor, 8], [holder, 4], [context, 256],
      [scale, 4], [transform, 408], [rgb, 4]]) heap.fill(0, pointer, pointer + size);
    view.setUint32(descriptor, holder, true);
    view.setUint32(descriptor + 4, scale, true);
    view.setUint32(holder, context, true);
    view.setUint32(context + 228, 77, true);
    view.setFloat32(scale, 1, true);
    view.setUint8(transform + 352, 1);
    view.setFloat64(transform + 360, 12.5, true);
    view.setFloat64(transform + 368, -4.25, true);
    heap.set([23, 127, 251], rgb);
    e.player_render_reset();
    e.player_byte_render(descriptor, transform, 9, rgb);
    assert(e.player_render_command_bytes() > 0);
    e.Of();
    assert.equal(e.player_render_command_bytes(), 0);
    for (const pointer of [descriptor, holder, context, scale, transform, rgb]) e.Pf(pointer);
  }
});

test('player-byte rendering resolves selected and parent transforms before commands', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    const heap = new Uint8Array(e.Nf.buffer);
    const view = new DataView(heap.buffer);
    const alloc = size => {
      const pointer = e.Qf(size);
      heap.fill(0, pointer, pointer + size);
      return pointer;
    };
    const descriptor = alloc(8);
    const holder = alloc(4);
    const context = alloc(256);
    const scaleHolder = alloc(4);
    const world = alloc(27300);
    const parentEntity = alloc(160);
    const parentTransform = alloc(408);
    const childEntity = alloc(160);
    const childTransform = alloc(408);
    const selection = alloc(16);
    const selectionValues = alloc(4);
    const rgb = alloc(4);

    view.setUint32(descriptor, holder, true);
    view.setUint32(descriptor + 4, scaleHolder, true);
    view.setUint32(holder, context, true);
    view.setUint32(context + 228, 0x13572468, true);
    view.setFloat32(scaleHolder, 1, true);
    heap.set([23, 127, 251], rgb);

    const initializeTransform = (entity, transform, x, y, angle = 0) => {
      view.setUint32(entity + 84, transform, true);
      view.setUint32(transform, entity, true);
      view.setFloat64(transform + 64, x, true);
      view.setFloat64(transform + 72, x, true);
      view.setFloat64(transform + 80, 1000, true);
      view.setUint8(transform + 88, 0);
      view.setFloat64(transform + 96, y, true);
      view.setFloat64(transform + 104, y, true);
      view.setFloat64(transform + 112, 1000, true);
      view.setUint8(transform + 120, 0);
      view.setFloat64(transform + 128, angle, true);
      view.setFloat64(transform + 136, angle, true);
      view.setFloat64(transform + 144, 1000, true);
      view.setUint8(transform + 152, 0);
    };
    view.setUint32(parentEntity, world, true);
    view.setUint32(childEntity, world, true);
    initializeTransform(parentEntity, parentTransform, 10, 20);
    initializeTransform(childEntity, childTransform, 2, 3);
    view.setUint8(childEntity + 60, 4);
    view.setUint32(childEntity + 136, parentEntity, true);

    view.setUint32(world + 576, 1, true);
    view.setUint32(world + 584, selectionValues, true);
    view.setUint32(selectionValues, selection, true);
    view.setUint32(selection + 12, childEntity, true);
    const viewRoot = alloc(27300);
    view.setUint32(world + 1388, viewRoot, true);
    view.setFloat32(viewRoot + 26880, 4, true);
    view.setFloat32(viewRoot + 26884, -1, true);

    e.player_render_set_clock(1000);
    e.player_render_reset();
    e.player_byte_render(descriptor, childTransform, 0, rgb);
    const commands = decodeCanvasCommands(
      readBytes(e, e.player_render_commands(), e.player_render_command_bytes()));
    const arcs = commands.filter(command => command.opcode === 31);
    assert.equal(arcs.length, 2);
    assert.equal(arcs[0].operands[1].value, 16);
    assert.equal(arcs[0].operands[2].value, 22);
    assert.equal(arcs[1].operands[1].value, 16);
    assert.equal(arcs[1].operands[2].value, 22);
    assert.equal(view.getFloat64(childTransform + 360, true), 16);
    assert.equal(view.getFloat64(childTransform + 368, true), 22);
    assert.equal(view.getUint8(childTransform + 352), 1);

    for (const pointer of [descriptor, holder, context, scaleHolder, world,
      parentEntity, parentTransform, childEntity, childTransform, selection,
      selectionValues, viewRoot, rgb]) e.Pf(pointer);
  }
});

test('Canvas commands retain typed bytes, text termination, and reusable path IDs', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    e.canvas_reset();
    assert.equal(e.canvas_command_size(), 0);

    e.canvas_save(7);
    e.canvas_restore(7);
    const first = e.canvas_create_path();
    const second = e.canvas_create_path();
    assert.deepEqual([first, second], [1, 2]);
    e.canvas_release_path(first);
    assert.equal(e.canvas_create_path(), first);

    const text = e.Qf(2);
    writeUtf8(e, text, 'Hi');
    e.canvas_fill_text(11, text, 2, 1.5, -2.25);
    const bytes = readBytes(e, e.canvas_command_data(), e.canvas_command_size());
    const commands = decodeCanvasCommands(bytes);
    assert.deepEqual(commands.map(command => command.opcode), [3, 4, 61, 61, 62, 61, 40]);
    assert.equal(commands.at(-1).operands.at(-1).value, 'Hi');
    assert.equal(commands.at(-1).operands[0].value, 11);
    assert.equal(commands.at(-1).operands[1].value, 1.5);
    assert.equal(commands.at(-1).operands[2].value, -2.25);

    e.canvas_reset();
    assert.equal(e.canvas_command_size(), 0);
    assert.equal(e.canvas_create_path(), 1);
    e.Pf(text);
  }
});

test('Settings state transitions queue one semantic command and release it', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    e.settings_reset();
    assert.equal(e.settings_queue_count(), 0);
    assert.equal(e.settings_interactive(), 0);
    e.settings_readiness(1, 1, 1);
    e.settings_page(1);
    e.settings_advance(100000);
    assert.equal(e.settings_interactive(), 1);
    assert.equal(e.settings_pointer_press(45, 310), 3);
    assert.equal(e.settings_pointer_release(45, 310), 3);
    assert.equal(e.settings_dirty(), 1);
    e.settings_flush();
    assert.equal(e.settings_dirty(), 0);
    assert.equal(e.settings_queue_count(), 1);

    const destination = e.Qf(64);
    assert.equal(e.settings_queue_read(0, destination, 1), 0);
    const length = e.settings_queue_read(0, destination, 64);
    assert(length > 0 && length <= 64);
    const command = readBytes(e, destination, length);
    assert.equal(command[1], 0x2b);
    assert.equal(command.at(-1), 1);
    e.settings_queue_pop();
    assert.equal(e.settings_queue_count(), 0);
    e.Pf(destination);
  }
});

test('packet readers decode typed values through a span-backed cursor', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    const reader = e.Qf(16);
    const input = e.Qf(32);
    const component = e.Qf(32);
    const view = new DataView(e.Nf.buffer);
    const bytes = new Uint8Array(e.Nf.buffer, input, 9);
    bytes.set([4, 2, 9, 127, 0xac, 0x02, 0, 0, 0]);
    view.setUint32(reader, input, true);
    view.setUint32(reader + 4, 6, true);
    view.setUint32(reader + 8, 0, true);
    view.setUint32(reader + 12, 0, true);

    e.player_byte_decode_prefix(reader, component);
    assert.equal(view.getUint16(component + 12, true), 4);
    assert.equal(view.getUint8(component + 14), 2);
    assert.equal(view.getUint8(component + 15), 9);
    assert.equal(view.getUint8(component + 16), 127);
    assert.equal(view.getUint32(component + 20, true), 300);
    assert.equal(view.getUint32(reader + 8, true), 6);
    assert.equal(view.getUint32(reader + 12, true), 0);

    const sparse = [7, 11, 0, 66, 0, 172, 2, 1];
    new Uint8Array(e.Nf.buffer, input, sparse.length).set(sparse);
    view.setUint32(reader + 4, sparse.length, true);
    view.setUint32(reader + 8, 0, true);
    view.setUint32(reader + 12, 0, true);
    assert.equal(e.player_byte_decode_sparse(reader, component), 0);
    assert.equal(view.getUint8(component + 15), 11);
    assert.equal(view.getUint8(component + 16), 66);
    assert.equal(view.getUint32(component + 20, true), 300);
    assert.equal(view.getUint32(reader + 8, true), sparse.length);
    assert.equal(view.getUint32(reader + 12, true), 0);

    e.Pf(reader);
    e.Pf(input);
    e.Pf(component);
  }
});

test('decimal parser returns typed end/error records without frozen scratch memory', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    const input = e.Qf(32);
    const result = e.Qf(8);
    const value = e.Qf(4);
    const view = new DataView(e.Nf.buffer);
    const run = (text) => {
      const bytes = Buffer.from(text);
      new Uint8Array(e.Nf.buffer, input, bytes.length).set(bytes);
      view.setUint32(result, 0, true);
      view.setUint32(result + 4, 0, true);
      view.setInt32(value, 0x13579bdf, true);
      e.decimal_parse_signed32(result, input, bytes.length, value);
      return { end: view.getUint32(result, true) - input,
        error: view.getUint32(result + 4, true),
        value: view.getInt32(value, true) };
    };
    assert.deepEqual(run('42tail'), { end: 2, error: 0, value: 42 });
    assert.deepEqual(run('-2147483648'), { end: 11, error: 0, value: -2147483648 });
    assert.deepEqual(run('2147483648'), { end: 10, error: 68, value: 0x13579bdf });
    assert.deepEqual(run('-'), { end: 0, error: 28, value: 0x13579bdf });
    assert.deepEqual(run('000abc'), { end: 3, error: 0, value: 0 });
    e.Pf(input);
    e.Pf(result);
    e.Pf(value);
  }
});

test('player-byte decoding uses semantic packet and component views', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    const component = e.Qf(32);
    const prefix = installPacket(e, Buffer.concat([leb(513), leb(7), Buffer.from([19, 42]), leb(0x81234567)]));
    e.player_byte_decode_prefix(prefix.reader, component);
    const componentView = new DataView(e.Nf.buffer, component + 12, 24);
    assert.equal(componentView.getUint16(0, true), 513);
    assert.equal(componentView.getUint8(2), 7);
    assert.equal(componentView.getUint8(3), 19);
    assert.equal(componentView.getUint8(4), 42);
    assert.equal(componentView.getUint32(8, true), 0x81234567);
    assert.equal(prefix.view.getUint32(prefix.reader + 8, true),
      prefix.view.getUint32(prefix.reader + 4, true));

    const sparse = installPacket(e, Buffer.from([
      7, 31, // field 6: gaze
      0, 99, // field 7: byte
      0, ...leb(0xfedcba98), // field 8: flags
      1, // terminator
    ]));
    assert.equal(e.player_byte_decode_sparse(sparse.reader, component), 0);
    assert.equal(componentView.getUint8(3), 31);
    assert.equal(componentView.getUint8(4), 99);
    assert.equal(componentView.getUint32(8, true), 0xfedcba98);

    e.player_byte_reset_fields(component);
    assert.equal(componentView.getUint32(0, true), 1);
    assert.equal(componentView.getUint8(4), 0);
    assert.equal(componentView.getUint32(8, true), 0);

    const variable = installPacket(e, leb(0xffffffff));
    assert.equal(e.player_byte_read_u32(variable.reader) >>> 0, 0xffffffff);
    e.Pf(prefix.data);
    e.Pf(prefix.reader);
    e.Pf(sparse.data);
    e.Pf(sparse.reader);
    e.Pf(variable.data);
    e.Pf(variable.reader);
    e.Pf(component);
  }
});

test('world recharge state stays typed through the Emscripten ABI', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    e.world_state_reset();
    assert.equal(e.world_entity_install(32769), 1);
    assert.equal(e.world_recharge_present(32769), 0);
    const packet = Buffer.concat([Buffer.from([20]), leb(0xffffffff),
      Buffer.from([3, 109, 0, 7, 1])]);
    const input = e.Qf(packet.length);
    const bytes = new Uint8Array(e.Nf.buffer, input, packet.length);
    bytes.set(packet);
    assert.equal(e.world_recharge_sparse(32769, input, packet.length), 2);
    assert.deepEqual([
      e.world_recharge_present(32769),
      e.world_recharge_counter(32769) >>> 0,
      e.world_recharge_health(32769),
      e.world_recharge_index(32769),
      e.world_recharge_last_unknown_field(),
      e.world_recharge_last_packet_failed(),
    ], [1, 0xffffffff, 109, 7, 0, 0]);

    bytes.set([22, 80, 1]);
    assert.equal(e.world_recharge_sparse(32769, input, 3), 2);
    assert.equal(e.world_recharge_counter(32769) >>> 0, 0xffffffff);
    assert.equal(e.world_recharge_health(32769), 80);
    assert.equal(e.world_recharge_index(32769), 7);
    bytes.set([26, 0x99, 1]);
    assert.equal(e.world_recharge_sparse(32769, input, 3), 2);
    assert.equal(e.world_recharge_last_unknown_field(), 27);
    assert.equal(e.world_recharge_last_packet_failed(), 0);
    bytes.set([20, 0x81]);
    assert.equal(e.world_recharge_sparse(32769, input, 2), 2);
    assert.equal(e.world_recharge_last_packet_failed(), 1);

    assert.equal(e.world_entity_install(65537), 1);
    assert.equal(e.world_recharge_present(32769), 0);
    assert.equal(e.world_recharge_present(65537), 0);
    e.world_state_reset();
    assert.equal(e.world_recharge_last_unknown_field(), 0);
    assert.equal(e.world_recharge_last_packet_failed(), 0);
    e.Pf(input);
  }
});

test('world vitals expose typed sparse fields through the ABI', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    e.world_state_reset();
    assert.equal(e.world_entity_install(32769), 1);
    const input = e.Qf(9);
    new Uint8Array(e.Nf.buffer, input, 9).set([
      0, 200, // field 1: health
      0, 17, // field 2: shield
      0, 2, // field 3: flags
      9, 255, // field 11: mana
      1, // terminator
    ]);
    assert.equal(e.world_vitals_sparse(32769, input, 9), 2);
    assert.equal(e.world_vitals_present(32769), 1);
    assert.deepEqual([
      e.world_vitals_health(32769),
      e.world_vitals_shield(32769),
      e.world_vitals_flags(32769),
      e.world_vitals_mana(32769),
      e.world_vitals_last_unknown_field(),
      e.world_vitals_last_packet_failed(),
    ], [200, 17, 2, 255, 0, 0]);
    e.Pf(input);
  }
});

test('mixed entity updates share one sparse stream across typed components', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    e.world_state_reset();
    assert.equal(e.world_entity_install(32769), 1);
    const parts = [];
    let previous = 0;
    const field = (id, bytes) => {
      parts.push(leb((id - previous) ^ 1), Buffer.from(bytes));
      previous = id;
    };
    const float = value => {
      const bytes = Buffer.alloc(4);
      bytes.writeFloatLE(value);
      return bytes;
    };
    field(1, [200]);
    field(7, [128]);
    field(11, [99]);
    field(21, leb(0x123456));
    field(23, [80]);
    field(24, [7]);
    field(29, float(12.5));
    field(30, float(-7.25));
    field(32, [0, 64]);
    field(60, [2]);
    const packet = Buffer.concat([...parts, leb(1), Buffer.from([0xa5])]);
    const input = e.Qf(packet.length);
    new Uint8Array(e.Nf.buffer, input, packet.length).set(packet);
    assert.equal(e.world_entity_sparse(32769, input, packet.length), 2);
    assert.deepEqual([
      e.world_vitals_health(32769), e.world_player_byte(32769),
      e.world_vitals_mana(32769), e.world_recharge_counter(32769),
      e.world_recharge_health(32769), e.world_recharge_index(32769),
      e.world_transform_x(32769), e.world_transform_y(32769),
      e.world_web_value(32769), e.world_web_count(),
      e.world_entity_last_unknown_field(),
      e.world_entity_last_packet_failed(),
      e.world_entity_last_packet_cursor(),
    ], [200, 128, 99, 0x123456, 80, 7, 12.5, -7.25, 2, 1,
      0, 0, packet.length - 1]);
    assert.equal(e.world_transform_angle(32769), 16384 * (2 * Math.PI / 65535));
    new Uint8Array(e.Nf.buffer, input, 2).set([5, 0xa5]);
    assert.equal(e.world_entity_sparse(32769, input, 2), 0);
    assert.equal(e.world_entity_last_unknown_field(), 4);
    assert.equal(e.world_entity_last_packet_cursor(), 1);
    assert.equal(e.world_entity_last_packet_failed(), 0);
    new Uint8Array(e.Nf.buffer, input, 3).set([0, 72, 1]);
    assert.equal(e.world_entity_sparse(65537, input, 3), 0);
    assert.equal(e.world_entity_last_packet_cursor(), 0);
    assert.equal(e.world_vitals_health(32769), 200);
    assert.equal(e.world_entity_install(65537), 1);
    assert.equal(e.world_web_count(), 0);
    assert.equal(e.world_entity_sparse(65537, input, 3), 2);
    assert.equal(e.world_vitals_health(65537), 72);
    assert.equal(e.world_transform_present(65537), 0);
    assert.equal(e.world_recharge_present(65537), 0);
    e.world_state_reset();
    assert.equal(e.world_entity_last_unknown_field(), 0);
    assert.equal(e.world_entity_last_packet_failed(), 0);
    assert.equal(e.world_entity_last_packet_cursor(), 0);
    e.Pf(input);
  }
});
