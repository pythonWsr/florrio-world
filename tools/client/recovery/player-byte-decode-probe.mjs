import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { openCandidate } from './candidate-runner.mjs';
import { addFunctionExports, sections } from './original-runner.mjs';
import { loadOriginal, makeWorld } from './world-probe.mjs';
import { drawCase, memoryDriver as renderDriver } from './player-render-probe.mjs';
import { runtimeLayout as layout } from '../runtime-layout.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../..');
const sha256 = bytes => createHash('sha256').update(bytes).digest('hex');
const environment = { node: process.version, v8: process.versions.v8,
  platform: process.platform, architecture: process.arch, osRelease: os.release(),
  endianness: os.endianness() };
const byte = value => Buffer.from([value]);
const fixed = value => { const result = Buffer.alloc(4); result.writeUInt32LE(value >>> 0); return result; };
const handleBytes = value => fixed((value << 17) | (value >>> 15));
const leb = value => {
  assert(Number.isInteger(value) && value >= 0 && value <= 0xffffffff);
  const result = [];
  do {
    const part = value & 127;
    value = Math.floor(value / 128);
    result.push(part | (value ? 128 : 0));
  } while (value);
  return Buffer.from(result);
};
const indexed = rows => {
  let previous = 0;
  return Buffer.concat([...rows.flatMap(([field, value]) => {
    assert(field > previous);
    const delta = leb((field - previous) ^ 1);
    previous = field;
    return [delta, value];
  }), byte(1)]);
};
const prefix = (first, second, gaze, value, flags) =>
  Buffer.concat([leb(first), leb(second), byte(gaze), byte(value), leb(flags)]);
const full = (handle, fields) =>
  Buffer.concat([handleBytes(handle), byte(203 ^ 1 ^ 16), fixed(2), fields]);
const sparse = (handle, fields) =>
  Buffer.concat([handleBytes(handle), byte(203), byte(1), fields]);

function readLeb(bytes, cursor) {
  let value = 0;
  for (let shift = 0; shift <= 28; shift += 7) {
    assert(cursor.at < bytes.length, 'Truncated Wasm integer');
    const part = bytes[cursor.at++];
    value += (part & 127) * 2 ** shift;
    if (!(part & 128)) return value;
  }
  throw new Error('Oversized Wasm integer');
}

async function readerOriginal() {
  const bytes = await fs.readFile(path.join(root, layout.source));
  assert.equal(sha256(bytes), layout.wasmSha256);
  const patched = addFunctionExports(bytes, { observe_signed_reader: 1234 });
  const module = await WebAssembly.compile(patched.bytes), imports = {};
  for (const item of WebAssembly.Module.imports(module)) {
    assert.equal(item.kind, 'function');
    imports[item.module] ??= {};
    imports[item.module][item.name] = () => { throw new Error(`Unexpected reader import ${item.module}.${item.name}`); };
  }
  const instance = await WebAssembly.instantiate(module, imports);
  const imported = WebAssembly.Module.imports(module).length;
  const code = sections(bytes).find(section => section.id === 10), cursor = { at: code.payload };
  const count = readLeb(bytes, cursor);
  const origins = new Map();
  for (let index = imported; index < imported + count; ++index) {
    const length = readLeb(bytes, cursor);
    if ([1234, 1568, 6870].includes(index)) origins.set(index, {
      identity: { function: index, fileOffset: cursor.at, bytes: length,
        sha256: sha256(bytes.subarray(cursor.at, cursor.at + length)) },
      body: bytes.subarray(cursor.at, cursor.at + length) });
    cursor.at += length;
  }
  assert.equal(cursor.at, code.end);
  assert.equal(origins.size, 3);
  const exportSection = sections(bytes).find(section => section.id === 7);
  const exportsCursor = { at: exportSection.payload }, exportsCount = readLeb(bytes, exportsCursor);
  let stackGetterIndex;
  for (let index = 0; index < exportsCount; ++index) {
    const length = readLeb(bytes, exportsCursor);
    const name = bytes.subarray(exportsCursor.at, exportsCursor.at + length).toString('utf8');
    exportsCursor.at += length;
    const kind = bytes[exportsCursor.at++], exportedIndex = readLeb(bytes, exportsCursor);
    if (name === 'zg') { assert.equal(kind, 0); stackGetterIndex = exportedIndex; }
  }
  assert.equal(exportsCursor.at, exportSection.end);
  assert.equal(stackGetterIndex, 6870);
  assert.equal(origins.get(6870).body.toString('hex'), '0023000b', 'Unchanged stack-pointer getter');
  const frameBody = origins.get(1568).body, instructions = { at: 0 };
  const localGroups = readLeb(frameBody, instructions);
  for (let group = 0; group < localGroups; ++group) {
    readLeb(frameBody, instructions);
    ++instructions.at;
  }
  const allocationBytesHex = frameBody.subarray(instructions.at, instructions.at + 9).toString('hex');
  assert.equal(allocationBytesHex, '230041306b22032400', 'Original allocates a 48-byte frame in local 3');
  return { exports: instance.exports, transformation: patched.transformation,
    originFunction: origins.get(1234).identity,
    readerFrame: { function: origins.get(1568).identity, stackPointerFunction: origins.get(6870).identity,
      stackPointerExport: 'zg', stackPointerBodyHex: origins.get(6870).body.toString('hex'),
      allocationBytesHex, frameBytes: 48, offsets: { data: 0, length: 4, cursor: 8, bitCursor: 12 } } };
}

function driver(exports) {
  const heap = new Uint8Array(exports.Nf.buffer), view = new DataView(heap.buffer);
  const alloc = size => {
    const at = exports.Qf(size);
    assert(at > 0 && at + size <= heap.length);
    heap.fill(0, at, at + size);
    return at;
  };
  const input = alloc(65544) + 4, reader = alloc(16), component = alloc(408);
  const get = (at, offset = 0) => view.getUint32(at + offset, true);
  const put = (at, offset, value) => view.setUint32(at + offset, value >>> 0, true);
  const hex = (at, bytes) => Buffer.from(heap.subarray(at, at + bytes)).toString('hex');
  return {
    byte() { return heap[component + 16]; },
    fields(row) {
      assert(['prefix', 'sparse', 'reset'].includes(row.operation), 'Unknown field operation');
      assert(/^[0-9a-f]{24}$/.test(row.before), 'Malformed component prefix');
      assert(/^(?:[0-9a-f]{2})*$/.test(row.fieldsHex), 'Malformed field group');
      const bytes = Buffer.from(row.fieldsHex, 'hex');
      assert(bytes.length < 65536);
      heap.fill(0, component, component + 408);
      heap.set(Buffer.from(row.before, 'hex'), component + 12);
      heap.set(bytes, input);
      put(reader, 0, input); put(reader, 4, bytes.length);
      put(reader, 8, 0); put(reader, 12, 0);
      let status = 0;
      if (row.operation === 'reset') exports.player_byte_reset_fields(component);
      else if (row.operation === 'prefix') exports.player_byte_decode_prefix(reader, component);
      else status = exports.player_byte_decode_sparse(reader, component);
      return { after: hex(component + 12, 12), consumed: get(reader, 8),
        bitCursor: get(reader, 12), status };
    },
    variable(row, original) {
      assert(/^(?:[0-9a-f]{2})*$/.test(row.inputHex), 'Malformed reader input');
      for (const key of ['length', 'cursor', 'bitCursor']) {
        assert(Number.isInteger(row[key]) && row[key] >= 0 && row[key] <= 0xffffffff,
          'Invalid reader state');
      }
      const bytes = Buffer.from(row.inputHex, 'hex');
      assert(bytes.length < 65536 && row.length <= bytes.length, 'Reader length exceeds supplied bytes');
      heap.fill(0, input - 4, input + bytes.length + 4);
      heap.set(bytes, input);
      heap[input - 1] = 42;
      let data = input;
      if (row.failure === 'data-oob') {
        data = heap.length - 1;
        heap[data] = 128;
      } else if (row.failure === 'data-wrap') data = 0xffffffff;
      else assert(!row.failure, 'Unknown reader failure mode');
      put(reader, 0, data); put(reader, 4, row.length);
      put(reader, 8, row.cursor); put(reader, 12, row.bitCursor);
      let value = null, trapped = false;
      try {
        if (original) {
          const signed = exports.observe_signed_reader(reader);
          value = ((signed << 1) ^ (signed >> 31)) >>> 0;
        } else value = exports.player_byte_read_u32(reader) >>> 0;
      } catch (error) {
        if (!(error instanceof WebAssembly.RuntimeError)) throw error;
        trapped = true;
      }
      return { value, trapped, cursor: get(reader, 8), bitCursor: get(reader, 12) };
    },
  };
}

export function playerByteReaderCases() {
  const result = [];
  const values = [0, 1, 127, 128, 255, 16383, 16384, 2097151, 2097152,
    0x0fffffff, 0x10000000, 0xffffffff];
  const payloads = values.map(value => ({ name: `u32-${value}`, bytes: leb(value) }));
  for (const bytes of ['8080808080', 'ffffffff7f', 'ffffffff80', '808080808001', 'ffffffffffff']) {
    payloads.push({ name: `raw-${bytes}`, bytes: Buffer.from(bytes, 'hex') });
  }
  for (const payload of payloads) for (const bitCursor of [0, 1, 7, 0xffffffff]) {
    const bytes = Buffer.concat([bitCursor ? byte(0xcc) : Buffer.alloc(0), payload.bytes]);
    for (let length = 0; length <= bytes.length; ++length) {
      result.push({ name: `${payload.name}/bits-${bitCursor}/length-${length}`,
        inputHex: bytes.toString('hex'), length, cursor: 0, bitCursor });
    }
  }
  result.push({ name: 'cursor-u32-wrap', inputHex: '00', length: 0, cursor: 0xffffffff, bitCursor: 0 });
  result.push({ name: 'aligned-cursor-wrap', inputHex: '2a', length: 1, cursor: 0xffffffff, bitCursor: 1 });
  result.push({ name: 'data-wrap', inputHex: '0000', length: 2, cursor: 1,
    bitCursor: 0, failure: 'data-wrap' });
  result.push({ name: 'data-oob', inputHex: '8000', length: 2, cursor: 0,
    bitCursor: 0, failure: 'data-oob' });
  return result;
}

export async function observePlayerByteDecode() {
  const original = await loadOriginal({ observePlayerRender: true }), state = await makeWorld(original.module);
  const { e, get, view, enqueue, entity, put, alloc } = state;
  const render = renderDriver({ ...e, observe_player_byte_render: e.observe_drawPlayerByte }, true);
  const handle = 32769, sentinel = 32770;
  const observations = [];
  const component = () => get(entity(handle) + 68);
  const snapshot = pointer => Buffer.from(new Uint8Array(e.Nf.buffer, pointer + 12, 12)).toString('hex');
  const fieldCase = (name, operation, fields, sentinelFields) => {
    const before = snapshot(component());
    const stack = e.zg();
    const packetHex = enqueue([
      operation === 'prefix' ? full(handle, fields) : sparse(handle, fields),
      operation === 'prefix' ? full(sentinel, sentinelFields) : sparse(sentinel, sentinelFields),
    ]);
    assert.equal(e.zg(), stack, 'Original stack pointer is restored');
    const packetReader = { length: get(stack - 48 + 4), cursor: get(stack - 48 + 8),
      bitCursor: get(stack - 48 + 12) };
    assert.equal(packetReader.length, packetHex.length / 2);
    assert.equal(packetReader.cursor, packetHex.length / 2 - 1);
    assert.equal(packetReader.bitCursor, 0);
    const after = snapshot(component()), sentinelAfter = snapshot(get(entity(sentinel) + 68));
    const renderBridge = [true, false].map(ready => {
      const input = drawCase(`${name}/ready-${ready}`, { value: view().getUint8(component() + 16) });
      input.position.ready = ready;
      return render.execute(input);
    });
    observations.push({ name, operation, fieldsHex: fields.toString('hex'), before, after,
      expectedConsumedBytes: fields.length, bitCursor: 0, status: 0, packetHex, packetReader,
      sentinelFieldsHex: sentinelFields.toString('hex'), sentinelAfter, renderBridge });
  };
  const initialPacket = enqueue([full(handle, prefix(1, 0, 0, 173, 0)),
    full(sentinel, prefix(1, 0, 0, 91, 0))]);
  for (let value = 0; value < 256; ++value) {
    const fields = prefix((value * 257) >>> 0, value * 129, (value + 37) & 255, value,
      (0xfedc0000 | value) >>> 0);
    const next = prefix(65535 - value, value + 128, value ^ 255, (value + 13) & 255,
      (0x12340000 | value) >>> 0);
    fieldCase(`full-byte-${value}`, 'prefix', fields, next);
    assert.equal(view().getUint8(component() + 16), value);
    assert.equal(view().getUint8(get(entity(sentinel) + 68) + 16), (value + 13) & 255);
  }
  for (let value = 0; value < 256; ++value) {
    const fields = indexed([[6, byte((value + 37) & 255)], [7, byte(value)],
      [8, leb((0x81234500 | value) >>> 0)]]);
    const next = indexed([[6, byte((value + 73) & 255)], [7, byte(value ^ 255)],
      [8, leb((0xfedcba00 | value) >>> 0)]]);
    fieldCase(`sparse-byte-${value}`, 'sparse', fields, next);
    assert.equal(view().getUint8(component() + 16), value);
    assert.equal(view().getUint8(get(entity(sentinel) + 68) + 16), value ^ 255);
  }
  const retained = view().getUint8(component() + 16);
  fieldCase('absent-field-7-retains', 'sparse',
    indexed([[6, byte(31)], [8, leb(0xffffffff)]]), indexed([[7, byte(73)]]));
  fieldCase('empty-field-list-retains', 'sparse', indexed([]), indexed([[7, byte(9)]]));
  assert.equal(view().getUint8(component() + 16), retained);
  for (const value of [0, 127, 128, 16383, 16384, 2097151, 2097152, 0x0fffffff, 0xffffffff]) {
    fieldCase(`full-varuint-${value}`, 'prefix', prefix(value, value, 37, 9, value),
      prefix((value ^ 0x7fffffff) >>> 0, value, 91, 10, value));
  }
  const existing = component(), beforeExisting = snapshot(existing);
  assert.equal(e.observe_installPlayer(entity(handle)), existing);
  assert.equal(snapshot(existing), beforeExisting, 'Existing installation retains fields');
  // Isolate the intake side of the native free-pointer pool. Entity deletion is not simulated.
  const nativeRoot = get(entity(handle)), freeList = alloc(4), replacement = alloc(408);
  new Uint8Array(e.Nf.buffer).fill(0xa5, existing + 12, existing + 24);
  const before = snapshot(existing);
  put(entity(handle) + 68, 0);
  put(nativeRoot + 84, 0);
  put(freeList, existing); put(nativeRoot + 68, 1); put(nativeRoot + 76, freeList);
  put(replacement, nativeRoot);
  const reused = e.observe_installPlayer(replacement);
  assert.equal(reused, existing, 'Original constructor consumes the supplied pooled pointer');
  assert.equal(view().getUint8(reused + 16), 0, 'Native reuse initializes this byte');
  const after = snapshot(reused);
  const renderBridge = [true, false].map(ready => {
    const input = drawCase(`controlled-pool-intake-reset/ready-${ready}`, { value: view().getUint8(reused + 16) });
    input.position.ready = ready;
    return render.execute(input);
  });
  observations.push({ name: 'controlled-pool-intake-reset', operation: 'reset', fieldsHex: '', before,
    after, expectedConsumedBytes: 0, bitCursor: 0, status: 0, renderBridge });
  const reader = await readerOriginal(), raw = driver(reader.exports);
  const readerCases = playerByteReaderCases().map(input => ({ input, output: raw.variable(input, true) }));
  return { schema: 'client.player-byte-decode-observation/1', build: layout.buildHash,
    originalSha256: layout.wasmSha256, jsSha256: original.jsSha256,
    world: { originFunctions: original.originFunctions, unchangedSections: original.unchangedSections,
      instrumentedSha256: original.instrumentedSha256, instrumentation: original.instrumentation,
      imports: state.calls, initialPacket, readerFrame: reader.readerFrame,
      cursorObservation: 'Existing zg/f6870 only reads global 0. Unchanged f1568 allocates 48 bytes; after enqueue returns, only zg is called before the frame is read, so no intervening Wasm call writes that stack frame. Packet cursor is directly observed; individual field-group consumption is inferred from the following record and expected byte length.' },
    reader: { originFunction: reader.originFunction, transformation: reader.transformation,
      resultMapping: 'Invert the original f1234 final zigzag bijection to compare its unchanged u32 reader.' },
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    driverDependencies: await Promise.all(['world-probe.mjs', 'original-runner.mjs', 'candidate-runner.mjs',
      'player-render-probe.mjs']
      .map(async name => ({ path: `tools/client/recovery/${name}`,
        sha256: sha256(await fs.readFile(new URL(name, import.meta.url))) }))),
    environment, observations, readerCases,
    renderBridge: { mode: 'explicit-observer-byte-to-f870', function: 870,
      cases: observations.reduce((count, row) => count + row.renderBridge.length, 0),
      contract: 'After decoding, JavaScript reads player+16 and explicitly passes that byte into f870 on independently prepared render objects; this is not the natural f2242 frame route.' },
    result: 'observed-not-accepted',
    gaps: [
      'Candidate prefix is the five base player members only; optional flag-2 sections and the world envelope are not implemented.',
      'Only sparse fields 6, 7 and 8 are implemented; unknown fields return a candidate-only unsupported-field boundary.',
      'The free-pointer experiment controls constructor intake and does not execute original entity deletion.',
      'All field aliases, viewpoint selection, full frames and browser pixels remain unverified; P2 is not accepted.',
    ] };
}

export async function comparePlayerByteDecode(original, candidateDirectory) {
  assert.equal(original.schema, 'client.player-byte-decode-observation/1');
  assert.equal(original.build, layout.buildHash);
  assert.equal(original.originalSha256, layout.wasmSha256);
  assert.equal(original.world.instrumentation.kind, 'exports-only');
  const [worldIdentity, readerIdentity] = await Promise.all([
    loadOriginal({ observePlayerRender: true }), readerOriginal()]);
  assert.equal(original.jsSha256, worldIdentity.jsSha256);
  assert.deepEqual(original.world.originFunctions, worldIdentity.originFunctions);
  assert.deepEqual(original.world.unchangedSections, worldIdentity.unchangedSections);
  assert.equal(original.world.instrumentedSha256, worldIdentity.instrumentedSha256);
  assert.deepEqual(original.world.readerFrame, readerIdentity.readerFrame);
  assert.deepEqual(original.reader.originFunction, readerIdentity.originFunction);
  assert.deepEqual(original.reader.transformation, readerIdentity.transformation);
  assert(original.observations.length > 0 && original.readerCases.length > 0, 'Empty evidence cases');
  const candidate = await openCandidate(candidateDirectory);
  assert.equal(original.renderBridge.mode, 'explicit-observer-byte-to-f870');
  assert.equal(original.renderBridge.function, 870);
  const run = driver(candidate.exports), render = renderDriver(candidate.exports, false), differences = [];
  let bridgeCases = 0;
  for (const row of original.observations) {
    const expected = { after: row.after, consumed: row.expectedConsumedBytes,
      bitCursor: row.bitCursor, status: row.status };
    const actual = run.fields(row);
    if (JSON.stringify(actual) !== JSON.stringify(expected)) differences.push({ name: row.name, expected, actual });
    assert(Array.isArray(row.renderBridge) && row.renderBridge.length === 2, 'Missing render bridge cases');
    for (const rendered of row.renderBridge) {
      const actualRender = render.execute({ ...rendered.input, value: run.byte() });
      ++bridgeCases;
      for (const field of ['trap', 'commandBytes', 'commandsHex', 'state']) {
        if (JSON.stringify(actualRender[field]) !== JSON.stringify(rendered[field])) {
          differences.push({ name: rendered.name, field, expected: rendered[field], actual: actualRender[field] });
        }
      }
    }
  }
  for (const row of original.readerCases) {
    const actual = run.variable(row.input, false);
    if (JSON.stringify(actual) !== JSON.stringify(row.output)) {
      differences.push({ name: row.input.name, expected: row.output, actual });
    }
  }
  return { schema: 'client.player-byte-decode-comparison/1', build: layout.buildHash,
    originalSha256: layout.wasmSha256, candidateSha256: candidate.manifest.wasm.sha256,
    candidateConfiguration: candidate.manifest.configuration, fieldCases: original.observations.length,
    readerCases: original.readerCases.length, bridgeCases, bridgeMode: original.renderBridge.mode,
    differences, exact: differences.length === 0,
    result: differences.length ? 'different' : 'compared-not-accepted', gaps: original.gaps };
}

async function main() {
  const options = {};
  for (let index = 2; index < process.argv.length; ++index) {
    const name = process.argv[index];
    assert(['--out', '--candidate'].includes(name), `Unknown argument ${name}`);
    assert(!(name in options), `Duplicate argument ${name}`);
    const value = process.argv[++index];
    assert(value && !value.startsWith('--'), `Missing argument ${name}`);
    options[name] = value;
  }
  assert(options['--out'], '--out is required');
  const output = path.resolve(options['--out']);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.mkdir(output, { recursive: false });
  const original = await observePlayerByteDecode();
  await fs.writeFile(path.join(output, 'original.json'), `${JSON.stringify(original, null, 2)}\n`);
  const comparison = options['--candidate']
    ? await comparePlayerByteDecode(original, options['--candidate']) : null;
  if (comparison) await fs.writeFile(path.join(output, 'comparison.json'), `${JSON.stringify(comparison, null, 2)}\n`);
  console.log(`Observed ${original.observations.length} player field cases and ${original.readerCases.length} native reader cases` +
    (comparison ? `; ${comparison.differences.length} candidate differences.` : '.'));
  if (comparison && !comparison.exact) process.exitCode = 1;
}

if (process.argv[1] && await fs.realpath(process.argv[1]) === fileURLToPath(import.meta.url)) {
  await main();
}
