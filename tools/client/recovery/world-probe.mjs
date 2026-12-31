import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readFile, mkdir, writeFile } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import os from 'node:os';
import { runtimeLayout as layout } from '../runtime-layout.mjs';
import { webRenderInputs, webInputHash } from './web-render-inputs.mjs';
export { webSchedules } from './web-render-inputs.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const environment = { node: process.version, v8: process.versions.v8,
  platform: process.platform, architecture: process.arch, osRelease: os.release(),
  endianness: os.endianness() };
const functions = { constructWorld: 1514, consumeWorld: 1568, drawEntity: 1558,
  installPlayer: 650, expm1: 392, nextafter: 388 };

function readLeb(bytes, cursor) {
  let result = 0;
  for (let shift = 0; shift < 35; shift += 7) {
    assert(cursor.at < bytes.length, 'Truncated LEB');
    const byte = bytes[cursor.at++];
    result += (byte & 127) * 2 ** shift;
    if (!(byte & 128)) return result;
  }
  throw new Error('Overlong LEB');
}

const leb = value => {
  assert(Number.isSafeInteger(value) && value >= 0 && value <= 0xffffffff);
  const bytes = [];
  do {
    const byte = value & 127;
    value = Math.floor(value / 128);
    bytes.push(byte | (value ? 128 : 0));
  } while (value);
  return Buffer.from(bytes);
};

function sections(bytes) {
  assert.deepEqual(bytes.subarray(0, 8), Buffer.from('0061736d01000000', 'hex'));
  const result = [];
  for (const cursor = { at: 8 }; cursor.at < bytes.length;) {
    const start = cursor.at;
    const id = bytes[cursor.at++];
    const size = readLeb(bytes, cursor), begin = cursor.at, end = begin + size;
    assert(end <= bytes.length);
    result.push({ id, start, begin, end, bytes: bytes.subarray(start, end),
      payload: bytes.subarray(begin, end) });
    cursor.at = end;
  }
  return result;
}

function geometryCapturePrefix(globalIndex) {
  const op = (code, value) => Buffer.concat([Buffer.from([code]), leb(value)]);
  const pointer = () => op(0x23, globalIndex);
  const constant = value => op(0x41, value);
  const local = () => op(0x20, 1);
  const load = offset => Buffer.concat([Buffer.from([0x28, 2]), leb(offset)]);
  const store = offset => Buffer.concat([Buffer.from([0x36, 2]), leb(offset)]);
  const pointCount = () => Buffer.concat([local(), load(260)]);
  const operationCount = () => Buffer.concat([local(), load(304)]);
  const copy = Buffer.from([0xfc, 10, 0, 0]);
  return Buffer.concat([
    pointer(), Buffer.from([0x04, 0x40]),
    pointCount(), constant(256), Buffer.from([0x4b, 0x04, 0x40, 0x00, 0x0b]),
    operationCount(), constant(256), Buffer.from([0x4b, 0x04, 0x40, 0x00, 0x0b]),
    pointer(), pointCount(), store(0),
    pointer(), operationCount(), store(4),
    pointer(), pointer(), load(8), constant(1), Buffer.from([0x6a]), store(8),
    pointer(), constant(16), Buffer.from([0x6a]), local(), load(256),
    pointCount(), constant(8), Buffer.from([0x6c]), copy,
    pointer(), constant(4096), Buffer.from([0x6a]), local(), load(300),
    operationCount(), copy, Buffer.from([0x0b]),
  ]);
}

export async function loadOriginal({ captureGeometry = false, observePlayerRender = false } = {}) {
  const bytes = await readFile(path.join(root, layout.source));
  assert.equal(hash(bytes), layout.wasmSha256, 'Frozen original identity');
  const js = await readFile(path.join(root, 'reference/52618cae/client.js'));
  assert.equal(hash(js), 'bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef',
    'Frozen JS selector contracts');
  const sourceSections = sections(bytes);
  const selectedFunctions = { ...functions, ...(observePlayerRender ? { drawPlayerByte: 870 } : {}) };
  const globalSection = sourceSections.find(section => section.id === 6);
  const globalCount = readLeb(globalSection.payload, { at: 0 });
  const prefix = captureGeometry ? geometryCapturePrefix(globalCount) : null;
  let modifiedBodies = 0;
  const instrumented = Buffer.concat([bytes.subarray(0, 8), ...sourceSections.map(section => {
    if (captureGeometry && section.id === 6) {
      const cursor = { at: 0 }, count = readLeb(section.payload, cursor);
      const payload = Buffer.concat([leb(count + 1), section.payload.subarray(cursor.at),
        Buffer.from([0x7f, 1, 0x41, 0, 0x0b])]);
      return Buffer.concat([Buffer.from([6]), leb(payload.length), payload]);
    }
    if (captureGeometry && section.id === 10) {
      const cursor = { at: 0 }, count = readLeb(section.payload, cursor), bodies = [];
      for (let index = 362; index < 362 + count; ++index) {
        const size = readLeb(section.payload, cursor);
        const body = section.payload.subarray(cursor.at, cursor.at + size);
        cursor.at += size;
        if (index !== 403) { bodies.push(leb(size), body); continue; }
        const locals = { at: 0 }, groups = readLeb(body, locals);
        for (let group = 0; group < groups; ++group) { readLeb(body, locals); ++locals.at; }
        const observed = Buffer.concat([body.subarray(0, locals.at), prefix, body.subarray(locals.at)]);
        bodies.push(leb(observed.length), observed);
        ++modifiedBodies;
      }
      assert.equal(cursor.at, section.payload.length);
      const payload = Buffer.concat([leb(count), ...bodies]);
      return Buffer.concat([Buffer.from([10]), leb(payload.length), payload]);
    }
    if (section.id !== 7) return section.bytes;
    const cursor = { at: 0 }, count = readLeb(section.payload, cursor);
    const additions = Object.entries(selectedFunctions).map(([name, index]) => {
      const encoded = Buffer.from(`observe_${name}`);
      return Buffer.concat([leb(encoded.length), encoded, Buffer.from([0]), leb(index)]);
    });
    if (captureGeometry) {
      const encoded = Buffer.from('observe_geometryCapture');
      additions.push(Buffer.concat([leb(encoded.length), encoded, Buffer.from([3]), leb(globalCount)]));
    }
    const payload = Buffer.concat([leb(count + additions.length),
      section.payload.subarray(cursor.at), ...additions]);
    return Buffer.concat([Buffer.from([7]), leb(payload.length), payload]);
  })]);
  assert.equal(modifiedBodies, captureGeometry ? 1 : 0);
  const changedSections = captureGeometry ? [6, 7, 10] : [7];
  const unchangedSections = sourceSections.filter(s => !changedSections.includes(s.id))
    .map(s => ({ id: s.id, sha256: hash(s.payload) }));
  assert.deepEqual(sections(instrumented).filter(s => !changedSections.includes(s.id))
    .map(s => ({ id: s.id, sha256: hash(s.payload) })), unchangedSections);
  const module = await WebAssembly.compile(instrumented);
  const importedFunctions = WebAssembly.Module.imports(module).filter(entry => entry.kind === 'function').length;
  const code = sourceSections.find(section => section.id === 10), cursor = { at: code.begin };
  const count = readLeb(bytes, cursor), originFunctions = [];
  for (let index = importedFunctions; index < importedFunctions + count; ++index) {
    const size = readLeb(bytes, cursor);
    if ([...Object.values(selectedFunctions), ...(captureGeometry ? [403] : [])].includes(index)) {
      originFunctions.push({ function: index, fileOffset: cursor.at, bytes: size,
        sha256: hash(bytes.subarray(cursor.at, cursor.at + size)) });
    }
    cursor.at += size;
  }
  assert.equal(cursor.at, code.end);
  assert.equal(originFunctions.length, Object.keys(selectedFunctions).length + Number(captureGeometry));
  return { module, unchangedSections, originFunctions,
    instrumentation: captureGeometry ? {
      kind: 'read-only-path-copy-before-f403', function: 403,
      prefixSha256: hash(prefix), prefixHex: prefix.toString('hex'),
      appendedGlobal: globalCount, maximumPoints: 256, maximumOperations: 256,
      originalInstructionsPreserved: true,
      effects: 'Bulk-copies input path into a separately allocated diagnostic buffer; no host callback.',
    } : { kind: 'exports-only' },
    driverSha256: hash(await readFile(fileURLToPath(import.meta.url))),
    driverDependencies: await Promise.all(['tools/client/runtime-layout.mjs',
      'tools/client/recovery/web-render-inputs.mjs'].map(async file => ({
      path: file, sha256: hash(await readFile(path.join(root, file))),
    }))),
    jsSha256: hash(js),
    instrumentedSha256: hash(instrumented) };
}

const inertSelectors = new Set([4614215, 4614309, 4614591, 4632807, 4624956, 4625006,
  4626668, 4626717, 4626764, 4626812, 4632879, 4633018]);

export async function makeWorld(module, { hostImport } = {}) {
  let e;
  const calls = [], imports = {};
  for (const item of WebAssembly.Module.imports(module)) {
    assert.equal(item.kind, 'function');
    imports[item.module] ??= {};
    imports[item.module][item.name] = (...args) => {
      calls.push({ name: `${item.module}.${item.name}`, args });
      if (item.module === 'a' && item.name === 'Ka') {
        new Uint8Array(e.Nf.buffer).copyWithin(args[0], args[1], args[1] + args[2]);
        return 0;
      }
      if (item.module === 'a' && item.name === 'Ga' && args[1] === 4) {
        new DataView(e.Nf.buffer).setUint32(args[0], 1337, true);
        return 0;
      }
      if (item.module === 'a' && item.name === 'a' && args[0] === 4632952) {
        const language = Buffer.from('en-US\0'), address = e.Qf(language.length);
        new Uint8Array(e.Nf.buffer).set(language, address);
        return address;
      }
      if (item.module === 'a' && ['a', 'c'].includes(item.name) && inertSelectors.has(args[0])) {
        return 0;
      }
      if (hostImport) {
        const value = hostImport({ module: item.module, name: item.name, args, exports: e });
        if (value !== undefined) return value;
      }
      throw new Error(`Undeclared import ${item.module}.${item.name} ${JSON.stringify(args)}`);
    };
  }
  ({ exports: e } = await WebAssembly.instantiate(module, imports));
  const view = () => new DataView(e.Nf.buffer);
  const get = at => view().getUint32(at, true);
  const put = (at, value) => view().setUint32(at, value, true);
  const alloc = size => {
    const at = e.Qf(size);
    assert(at > 0 && at + size <= e.Nf.buffer.byteLength);
    new Uint8Array(e.Nf.buffer).fill(0, at, at + size);
    return at;
  };
  const world = alloc(65536), renderer = alloc(65536);
  e.observe_constructWorld(world + 8);
  put(world + 1396, renderer);
  // The shipped monotonic-clock override is an explicit subsystem precondition.
  view().setUint8(6236056, 1);
  view().setFloat64(6236048, 1000, true);
  let tick = 0;
  const enqueue = (records, { deleted = [], clock = null } = {}) => {
    const deletedHandles = deleted.map(handle => {
      assert(Number.isSafeInteger(handle) && handle >= 0 && handle <= 0xffffffff);
      const bytes = Buffer.alloc(4);
      bytes.writeUInt32LE(((handle << 17) | (handle >>> 15)) >>> 0);
      return bytes;
    });
    const body = Buffer.concat([leb(deleted.length), Buffer.from([0]), ...deletedHandles,
      Buffer.from([0]), ...records, Buffer.alloc(4)]);
    const packet = Buffer.concat([leb(++tick), leb(0), leb(body.length), body, Buffer.alloc(6)]);
    const queue = alloc(12), data = alloc(packet.length + 1);
    new Uint8Array(e.Nf.buffer).set(packet, data);
    put(queue, data); put(queue + 4, packet.length);
    put(queue + 8, (0x80000000 | (packet.length + 1)) >>> 0);
    put(world + 1840, 1); put(world + 1844, 1); put(world + 1848, queue);
    view().setUint8(world + 1864, 0);
    if (clock !== null) view().setFloat64(6236048, clock, true);
    e.observe_consumeWorld(world);
    assert.equal(get(world + 1840), 0, 'Original queue consumption');
    return packet.toString('hex');
  };
  const entity = handle => get(world + 1512 + ((handle >>> 7) & 252)) + (handle & 511) * 408;
  return { e, world, renderer, view, get, put, alloc, enqueue, entity, calls };
}

function fixed(method, value, size) {
  const bytes = Buffer.alloc(size);
  bytes[method](value);
  return bytes;
}
const byte = value => Buffer.from([value]);
const u32 = value => fixed('writeUInt32LE', ((value << 17) | (value >>> 15)) >>> 0, 4);
const f32 = value => fixed('writeFloatLE', value, 4);
const indexed = rows => {
  let previous = 0;
  return Buffer.concat([...rows.flatMap(([field, value]) => {
    assert(field > previous);
    const delta = leb((field - previous) ^ 1);
    previous = field;
    return [delta, value];
  }), leb(1)]);
};
const full = (handle, arriving = false) => Buffer.concat([
  u32(handle), byte(203 ^ 1 ^ (arriving ? 128 : 0)),
  indexed([[4, Buffer.alloc(0)], [7, Buffer.alloc(0)]]),
  byte(3), f32(25.5), f32(-456.75), f32(123.25), u32(0), Buffer.alloc(2),
]);
const sparse = (handle, rows) => Buffer.concat([u32(handle), byte(203), byte(1), indexed(rows)]);
export async function probePlayerByte() {
  const original = await loadOriginal(), state = await makeWorld(original.module);
  const { e, view, get, enqueue, entity } = state, handle = 32769, sentinel = 32770;
  const initialPacket = enqueue([full(handle), full(sentinel)]);
  const observations = [];
  const capture = name => {
    const component = get(entity(handle) + 68);
    assert(component > 0);
    return { name, byte: view().getUint8(component + 16),
      gaze: view().getUint8(component + 15), flags: get(component + 20),
      componentBytes: Buffer.from(new Uint8Array(e.Nf.buffer, component + 12, 12)).toString('hex'),
      sentinelX: view().getFloat32(get(entity(sentinel) + 84) + 12, true) };
  };
  const firstPacket = enqueue([sparse(handle, [[7, byte(173)]])]);
  observations.push({ ...capture('install'), packetHex: firstPacket });
  assert.equal(observations.at(-1).byte, 173);
  const absentPacket = enqueue([sparse(sentinel, [[7, byte(91)]])]);
  observations.push({ ...capture('absent-retains'), packetHex: absentPacket });
  assert.equal(observations.at(-1).byte, 173);
  for (let value = 0; value < 256; ++value) {
    const component = get(entity(handle) + 68);
    const before = Buffer.from(new Uint8Array(e.Nf.buffer, component, 408));
    const gaze = (value + 37) & 255, flags = 0x123400 | value;
    const packetHex = enqueue([sparse(handle, [[6, byte(gaze)], [7, byte(value)], [8, leb(flags)]]),
      sparse(sentinel, [[7, byte(value ^ 255)]])]);
    const observation = capture(`byte-${value}`);
    assert.equal(observation.byte, value, 'Entire u8 domain is stored verbatim');
    assert.equal(observation.gaze, gaze, 'Preceding field retains byte alignment');
    assert.equal(observation.flags, flags, 'Following varuint retains byte alignment');
    const after = new Uint8Array(e.Nf.buffer, component, 408);
    const changedOffsets = Array.from(after.keys()).filter(offset => before[offset] !== after[offset]);
    assert(changedOffsets.every(offset => [15, 16, 20, 21, 22, 23].includes(offset)),
      'Unrelated player members are unchanged');
    const sentinelComponent = get(entity(sentinel) + 68);
    assert.equal(view().getUint8(sentinelComponent + 16), value ^ 255,
      'Following sparse record is decoded independently');
    observations.push({ ...observation, packetHex, sentinelByte: value ^ 255, changedOffsets });
  }
  return { schema: 'client.world-subsystem-observation/1', caseId: 'player-sparse-byte',
    build: layout.buildHash, originalSha256: layout.wasmSha256,
    mode: 'original-subsystem', source: layout.source, functions,
    unchangedSections: original.unchangedSections, originFunctions: original.originFunctions,
    driverSha256: original.driverSha256, instrumentedSha256: original.instrumentedSha256,
    environment, driverDependencies: original.driverDependencies, jsSha256: original.jsSha256,
    initialPacket, observations, imports: state.calls,
    result: 'observed-not-accepted',
    gaps: ['All aliases and downstream consumers of player+16 are not yet proven.',
      'Full-record counterpart, component destruction/reuse and viewpoint changes remain unverified.',
      'The internal byte/bit reader cursor still needs an independent observation.',
      'No candidate world decoder, browser session or pixel comparison is claimed.'] };
}

export async function probeWebArrival({ captureGeometry = false, rootTranslation = [0, 0] } = {}) {
  const fixture = webRenderInputs(rootTranslation);
  const original = await loadOriginal({ captureGeometry }), observations = [];
  for (const { arriving, value, scheduleName, schedule } of fixture.scenarios) {
        const state = await makeWorld(original.module), { view, get, put, alloc, e } = state;
        const captureBuffer = alloc(8192);
        if (captureGeometry) e.observe_geometryCapture.value = captureBuffer;
        const handle = 32769;
        const packetHex = state.enqueue([full(handle, arriving),
          sparse(handle, [[27, byte(2)], [28, byte(8)], [60, byte(value)]])]);
        const owner = get(state.entity(handle));
        const count = get(owner + 756), entries = get(owner + 764);
        assert.equal(count, 1, 'Original Web component installation');
        const component = get(entries);
        assert.equal(view().getUint8(component + 12), value);
        const nativeArriving = Boolean(view().getUint8(state.entity(handle) + 56) & 1);
        assert.equal(nativeArriving, arriving, 'Full header reaches the native arrival flag');
        const style = get(state.entity(handle) + 80);
        assert(style > 0);
        view().setUint8(style + 24, 1);
        const context = alloc(272), system = state.world + 24936;
        put(state.world, state.world);
        for (const [offset, number] of [[32, -10000], [36, -10000], [40, 20000], [44, 20000]]) {
          view().setFloat32(system + offset, number, true);
        }
        const frames = [];
        for (const [frame, dt] of schedule.entries()) {
          new Uint8Array(e.Nf.buffer).fill(0, context, context + 272);
          for (const offset of [0, 12, 24, 36]) view().setFloat32(context + offset, 1, true);
          view().setFloat32(context + 16, rootTranslation[0], true);
          view().setFloat32(context + 20, rootTranslation[1], true);
          view().setFloat64(context + 168, fixture.parentAlpha, true);
          put(layout.globals.canvasCommandBytes, 0);
          e.observe_drawEntity(system, context, state.entity(handle), dt);
          const commandBytes = get(layout.globals.canvasCommandBytes);
          const commands = Buffer.from(new Uint8Array(e.Nf.buffer,
            get(layout.globals.canvasCommands), commandBytes));
          const geometry = captureGeometry && get(captureBuffer + 8) ? {
            copies: get(captureBuffer + 8), pointCount: get(captureBuffer),
            operationCount: get(captureBuffer + 4),
            pointsHex: Buffer.from(new Uint8Array(e.Nf.buffer, captureBuffer + 16,
              get(captureBuffer) * 8)).toString('hex'),
            operationsHex: Buffer.from(new Uint8Array(e.Nf.buffer, captureBuffer + 4096,
              get(captureBuffer + 4))).toString('hex'),
          } : null;
          frames.push({ frame, dt, progressBits: get(component + 20),
            progress: view().getFloat32(component + 20, true),
            commandBytes, commandSha256: hash(commands), commandsHex: commands.toString('hex'),
            ...(captureGeometry ? { geometry } : {}) });
        }
        observations.push({ arriving, value, scheduleName, schedule, packetHex, nativeArriving,
          preconditions: { styleVisible: true, clockMilliseconds: 1000, rootTranslation },
          frames, imports: state.calls });
  }
  return { schema: 'client.world-subsystem-observation/1', caseId: 'web-arrival',
    build: layout.buildHash, originalSha256: layout.wasmSha256, mode: 'original-subsystem',
    functions, unchangedSections: original.unchangedSections, originFunctions: original.originFunctions,
    instrumentation: original.instrumentation,
    driverSha256: original.driverSha256,
    environment, driverDependencies: original.driverDependencies, jsSha256: original.jsSha256,
    inputFixture: fixture, inputFixtureSha256: webInputHash(fixture),
    instrumentedSha256: original.instrumentedSha256, observations, result: 'observed-not-accepted',
    gaps: ['Subsystem state uses explicit internal preconditions, not a natural browser entry.',
      'No original JS command interpretation, offscreen layer pixels or screenshot is observed.',
      'Candidate rendering, deletion/reuse and full animation/environment matrix remain unverified.'] };
}

async function main() {
  const args = process.argv.slice(2);
  if (args.length === 1 && args[0] === '--help') {
    console.log('Usage: node tools/client/recovery/world-probe.mjs --case <player-sparse-byte|web-arrival> --out <new-dir> [--capture-geometry] [--root-translation X,Y]');
    return;
  }
  const values = new Map();
  for (let index = 0; index < args.length; ++index) {
    const key = args[index];
    assert(['--case', '--out', '--capture-geometry', '--root-translation'].includes(key), `Unknown option ${key}`);
    assert(!values.has(key), `Duplicate option ${key}`);
    if (key === '--capture-geometry') values.set(key, true);
    else {
      const value = args[++index];
      assert(value && !value.startsWith('--'), `Missing option value ${key}`);
      values.set(key, value);
    }
  }
  assert(['player-sparse-byte', 'web-arrival'].includes(values.get('--case')), 'Unknown case');
  assert(values.has('--out'), 'Missing output directory');
  assert(values.get('--case') === 'web-arrival' ||
    !values.has('--capture-geometry') && !values.has('--root-translation'),
  'Web options are invalid for the player probe');
  const rootTranslation = values.has('--root-translation')
    ? values.get('--root-translation').split(',').map(Number) : [0, 0];
  const out = path.resolve(values.get('--out'));
  await mkdir(path.dirname(out), { recursive: true });
  await mkdir(out);
  const report = await (values.get('--case') === 'player-sparse-byte' ? probePlayerByte()
    : probeWebArrival({ captureGeometry: values.has('--capture-geometry'), rootTranslation }));
  await writeFile(path.join(out, 'observations.json'), JSON.stringify(report, null, 2) + '\n');
  console.log(`${report.caseId}: ${report.result}; ${report.gaps.length} open obligations; ${out}`);
}
if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  await main();
}
