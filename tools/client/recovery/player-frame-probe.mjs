import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { createHash } from 'node:crypto';
import { addFunctionExports, sections } from './original-runner.mjs';
import { Reader } from './wasm-inventory.mjs';
import { makeWorld } from './world-probe.mjs';
import { openCandidate } from './candidate-runner.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';
import { runtimeLayout as layout } from '../runtime-layout.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const originalJsSha256 = 'bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef';
const environment = { node: process.version, v8: process.versions.v8, platform: process.platform,
  architecture: process.arch, osRelease: os.release(), endianness: os.endianness() };
const stride = 352, maximumCalls = 64;
const byte = value => Buffer.from([value]);
const fixed = value => { const b = Buffer.alloc(4); b.writeUInt32LE(value >>> 0); return b; };
const number = value => { const b = Buffer.alloc(4); b.writeFloatLE(value); return b; };
const leb = value => {
  const result = [];
  do {
    const part = value & 127;
    value = Math.floor(value / 128);
    result.push(part | (value ? 128 : 0));
  } while (value);
  return Buffer.from(result);
};
const instruction = (opcode, value) => Buffer.concat([byte(opcode), leb(value)]);
const constant = value => {
  const encoded = leb(value);
  if (!(encoded.at(-1) & 64)) return Buffer.concat([byte(0x41), encoded]);
  encoded[encoded.length - 1] |= 128;
  return Buffer.concat([byte(0x41), encoded, byte(0)]);
};
const local = index => instruction(0x20, index);
const load = offset => Buffer.concat([byte(0x28), byte(2), leb(offset)]);
const store = offset => Buffer.concat([byte(0x36), byte(2), leb(offset)]);
const add = Buffer.from([0x6a]), multiply = Buffer.from([0x6c]);
const copy = Buffer.from([0xfc, 10, 0, 0]);
const handle = value => fixed((value << 17) | (value >>> 15));
const indexed = rows => {
  let previous = 0;
  return Buffer.concat([...rows.flatMap(([field, data]) => {
    const delta = leb((field - previous) ^ 1);
    previous = field;
    return [delta, data];
  }), byte(1)]);
};
const transformRecord = id => Buffer.concat([handle(id), byte(202),
  indexed([[4, Buffer.alloc(0)], [7, Buffer.alloc(0)]]),
  byte(3), number(25.5), number(-456.75), number(123.25), fixed(0), Buffer.alloc(2)]);
const sparseRecord = (id, rows) => Buffer.concat([handle(id), byte(203), byte(1), indexed(rows)]);
const encodePacket = (tick, records, deleted = []) => {
  const body = Buffer.concat([leb(deleted.length), byte(0), ...deleted.map(handle),
    byte(0), ...records, Buffer.alloc(4)]);
  return Buffer.concat([leb(tick), leb(0), leb(body.length), body, Buffer.alloc(6)]).toString('hex');
};

export const playerFrameRoutes = Object.freeze([
  'collection', 'handle-12', 'handle-16', 'handle-20', 'handle-24',
  'selected-entity', 'selected-array',
]);

function captureInstructions(globalIndex) {
  const pointer = () => instruction(0x23, globalIndex);
  const row = (previous = false) => Buffer.concat([pointer(), constant(16), add,
    pointer(), load(0), ...(previous ? [constant(1), Buffer.from([0x6b])] : []),
    constant(stride), multiply, add]);
  const destination = offset => Buffer.concat([row(), constant(offset), add]);
  const record = (offset, value) => Buffer.concat([row(), value, store(offset)]);
  const commandLength = () => Buffer.concat([constant(layout.globals.canvasCommandBytes), load(0)]);
  const prefix = Buffer.concat([
    pointer(), Buffer.from([0x04, 0x40]),
    pointer(), load(0), constant(maximumCalls), Buffer.from([0x4f, 0x04, 0x40, 0, 0x0b]),
    ...[0, 1, 2, 3].map((index) => record(index * 4, local(index))),
    record(16, commandLength()),
    record(24, Buffer.concat([local(0), load(4), load(0)])),
    record(28, Buffer.concat([local(1), Buffer.from([0x2d, 0]), leb(352)])),
    destination(32), local(0), load(0), load(0), constant(256), copy,
    destination(288), local(1), constant(360), add, constant(24), copy,
    destination(312), local(3), constant(3), copy,
    pointer(), pointer(), load(0), constant(1), add, store(0),
    Buffer.from([0x0b]),
  ]);
  const suffix = Buffer.concat([pointer(), Buffer.from([0x04, 0x40]),
    row(true), commandLength(), store(20),
    row(true), constant(320), add, row(true), load(4), constant(360), add, constant(24), copy,
    row(true), row(true), load(4), Buffer.from([0x2d, 0]), leb(352), store(344),
    Buffer.from([0x0b])]);
  return { prefix, suffix };
}

async function originalModule() {
  const bytes = await fs.readFile(path.join(root, layout.source));
  assert.equal(hash(bytes), layout.wasmSha256);
  assert.equal(hash(await fs.readFile(path.join(root, 'reference/52618cae/client.js'))), originalJsSha256);
  const exported = addFunctionExports(bytes, {
    observe_constructWorld: 1514, observe_consumeWorld: 1568,
    observe_frame: 2242, observe_mapId: 802,
  });
  const entries = sections(exported.bytes);
  const globals = entries.find(s => s.id === 6);
  const globalReader = new Reader(exported.bytes, globals.payload, globals.end);
  const globalIndex = globalReader.unsigned();
  const { prefix, suffix } = captureInstructions(globalIndex);
  let originalPlayerBody, modified = 0;
  const origins = [];
  const instrumented = Buffer.concat([exported.bytes.subarray(0, 8), ...entries.map(section => {
    if (section.id === 6) {
      const body = Buffer.concat([leb(globalIndex + 1),
        exported.bytes.subarray(globalReader.offset, globals.end),
        Buffer.from([0x7f, 1, 0x41, 0, 0x0b])]);
      return Buffer.concat([byte(6), leb(body.length), body]);
    }
    if (section.id === 7) {
      const r = new Reader(exported.bytes, section.payload, section.end), count = r.unsigned();
      const name = Buffer.from('observe_playerFrameCapture');
      const body = Buffer.concat([leb(count + 1), exported.bytes.subarray(r.offset, section.end),
        leb(name.length), name, byte(3), leb(globalIndex)]);
      return Buffer.concat([byte(7), leb(body.length), body]);
    }
    if (section.id === 10) {
      const r = new Reader(exported.bytes, section.payload, section.end);
      const count = r.unsigned(), bodies = [];
      for (let index = 362; index < 362 + count; ++index) {
        const size = r.unsigned(), body = r.take(size);
        if ([1514, 1568, 2242, 802, 870].includes(index)) {
          origins.push({ function: index, bytes: size, sha256: hash(body) });
        }
        if (index !== 870) { bodies.push(leb(size), body); continue; }
        originalPlayerBody = body;
        const locals = new Reader(body), groups = locals.unsigned();
        for (let group = 0; group < groups; ++group) { locals.unsigned(); locals.byte(); }
        assert.equal(body.at(-1), 0x0b);
        const observed = Buffer.concat([body.subarray(0, locals.offset), prefix,
          body.subarray(locals.offset, -1), suffix, byte(0x0b)]);
        bodies.push(leb(observed.length), observed);
        ++modified;
      }
      r.done();
      const body = Buffer.concat([leb(count), ...bodies]);
      return Buffer.concat([byte(10), leb(body.length), body]);
    }
    return exported.bytes.subarray(section.start, section.end);
  })]);
  assert.equal(modified, 1);
  assert.equal(hash(originalPlayerBody), '3ba4e3208cc019c87c894ab4b6a0942490e7d69825c764cf5f8388d7dce6fc2f');
  assert(origins.some(row => row.function === 2242 &&
    row.sha256 === '1e561a6be5269404f2b6256de03eadb6bc2b12dbd6140dcd52a428d20733946d'));
  const unchangedSections = sections(bytes).filter(s => ![6, 7, 10].includes(s.id)).map(s => ({
    id: s.id, sha256: hash(bytes.subarray(s.start, s.end)),
  }));
  assert.deepEqual(sections(instrumented).filter(s => ![6, 7, 10].includes(s.id)).map(s => ({
    id: s.id, sha256: hash(instrumented.subarray(s.start, s.end)),
  })), unchangedSections);
  return { module: await WebAssembly.compile(instrumented), origins, unchangedSections,
    transformation: { kind: 'read-only-f870-call-copy', function: 870, globalIndex,
      maximumCalls, stride, prefixHex: prefix.toString('hex'), suffixHex: suffix.toString('hex'),
      instrumentedSha256: hash(instrumented), originalInstructionsPreserved: true,
      frame2242BodyUnchanged: true, effects: 'Copies original call arguments, context and command ranges to a separate buffer; no host callback.' } };
}

export const playerFrameHostMetrics = Object.freeze([
  { size: 14, text: 'Pyramid', width: 55.17393493652344 },
  { size: 24, text: '?', width: 10.919998168945312 },
]);

async function frameDriver(module, route) {
  assert(playerFrameRoutes.includes(route));
  const measurements = [];
  const state = await makeWorld(module, { hostImport({ module, name, args, exports: e }) {
    if (module === 'a' && name === 'a' && args[0] === 4632542) return 0;
    if (module !== 'a' || name !== 'c' || args[0] !== 4614462) return undefined;
    const v = new DataView(e.Nf.buffer), p = args[2], size = v.getFloat64(p, true);
    const text = Buffer.from(new Uint8Array(e.Nf.buffer,
      v.getUint32(p + 8, true), v.getUint32(p + 12, true))).toString('utf8');
    const measurement = playerFrameHostMetrics.find(row => row.size === size && row.text === text);
    assert(measurement, `Undeclared original text measurement ${size}/${text}`);
    measurements.push(measurement);
    return measurement.width;
  } });
  const { e, world, alloc, get, put, view, enqueue, entity } = state;
  const id = 32769, sentinel = 32770;
  const initialPacket = enqueue([transformRecord(id), transformRecord(sentinel),
    sparseRecord(id, [[7, byte(9)]]), sparseRecord(sentinel, [[7, byte(173)]])]);
  const E = entity(id), context = alloc(272), holder = alloc(4);
  const parent = alloc(24), parentHolder = alloc(4), session = alloc(4096);
  const emptyWorld = alloc(65536), capture = alloc(16 + maximumCalls * stride);
  e.observe_playerFrameCapture.value = capture;
  put(holder, context); put(parentHolder, parent);
  put(session, world); put(world + 1388, world);
  for (const offset of [2368, 2420]) put(session + offset, emptyWorld);
  put(session + 2424, world);
  view().setFloat32(parent, 1, true); view().setFloat32(parent + 12, 1, true);
  const map = alloc(1024), maps = alloc(4), idDescriptor = alloc(8);
  put(map, E); put(maps, map); put(world + 520, 1); put(world + 528, maps);
  put(idDescriptor, 399327); put(idDescriptor + 4, 7);
  view().setUint16(map + 24, e.observe_mapId(idDescriptor), true);
  view().setUint8(4649570, 1); view().setUint16(4649568, 1, true);
  view().setUint8(5775561, 1); view().setUint8(5775560, 0);
  view().setUint8(world + 25044, 1); put(world + 25040, get(E + 28));
  const collection = alloc(5000), collections = alloc(4);
  put(collections, collection); put(world + 1028, 1); put(world + 1036, collections);
  const group = alloc(1024), groups = alloc(4), entityRoot = alloc(4);
  put(entityRoot, world + 8); put(group, entityRoot); put(groups, group);
  put(world + 1096, 1); put(world + 1104, groups);
  const selected = alloc(1024), selectedList = alloc(4), selectedEntities = alloc(12);
  put(selectedList, selected);
  let currentId = id;
  const bind = (mode = route) => {
    view().setUint8(collection + 2444, Number(mode === 'collection'));
    put(collection + 3568, E);
    for (let slot = 0; slot < 4; ++slot) {
      view().setUint8(group + 204 + slot, Number(mode === `handle-${12 + slot * 4}`));
      put(group + 12 + slot * 4, currentId);
    }
    put(world + 576, Number(mode.startsWith('selected-')));
    put(world + 584, selectedList);
    put(selected + 12, mode === 'selected-entity' ? E : 0);
    put(selected + 80, Number(mode === 'selected-array'));
    put(selected + 88, selectedEntities); put(selectedEntities, E);
  };
  bind();
  const dt = alloc(4), width = alloc(4), height = alloc(4), descriptor = alloc(24);
  view().setFloat32(dt, 16, true); put(width, 800); put(height, 600);
  for (const [offset, pointer] of [[0, holder], [4, parentHolder], [8, session],
    [12, dt], [16, width], [20, height]]) put(descriptor + offset, pointer);
  const hex = (at, size) => Buffer.from(new Uint8Array(e.Nf.buffer, at, size)).toString('hex');
  const draw = name => {
    new Uint8Array(e.Nf.buffer).fill(0, context, context + 272);
    for (const offset of [0, 12, 24, 36]) view().setFloat32(context + offset, 1, true);
    view().setFloat64(context + 168, 1, true);
    put(capture, 0); put(layout.globals.canvasCommandBytes, 0);
    e.observe_frame(descriptor);
    const calls = [];
    for (let ordinal = 0; ordinal < get(capture); ++ordinal) {
      const at = capture + 16 + ordinal * stride, begin = get(at + 16), end = get(at + 20);
      assert(end >= begin && end <= get(layout.globals.canvasCommandBytes));
      const commands = Buffer.from(new Uint8Array(e.Nf.buffer,
        get(layout.globals.canvasCommands) + begin, end - begin));
      calls.push({ ordinal, value: get(at + 8), scaleBits: hex(at + 24, 4),
        ready: get(at + 28), contextHex: hex(at + 32, 256),
        positionWorldHex: hex(at + 288, 24), rgbHex: hex(at + 312, 3),
        resolvedPositionWorldHex: hex(at + 320, 24), resolvedReady: get(at + 344),
        commandsHex: commands.toString('hex'), commandSha256: hash(commands),
        commandBytes: commands.length, begin, end,
        arcs: decodeCanvasCommands(commands).filter(command => command.opcode === 31)
          .map(command => command.operands.map(operand => operand.value)) });
    }
    const component = get(E + 68), transform = get(E + 84);
    return { name, byte: component ? view().getUint8(component + 16) : null,
      nativeReady: transform ? view().getUint8(transform + 352) : null,
      frameCommandBytes: get(layout.globals.canvasCommandBytes), calls };
  };
  const mapTarget = value => {
    put(map, value); view().setUint8(world + 25044, 1); put(world + 25040, get(value + 28));
  };
  return { ...state, id, sentinel, E, initialPacket, draw, bind, measurements,
    targetId: value => { currentId = value; },
    mapTarget, pointers: { collection, collections, group, groups, selected, selectedList, selectedEntities } };
}

function mutateGuard(state, name) {
  const { put, get, world, E, view, pointers: p } = state;
  const restore = [];
  const uint = (at, value) => { const previous = get(at); restore.push(() => put(at, previous)); put(at, value); };
  const flag = (at, value) => {
    const previous = view().getUint8(at);
    restore.push(() => view().setUint8(at, previous)); view().setUint8(at, value);
  };
  switch (name) {
    case 'map-inactive': flag(world + 25044, 0); break;
    case 'map-wrong-handle': uint(world + 25040, 0); break;
    case 'collection-count-zero': uint(world + 1028, 0); break;
    case 'collection-null': uint(p.collections, 0); break;
    case 'collection-flag-zero': flag(p.collection + 2444, 0); break;
    case 'collection-flag-bit1-only': flag(p.collection + 2444, 2); break;
    case 'collection-entity-null': uint(p.collection + 3568, 0); break;
    case 'player-component-null': uint(E + 68, 0); break;
    case 'handle-count-zero': uint(world + 1096, 0); break;
    case 'handle-group-null': uint(p.groups, 0); break;
    case 'handle-flags-zero':
      for (let slot = 0; slot < 4; ++slot) flag(p.group + 204 + slot, 0);
      break;
    case 'handle-below-minimum':
      for (let slot = 0; slot < 4; ++slot) uint(p.group + 12 + slot * 4, 32767);
      break;
    case 'handle-chunk-null': uint(world + 1512, 0); break;
    case 'handle-generation-mismatch':
      for (let slot = 0; slot < 4; ++slot) uint(p.group + 12 + slot * 4, 65537);
      break;
    case 'selected-object-null': uint(p.selectedList, 0); break;
    case 'selected-entity-null': uint(p.selected + 12, 0); break;
    case 'selected-array-count-zero': uint(p.selected + 80, 0); break;
    case 'selected-array-entry-null': uint(p.selectedEntities, 0); break;
    case 'deduplicate-selected-entity':
      uint(world + 576, 1); uint(p.selected + 12, E); break;
    case 'deduplicate-selected-array':
      uint(world + 576, 1); uint(p.selected + 80, 1); break;
    default: throw new Error(`Unknown player frame guard ${name}`);
  }
  return () => { for (const undo of restore.reverse()) undo(); };
}

export function playerFrameGuardCases(route) {
  assert(playerFrameRoutes.includes(route), 'Unknown player frame route');
  const names = ['map-inactive', 'map-wrong-handle'];
  if (route === 'collection') names.push('collection-count-zero', 'collection-null',
    'collection-flag-zero', 'collection-flag-bit1-only', 'collection-entity-null', 'player-component-null');
  if (route.startsWith('handle-')) names.push('handle-count-zero', 'handle-group-null',
    'handle-flags-zero', 'handle-below-minimum', 'handle-chunk-null',
    'handle-generation-mismatch', 'player-component-null');
  if (route === 'selected-entity') names.push('selected-object-null', 'selected-entity-null');
  if (route === 'selected-array') names.push('selected-object-null', 'selected-array-count-zero',
    'selected-array-entry-null');
  if (!route.startsWith('selected-')) names.push('deduplicate-selected-entity', 'deduplicate-selected-array');
  return names.map(name => ({ name, expectedCalls: name.startsWith('deduplicate-') ? 1 : 0 }));
}

function candidateFrameDriver(e) {
  const heap = new Uint8Array(e.Nf.buffer), view = () => new DataView(e.Nf.buffer);
  const get = at => view().getUint32(at, true);
  const put = (at, value) => view().setUint32(at, value >>> 0, true);
  const alloc = size => {
    const at = e.Qf(size);
    assert(at > 0 && at + size <= heap.length);
    heap.fill(0, at, at + size);
    return at;
  };
  const world = alloc(65536), session = alloc(4096), chunk = alloc(512 * 408);
  const E = chunk + 408, sentinel = chunk + 2 * 408;
  const component = alloc(408), sentinelComponent = alloc(408), transform = alloc(408);
  const context = alloc(272), holder = alloc(4), descriptor = alloc(12), scale = alloc(4), rgb = alloc(4);
  const collection = alloc(5000), collections = alloc(4), group = alloc(1024), groups = alloc(4);
  const entityRoot = alloc(4), selected = alloc(1024), selectedList = alloc(4), selectedEntities = alloc(12);
  const map = alloc(32), maps = alloc(4), fieldInput = alloc(65536), reader = alloc(16);
  put(session, world); put(descriptor, holder); put(holder, context);
  put(descriptor + 4, scale); put(descriptor + 8, session);
  put(world + 1512, chunk); put(world + 1388, world);
  put(E, world); put(E + 28, 32769); put(E + 68, component); put(E + 84, transform);
  put(component, E); put(transform, E);
  put(sentinel, world); put(sentinel + 28, 32770); put(sentinel + 68, sentinelComponent);
  put(sentinelComponent, sentinel);
  put(map, E); put(maps, map); put(world + 520, 1); put(world + 528, maps);
  put(collections, collection); put(world + 1028, 1); put(world + 1036, collections);
  put(group, entityRoot); put(entityRoot, world + 8);
  put(groups, group); put(world + 1096, 1); put(world + 1104, groups);
  put(selectedList, selected); put(world + 584, selectedList);
  put(selected + 88, selectedEntities); put(selectedEntities, E);
  const decode = (id, fieldsHex) => {
    const bytes = Buffer.from(fieldsHex, 'hex');
    assert(bytes.length < 65536);
    heap.set(bytes, fieldInput);
    put(reader, fieldInput); put(reader + 4, bytes.length);
    put(reader + 8, 0); put(reader + 12, 0);
    const C = id === 32770 ? sentinelComponent : component;
    assert.equal(e.player_byte_decode_sparse(reader, C), 0, 'Candidate field group supported');
    assert.equal(get(reader + 8), bytes.length, 'Candidate consumes complete field group');
  };
  let currentId = 32769;
  const bind = route => {
    heap[collection + 2444] = Number(route === 'collection');
    put(collection + 3568, E);
    for (let slot = 0; slot < 4; ++slot) {
      heap[group + 204 + slot] = Number(route === `handle-${12 + slot * 4}`);
      put(group + 12 + slot * 4, currentId);
    }
    put(world + 576, Number(route.startsWith('selected-')));
    put(selected + 12, route === 'selected-entity' ? E : 0);
    put(selected + 80, Number(route === 'selected-array'));
  };
  const mapTarget = entity => {
    put(map, entity); heap[world + 25044] = 1; put(world + 25040, get(entity + 28));
  };
  mapTarget(E);
  return { e, world, E, put, get, view, bind, decode, mapTarget,
    pointers: { collection, collections, group, groups, selected, selectedList, selectedEntities },
    initialize(route) {
      currentId = 32769; put(E + 28, currentId); put(E + 68, component);
      put(world + 1512, chunk); put(world + 1028, 1); put(collections, collection);
      put(world + 1096, 1); put(groups, group); put(selectedList, selected);
      put(component, E); e.player_byte_reset_fields(component); e.player_byte_reset_fields(sentinelComponent);
      decode(currentId, indexed([[7, byte(9)]]).toString('hex'));
      decode(32770, indexed([[7, byte(173)]]).toString('hex'));
      bind(route); mapTarget(E);
    },
    remove() {
      mapTarget(sentinel); put(E + 68, 0); put(E + 28, 1);
    },
    reuse(route, id) {
      currentId = id; put(E + 28, id); put(E + 68, component);
      e.player_byte_reset_fields(component);
      decode(id, indexed([[8, leb(127)]]).toString('hex'));
      bind(route); mapTarget(E);
    },
    draw(row, environment) {
      if (row.calls[0]) environment = row.calls[0];
      assert(environment, 'Missing declared frame environment');
      assert(/^[0-9a-f]{512}$/.test(environment.contextHex), 'Invalid native drawing context');
      heap.set(Buffer.from(environment.contextHex, 'hex'), context);
      heap.set(Buffer.from(environment.scaleBits, 'hex'), scale);
      heap.set(Buffer.from(environment.rgbHex, 'hex'), rgb);
      heap.set(Buffer.from(environment.resolvedPositionWorldHex, 'hex'), transform + 360);
      heap[transform + 352] = 1;
      e.player_render_reset();
      e.player_frame_render(descriptor, rgb);
      const count = e.player_render_command_bytes();
      const commands = Buffer.from(heap.subarray(e.player_render_commands(), e.player_render_commands() + count));
      return { name: row.name, byte: get(E + 68) ? heap[component + 16] : null,
        commandBytes: count, commandsHex: commands.toString('hex'), commandSha256: hash(commands) };
    },
  };
}

export async function observePlayerFrame({ values = Array.from({ length: 256 }, (_, index) => index),
  routes = playerFrameRoutes } = {}) {
  assert(values.length && values.every(value => Number.isInteger(value) && value >= 0 && value <= 255));
  const original = await originalModule(), observations = [];
  for (const route of routes) {
    const state = await frameDriver(original.module, route);
    const frames = [];
    for (const value of values) {
      const packetHex = state.enqueue([sparseRecord(state.id, [[7, byte(value)]])]);
      const frame = state.draw(`byte-${value}`);
      assert.equal(frame.calls.length, 1, `${route} reaches exactly one native f870 call`);
      assert.equal(frame.calls[0].value, value);
      assert.equal(frame.calls[0].arcs.length, 2);
      frames.push({ ...frame, packetHex, fieldsHex: indexed([[7, byte(value)]]).toString('hex') });
    }
    const lastValue = values.at(-1), absencePacket = state.enqueue([
      sparseRecord(state.sentinel, [[7, byte(lastValue ^ 255)]])]);
    const absence = state.draw('other-entity-update-retains-byte');
    assert.equal(absence.calls[0].value, lastValue);
    const later = state.draw('later-frame-no-packet');
    assert.equal(later.calls[0].value, lastValue);
    const guards = [];
    for (const guard of playerFrameGuardCases(route)) {
      const restore = mutateGuard(state, guard.name);
      let frame;
      try {
        frame = state.draw(guard.name);
        assert.equal(frame.calls.length, guard.expectedCalls, `${route}/${guard.name} native call count`);
      } finally { restore(); }
      guards.push({ ...frame, expectedCalls: guard.expectedCalls });
    }
    const beforeDeletion = { entity: state.E, component: state.get(state.E + 68),
      handle: state.get(state.E + 28), byte: state.view().getUint8(state.get(state.E + 68) + 16) };
    state.mapTarget(state.entity(state.sentinel));
    const deletionPacket = state.enqueue([], { deleted: [state.id] });
    const afterDeletion = { entity: state.E, component: state.get(state.E + 68),
      handle: state.get(state.E + 28) };
    const deletedFrame = state.draw('deleted-entity-with-stale-external-reference');
    const staleSelectedReference = route.startsWith('selected-');
    assert.equal(deletedFrame.calls.length, Number(staleSelectedReference),
      `${route} follows its native component guard or unguarded selected reference`);
    state.bind('none');
    const detachedFrame = state.draw('deleted-external-references-detached');
    assert.equal(detachedFrame.calls.length, 0);
    const replacementId = state.id + 32768;
    const reusePacket = state.enqueue([transformRecord(replacementId),
      sparseRecord(replacementId, [[8, leb(127)]])]);
    assert.equal(state.entity(replacementId), state.E, 'Native handle-slot reuse');
    state.targetId(replacementId); state.bind(); state.mapTarget(state.E);
    const reusedDefaultFrame = state.draw('reused-generation-default-byte');
    assert.equal(reusedDefaultFrame.calls.length, 1); assert.equal(reusedDefaultFrame.calls[0].value, 0);
    const reuseUpdatePacket = state.enqueue([sparseRecord(replacementId, [[7, byte(10)]])]);
    const reusedFrame = state.draw('reused-generation-current-reference');
    assert.equal(reusedFrame.calls.length, 1); assert.equal(reusedFrame.calls[0].value, 10);
    const afterReuse = { entity: state.E, component: state.get(state.E + 68),
      handle: state.get(state.E + 28), byte: state.view().getUint8(state.get(state.E + 68) + 16) };
    let staleHandle = null;
    if (route.startsWith('handle-')) {
      const offset = Number(route.slice('handle-'.length));
      state.put(state.pointers.group + offset, state.id);
      staleHandle = state.draw('stale-generation-no-call');
      assert.equal(staleHandle.calls.length, 0);
      state.put(state.pointers.group + offset, replacementId);
    }
    const reuseAbsencePacket = state.enqueue([sparseRecord(state.sentinel, [[7, byte(127)]])]);
    const reuseAbsence = state.draw('reused-byte-retains-after-other-packet');
    assert.equal(reuseAbsence.calls[0].value, 10);
    observations.push({ route, initialPacket: state.initialPacket, frames,
      absence: { ...absence, packetHex: absencePacket,
        fieldsHex: indexed([[7, byte(lastValue ^ 255)]]).toString('hex') },
      later, guards, measurements: state.measurements,
      lifecycle: { beforeDeletion, deletionPacket, afterDeletion, deletedFrame, detachedFrame,
        replacementId, reusePacket, reusedDefaultFrame, reuseUpdatePacket, afterReuse, reusedFrame, staleHandle,
        reuseAbsencePacket, reuseAbsence }, imports: state.calls });
  }
  return { schema: 'client.player-frame-observation/1', build: layout.buildHash,
    input: { values, routes }, inputSha256: hash(JSON.stringify({ values, routes })),
    originalSha256: layout.wasmSha256, originalJsSha256, environment, function: 2242, callee: 870,
    instrumentation: original.transformation, originFunctions: original.origins,
    unchangedSections: original.unchangedSections,
    driverSha256: hash(await fs.readFile(fileURLToPath(import.meta.url))),
    driverDependencies: await Promise.all(['tools/client/recovery/world-probe.mjs',
      'tools/client/recovery/original-runner.mjs', 'tools/client/recovery/wasm-inventory.mjs',
      'tools/client/recovery/candidate-runner.mjs', 'tools/client/recovery/canvas-commands.mjs',
      'tools/client/runtime-layout.mjs'].map(async source => ({ path: source,
      sha256: hash(await fs.readFile(path.join(root, source))) }))),
    hostMetrics: playerFrameHostMetrics, observations,
    mode: 'original-f1568-f2242-f870-internal-frame', result: 'observed-not-accepted',
    preconditions: ['The native world decoder consumes independently encoded raw packets.',
      'External native objects bind the seven source-bound minimap selection paths.',
      'The minimap is active for its entity handle; map name pyramid uses the original f802 identifier.',
      'The original text host receives fixed Chromium/Ubuntu-B.ttf measurements for Pyramid and ?.',
      'The unsupported TextMetrics descent extension takes its original fallback path.',
      'No JavaScript observer reads the player byte and calls f870. The byte is passed only by original f2242.'],
    gaps: ['This is an internal frame with explicit world/map/view bindings, not original application startup or a browser input path.',
      'Self/other/followed viewpoint lifecycle and natural reference registration remain unverified.',
      'Native deletion/reuse is exercised with explicit reference rebinding; general lifecycle and broader aliases remain unverified.',
      'Complete frame output, original JS pixels and complete P2 acceptance are not established.'] };
}

export async function comparePlayerFrame({ original, candidateDirectory } = {}) {
  assert(original && candidateDirectory, 'Original observation and candidate directory are required');
  assert.equal(original.schema, 'client.player-frame-observation/1');
  assert.equal(original.build, layout.buildHash); assert.equal(original.originalSha256, layout.wasmSha256);
  assert.equal(original.originalJsSha256, originalJsSha256);
  assert.deepEqual(original.environment, environment, 'Frame execution environment drift');
  assert.equal(original.driverSha256, hash(await fs.readFile(fileURLToPath(import.meta.url))), 'Frame driver identity drift');
  for (const dependency of original.driverDependencies) {
    assert.equal(dependency.sha256, hash(await fs.readFile(path.join(root, dependency.path))),
      `Frame dependency drift: ${dependency.path}`);
  }
  assert.equal(original.function, 2242); assert.equal(original.callee, 870);
  assert(original.instrumentation.originalInstructionsPreserved && original.instrumentation.frame2242BodyUnchanged);
  const originalIdentity = await originalModule();
  assert.deepEqual(original.instrumentation, originalIdentity.transformation, 'Native instrumentation identity mismatch');
  assert.deepEqual(original.originFunctions, originalIdentity.origins, 'Native function identity mismatch');
  assert.deepEqual(original.unchangedSections, originalIdentity.unchangedSections, 'Native preserved sections mismatch');
  assert.equal(original.inputSha256, hash(JSON.stringify(original.input)), 'Input fixture identity mismatch');
  assert(Array.isArray(original.input.values) && original.input.values.length > 0 &&
    original.input.values.every(value => Number.isInteger(value) && value >= 0 && value <= 255),
  'Invalid input byte domain');
  assert.deepEqual(original.observations.map(row => row.route), original.input.routes, 'Missing native routes');
  assert(original.input.routes.length > 0 && new Set(original.input.routes).size === original.input.routes.length &&
    original.input.routes.every(route => playerFrameRoutes.includes(route)), 'Invalid input routes');
  const candidate = await openCandidate(candidateDirectory), e = candidate.exports;
  assert.equal(candidate.manifest.build, layout.buildHash);
  assert.equal(typeof e.player_frame_render, 'function', 'Missing candidate frame selector');
  const observations = [], mismatches = [];
  for (const source of original.observations) {
    let tick = 1;
    assert.equal(source.initialPacket, encodePacket(tick, [transformRecord(32769), transformRecord(32770),
      sparseRecord(32769, [[7, byte(9)]]), sparseRecord(32770, [[7, byte(173)]])]), 'Initial native packet mismatch');
    assert.deepEqual(source.frames.map(row => row.name),
      original.input.values.map(value => `byte-${value}`), 'Missing or reordered native byte cases');
    assert.deepEqual(source.guards.map(row => [row.name, row.expectedCalls]),
      playerFrameGuardCases(source.route).map(row => [row.name, row.expectedCalls]), 'Missing or reordered native guards');
    const state = candidateFrameDriver(e);
    state.initialize(source.route);
    let environment = source.frames[0].calls[0];
    const compare = (row, kind = 'frame') => {
      const observed = state.draw(row, environment);
      if (row.calls[0]) environment = row.calls[0];
      const expected = Buffer.concat(row.calls.map(call => Buffer.from(call.commandsHex, 'hex')));
      for (const [field, expectedValue] of [['byte', row.byte], ['commandsHex', expected.toString('hex')],
        ['commandBytes', expected.length]]) {
        if (observed[field] !== expectedValue) mismatches.push({ route: source.route,
          name: row.name, kind, field, original: expectedValue, candidate: observed[field] });
      }
      observations.push({ route: source.route, kind, ...observed });
    };
    for (const [index, row] of source.frames.entries()) {
      const fields = indexed([[7, byte(original.input.values[index])]]);
      assert.equal(row.fieldsHex, fields.toString('hex'), 'Native field fixture mismatch');
      assert.equal(row.packetHex, encodePacket(++tick,
        [Buffer.concat([handle(32769), byte(203), byte(1), fields])]), 'Native byte packet mismatch');
      state.decode(32769, row.fieldsHex);
      compare(row);
    }
    const absenceFields = indexed([[7, byte(original.input.values.at(-1) ^ 255)]]);
    assert.equal(source.absence.fieldsHex, absenceFields.toString('hex'), 'Native absent field fixture mismatch');
    assert.equal(source.absence.packetHex, encodePacket(++tick,
      [Buffer.concat([handle(32770), byte(203), byte(1), absenceFields])]), 'Native absent packet mismatch');
    state.decode(32770, source.absence.fieldsHex);
    compare(source.absence); compare(source.later);
    for (const row of source.guards) {
      const restore = mutateGuard(state, row.name);
      try { compare(row, 'guard'); } finally { restore(); }
    }
    assert.equal(source.lifecycle.deletionPacket, encodePacket(++tick, [], [32769]), 'Native deletion packet mismatch');
    assert.equal(source.lifecycle.replacementId, 65537, 'Native replacement generation mismatch');
    assert.equal(source.lifecycle.reusePacket, encodePacket(++tick,
      [transformRecord(65537), sparseRecord(65537, [[8, leb(127)]])]), 'Native reuse packet mismatch');
    assert.equal(source.lifecycle.reuseUpdatePacket, encodePacket(++tick,
      [sparseRecord(65537, [[7, byte(10)]])]), 'Native reuse update packet mismatch');
    assert.equal(source.lifecycle.reuseAbsencePacket, encodePacket(++tick,
      [sparseRecord(32770, [[7, byte(127)]])]), 'Native reuse absent packet mismatch');
    state.remove(); state.bind('none');
    compare(source.lifecycle.detachedFrame, 'lifecycle');
    state.reuse(source.route, source.lifecycle.replacementId);
    compare(source.lifecycle.reusedDefaultFrame, 'lifecycle');
    state.decode(65537, indexed([[7, byte(10)]]).toString('hex'));
    compare(source.lifecycle.reusedFrame, 'lifecycle');
    if (source.lifecycle.staleHandle) {
      const offset = Number(source.route.slice('handle-'.length));
      state.put(state.pointers.group + offset, 32769);
      compare(source.lifecycle.staleHandle, 'lifecycle');
      state.put(state.pointers.group + offset, source.lifecycle.replacementId);
    }
    state.decode(32770, indexed([[7, byte(127)]]).toString('hex'));
    compare(source.lifecycle.reuseAbsence, 'lifecycle');
  }
  return { schema: 'client.player-frame-comparison/1', build: layout.buildHash,
    originalSha256: layout.wasmSha256, configuration: candidate.manifest.configuration,
    candidateSha256: candidate.manifest.wasm.sha256,
    candidateManifestSha256: hash(await fs.readFile(path.join(candidateDirectory, 'manifest.json'))),
    compared: observations.length, mismatches, observations,
    result: mismatches.length ? 'different' : 'compared-not-accepted',
    mode: 'bounded-native-seven-consumer-selection',
    preconditions: ['Candidate independently decodes each sparse field group into its own component +16.',
      'Candidate follows its own collection/handle/selected pointers; JavaScript does not bridge its decoded byte into renderer arguments.',
      'Original outer f2242 drawing context, scale, RGB and resolved world position are explicit candidate inputs.',
      'Entity removal/recreation is applied to candidate objects by the harness; selected external references are detached before drawing.',
      'Native stale selected-component-null drawing is observed but excluded from this safe bounded candidate contract.'],
    gaps: original.gaps };
}

async function main() {
  const args = process.argv.slice(2), options = {};
  for (let index = 0; index < args.length; index += 2) {
    assert(['--out', '--candidate'].includes(args[index]), `Unknown option ${args[index]}`);
    assert(args[index + 1] && !args[index + 1].startsWith('--'), 'Missing option value');
    const key = args[index].slice(2);
    assert(!Object.hasOwn(options, key), `Duplicate option ${args[index]}`);
    options[key] = args[index + 1];
  }
  assert(options.out, 'An output directory is required');
  const out = path.resolve(options.out);
  await fs.mkdir(path.dirname(out), { recursive: true });
  await fs.mkdir(out);
  const original = await observePlayerFrame();
  await fs.writeFile(path.join(out, 'original.json'), `${JSON.stringify(original, null, 2)}\n`, { flag: 'wx' });
  let comparison;
  if (options.candidate) {
    comparison = await comparePlayerFrame({ original, candidateDirectory: path.resolve(options.candidate) });
    await fs.writeFile(path.join(out, 'comparison.json'), `${JSON.stringify(comparison, null, 2)}\n`, { flag: 'wx' });
    if (comparison.mismatches.length) process.exitCode = 1;
  }
  console.log(JSON.stringify({ result: comparison?.result ?? original.result,
    routes: original.observations.length, byteFrames: original.observations.reduce((sum, row) => sum + row.frames.length, 0),
    candidateFrames: comparison?.compared, mismatches: comparison?.mismatches.length }));
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  main().catch(error => { console.error(error.stack); process.exitCode = 1; });
}
