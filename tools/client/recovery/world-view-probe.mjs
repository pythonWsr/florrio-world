#!/usr/bin/env node

import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import os from 'node:os';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

import { BUILD, JS_SHA, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports, root } from './original-runner.mjs';
import { makeWorld } from './world-probe.mjs';

const byte = value => Buffer.from([value]);
const fixed = value => {
  const result = Buffer.alloc(4);
  result.writeUInt32LE(value >>> 0);
  return result;
};
const number = value => {
  const result = Buffer.alloc(4);
  result.writeFloatLE(value);
  return result;
};
const handle = value => fixed((value << 17) | (value >>> 15));
const string = value => Buffer.from(`${value}\0`);
const variable = value => {
  const bytes = [];
  do {
    const part = value & 127;
    value >>>= 7;
    bytes.push(part | (value ? 128 : 0));
  } while (value);
  return Buffer.from(bytes);
};
const indexed = rows => {
  let previous = 0;
  return Buffer.concat([...rows.flatMap(([field, value]) => {
    assert(field > previous);
    const tag = variable((field - previous) ^ 1);
    previous = field;
    return [tag, value];
  }), byte(1)]);
};

const originalFields = Object.freeze({
  component: 92, viewCount: 584, viewList: 592,
  follow: 12, deathSource: 24, deathTag: 36, squadInviter: 40,
  cameraX: 56, referenceCount: 80, referenceEntries: 88, guildInvite: 104,
  cameraY: 136, zoom: 160, flags: 164,
});
const ownerHandle = 32769;
const liveHandles = [32770, 65539, 98308];
const emptyEntity = id => Buffer.concat([handle(id), byte(203), byte(1), byte(1)]);
const fullRecord = fields =>
  Buffer.concat([handle(ownerHandle), byte(202), byte(12), byte(1), fields]);
const sparseRecord = fields =>
  Buffer.concat([handle(ownerHandle), byte(203), byte(1), fields]);
const defaultFields = () => Buffer.concat([
  handle(0), byte(0), string(''), byte(0), number(0), variable(0), byte(0),
  number(0), number(1), byte(0),
]);
const distinctFields = () => Buffer.concat([
  handle(liveHandles[0]), byte(1), variable(84), byte(9), byte(0xff),
  string('Inviter'), number(111.25), variable(3),
  handle(liveHandles[0]), handle(0), handle(liveHandles[1]),
  byte(0xfd), string('TAG'), string('Guild'), number(-222.75), number(1.5), byte(7),
]);

export function worldViewCases() {
  const cases = [];
  const add = (name, operation, fields, extra = {}) => cases.push({
    name, operation, fields, baseline: defaultFields(), field: 0, bitCursor: 0, ...extra,
  });
  add('full-defaults', 'full', defaultFields());
  add('full-distinct-owned-fields', 'full', distinctFields());
  add('sparse-all-nine-fields', 'sparse', indexed([
    [44, handle(liveHandles[1])], [45, Buffer.concat([byte(0), string('A literal death source')])],
    [46, Buffer.concat([byte(0xff), string('Long inviter requiring owned allocation')])],
    [47, number(123.5)],
    [48, Buffer.concat([variable(4), indexed([[2, handle(liveHandles[2])], [4, handle(liveHandles[0])]])])],
    [49, Buffer.concat([byte(1), string('long-guild-tag'), string('Long guild name that owns storage')])],
    [50, number(-123.5)], [51, number(2)], [52, byte(4)],
  ]), { baseline: distinctFields() });
  add('sparse-reference-grow-preserves-prefix', 'sparse',
    indexed([[48, Buffer.concat([variable(4), indexed([[4, handle(liveHandles[2])]])])]]),
    { baseline: distinctFields() });
  add('sparse-reference-shrink-preserves-prefix', 'sparse',
    indexed([[48, Buffer.concat([variable(2), byte(1)])]]),
    { baseline: distinctFields() });
  add('sparse-reference-clear', 'sparse', indexed([[48, byte(0)]]),
    { baseline: distinctFields() });
  add('sparse-empty-preserves-state', 'sparse', indexed([]),
    { baseline: distinctFields() });
  add('sparse-optional-clear', 'sparse', indexed([[46, byte(0xfe)], [49, byte(0xfc)]]),
    { baseline: distinctFields() });
  for (const flags of [0, 2, 4, 6, 7, 128, 255]) {
    add(`sparse-flags-${flags}`, 'sparse', indexed([[52, byte(flags)]]));
  }
  for (const bits of [
    0, 0x80000000, 1, 0x007fffff, 0x80000001, 0x807fffff, 0x00800000,
    0x80800000, 0x3f800000, 0xbf800000, 0x7f7fffff, 0xff7fffff,
    0x7f800000, 0xff800000, 0x7fc01234, 0xffc01234,
  ]) {
    add(`sparse-three-floats-${bits.toString(16)}`, 'sparse',
      indexed([[47, fixed(bits)], [50, fixed(bits)], [51, fixed(bits)]]));
  }
  for (const payload of [
    Buffer.concat([byte(0), string('')]),
    Buffer.concat([byte(0), string('source "quotes" and a long owned string')]),
    ...[[0, 0], [1, 0], [84, 9], [85, 0], [1, 10], [256, 5], [257, 2],
      [0xffffffff, 3]].map(([type, rarity]) =>
      Buffer.concat([byte(1), variable(type), ...(type ? [byte(rarity)] : [])])),
    ...[0, 255, 256, 0xffffffff].map(code => Buffer.concat([byte(2), variable(code)])),
    ...[3, 127, 0xffffffff].map(tag => variable(tag)),
  ]) {
    add(`death-source-${payload.toString('hex')}`, 'field', payload, { field: 45,
      baseline: distinctFields(), direct: 'death' });
  }
  const death = Buffer.concat([byte(0), string('truncated string source')]);
  for (let length = 0; length < death.length; ++length) {
    add(`death-string-prefix-${length}`, 'field', death.subarray(0, length),
      { field: 45, baseline: distinctFields(), direct: 'death' });
  }
  for (const payload of [
    Buffer.from([1, 84]), Buffer.from([1, 0x80]), Buffer.from([2, 0x80]),
    Buffer.from([0x80]), Buffer.from([0x80, 0x80, 0x80, 0x80, 0xff]),
  ]) {
    add(`death-truncated-or-overflowing-${payload.toString('hex')}`, 'field', payload,
      { field: 45, baseline: distinctFields(), direct: 'death' });
  }
  for (const [field, direct, payload] of [
    [46, 'squad', Buffer.concat([byte(0xff), string('A long inviter string')])],
    [49, 'guild', Buffer.concat([byte(0xff), string('TAG'), string('Long guild name')])],
  ]) {
    for (let length = 0; length <= payload.length; ++length) {
      add(`${direct}-prefix-${length}`, 'field', payload.subarray(0, length),
        { field, baseline: distinctFields(), direct });
    }
    for (const bitCursor of [1, 5, 6, 7]) {
      add(`${direct}-bit-cursor-${bitCursor}`, 'field',
        Buffer.concat([byte(1 << bitCursor), payload.subarray(1)]),
        { field, bitCursor, baseline: distinctFields(), direct });
    }
  }
  const minimal = defaultFields();
  for (let length = 0; length < minimal.length; ++length) {
    add(`full-default-prefix-${length}`, 'full', minimal.subarray(0, length),
      { truncated: true, baseline: distinctFields() });
  }
  for (const [field, length] of [[44, 3], [47, 3], [50, 2], [51, 1]]) {
    add(`sparse-field-${field}-short-${length}`, 'sparse',
      Buffer.concat([variable(field ^ 1), Buffer.alloc(length, 1)]),
      { truncated: true, baseline: distinctFields() });
  }
  return cases;
}

async function nativeProjection(cases) {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-world-view-'));
  const executable = path.join(directory, 'view-driver');
  try {
    const command = ['-std=c++20', '-O0', '-g', '-Iclient',
      'tests/client/world-view-probe-driver.cpp', 'client/net/world_view_decode.cpp',
      'client/net/packet_reader.cpp', '-o', executable];
    execFileSync('c++', command, { cwd: root, stdio: 'pipe' });
    const input = cases.map(row => [
      row.operation, row.field, row.bitCursor, row.baseline.toString('hex') || '-',
      row.fields.toString('hex') || '-',
    ].join(' ')).join('\n');
    const output = execFileSync(executable, [], { input: `${input}\n`, encoding: 'utf8' });
    return { command: ['c++', ...command.slice(0, -2), '-o', '<temporary-view-driver>'],
      results: output.trim().split('\n').map(line => JSON.parse(line)) };
  } finally {
    await fs.rm(directory, { recursive: true, force: true });
  }
}

function originalDriver(state) {
  const { e, view, get, put, alloc } = state;
  const readString = at => {
    const heap = new Uint8Array(e.Nf.buffer);
    const long = (heap[at + 11] & 128) !== 0;
    const length = long ? get(at + 4) : heap[at + 11];
    const start = long ? get(at) : at;
    return Buffer.from(heap.subarray(start, start + length)).toString('utf8');
  };
  const readHandle = at => {
    const entity = get(at);
    return entity ? get(entity + 28) : 0;
  };
  const component = () => get(state.entity(ownerHandle) + originalFields.component);
  const projection = () => {
    const at = component(), d = at + originalFields.deathSource;
    assert(at > 0);
    const kind = view().getUint8(at + originalFields.deathTag);
    const deathSource = kind === 0 ? { kind, text: readString(d) }
      : kind === 1 ? { kind, type: view().getUint8(d), rarity: view().getUint8(d + 1) }
        : { kind, code: view().getUint8(d) };
    assert(kind <= 2);
    return {
      followHandle: readHandle(at + originalFields.follow), deathSource,
      squadInviter: view().getUint8(at + originalFields.squadInviter + 12)
        ? readString(at + originalFields.squadInviter) : null,
      cameraXBits: get(at + originalFields.cameraX),
      referencedEntities: Array.from({ length: get(at + originalFields.referenceCount) },
        (_, index) => readHandle(get(at + originalFields.referenceEntries) + index * 12)),
      guildInvite: view().getUint8(at + originalFields.guildInvite + 24) ? {
        tag: readString(at + originalFields.guildInvite),
        name: readString(at + originalFields.guildInvite + 12),
      } : null,
      cameraYBits: get(at + originalFields.cameraY), zoomBits: get(at + originalFields.zoom),
      flags: view().getUint8(at + originalFields.flags),
    };
  };
  const input = alloc(1024), reader = alloc(16);
  let tick = 10000;
  const enqueue = (records, truncated = false) => {
    const body = Buffer.concat([Buffer.from([0, 0, 0]), ...records,
      ...(truncated ? [] : [Buffer.alloc(4)])]);
    const packet = Buffer.concat([variable(++tick), byte(0), variable(body.length), body,
      ...(truncated ? [] : [Buffer.alloc(6)])]);
    const queue = alloc(12), data = alloc(packet.length + 1);
    new Uint8Array(e.Nf.buffer).set(packet, data);
    put(queue, data); put(queue + 4, packet.length);
    put(queue + 8, (0x80000000 | (packet.length + 1)) >>> 0);
    put(state.world + 1840, 1); put(state.world + 1844, 1);
    put(state.world + 1848, queue);
    view().setUint8(state.world + 1864, 0);
    e.observe_consumeWorld(state.world);
    assert.equal(get(state.world + 1840), 0);
    return { bytes: packet.length, sha256: sha256(packet) };
  };
  return {
    component, projection, enqueue,
    execute(row) {
      enqueue([fullRecord(row.baseline)]);
      if (row.direct) {
        assert(row.fields.length <= 1024);
        new Uint8Array(e.Nf.buffer).set(row.fields, input);
        put(reader, input); put(reader + 4, row.fields.length); put(reader + 8, 0);
        put(reader + 12, row.bitCursor);
        const offset = { death: 24, squad: 40, guild: 104 }[row.direct];
        e[`observe_${row.direct}`](reader, component() + offset);
        return { state: projection(), cursor: get(reader + 8), bitCursor: get(reader + 12) };
      }
      const record = row.operation === 'full' ? fullRecord(row.fields)
        : sparseRecord(row.fields);
      if (row.truncated) return { state: (enqueue([record], true), projection()) };
      const sentinel = 98309, sentinelRecord = Buffer.concat([
        handle(sentinel), byte(203), byte(1), indexed([[52, byte(0xa5)]]),
      ]);
      const packet = enqueue([record, sentinelRecord]);
      const sentinelView = get(state.entity(sentinel) + originalFields.component);
      assert(sentinelView > 0, `${row.name}: following record creates sentinel view`);
      assert.equal(view().getUint8(sentinelView + originalFields.flags), 0xa5, row.name);
      return { state: projection(), followingRecord: true, packetSha256: packet.sha256 };
    },
  };
}

export async function probeWorldView() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_constructWorld: 1514, observe_consumeWorld: 1568,
    observe_death: 2368, observe_squad: 971, observe_guild: 2366,
  });
  const state = await makeWorld(await WebAssembly.compile(patched.bytes));
  state.enqueue(liveHandles.map(emptyEntity));
  const driver = originalDriver(state);
  const cases = worldViewCases(), native = await nativeProjection(cases);
  assert.equal(native.results.length, cases.length);
  const observations = cases.map((row, index) => {
    let original;
    try {
      original = driver.execute(row);
    } catch (error) {
      throw new Error(`Original view case failed: ${row.name}`, { cause: error });
    }
    const candidate = native.results[index];
    assert.deepEqual(candidate.state, original.state, row.name);
    if (row.direct) {
      assert.equal(candidate.cursor, original.cursor, `${row.name}: cursor`);
      assert.equal(candidate.bitCursor, original.bitCursor, `${row.name}: packed cursor`);
    } else if (!row.truncated) {
      assert.equal(candidate.cursor, row.fields.length, `${row.name}: all typed fields consumed`);
      assert.equal(candidate.bitCursor, 0, row.name);
      assert.equal(candidate.failed, false, row.name);
    }
    assert.equal(candidate.status, 0, `${row.name}: supported domain`);
    return { name: row.name, operation: row.operation, field: row.field,
      inputHex: row.fields.toString('hex'), inputSha256: sha256(row.fields),
      baselineSha256: sha256(row.baseline), truncated: Boolean(row.truncated),
      original, candidate };
  });

  driver.enqueue([fullRecord(defaultFields())]);
  const camera = [];
  for (const [time, target] of [[1000, 12.5], [1060, 24], [1120, 24], [1180, 24]]) {
    state.view().setFloat64(6236048, time, true);
    driver.enqueue([sparseRecord(indexed([[47, number(target)], [50, number(-target)]]))]);
    const at = driver.component();
    camera.push({ time, target, xTarget: state.view().getFloat32(at + 56, true),
      xPrevious: state.view().getFloat32(at + 60, true),
      xUpdatedAt: state.view().getFloat64(at + 64, true),
      yTarget: state.view().getFloat32(at + 136, true),
      yPrevious: state.view().getFloat32(at + 140, true),
      yUpdatedAt: state.view().getFloat64(at + 144, true) });
  }
  assert.deepEqual(camera.map(row => row.xUpdatedAt), [1000, 1060, 1120, 1180]);
  assert.deepEqual(camera.map(row => row.yUpdatedAt), [1000, 1060, 1120, 1180]);

  return {
    schema: 'world.client-world-view-comparison/1', build: BUILD,
    originalSha256: sha256(wasm), jsSha256: sha256(js),
    transformation: patched.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    dependencies: await Promise.all([
      'tools/client/recovery/world-probe.mjs', 'tools/client/recovery/original-runner.mjs',
      'tests/client/world-view-probe-driver.cpp', 'client/net/world_view_decode.cpp',
      'client/net/world_view_decode.hpp', 'client/net/packet_reader.cpp',
      'client/net/packet_reader.hpp',
    ].map(async file => ({ path: file, sha256: sha256(await fs.readFile(path.join(root, file))) }))),
    nativeCommand: native.command, caseCount: cases.length,
    exact: true, observations, repeatedCameraUpdates: camera,
    imports: state.calls,
    limits: [
      'Original f1568 receives controlled subsystem queues; this is not a natural browser or server login.',
      'Full and sparse cursor boundaries use a following real entity record, not an inserted callback.',
      'Direct variant/optional helper cursor checks use original unchanged functions exported for observation.',
      'Truncated full and sparse records have no framing footer; only resulting view values are compared.',
      'References are live generation-valid handles or null. Pending reference resolution belongs to world ownership.',
      'The recovery allocation bound and invalid sparse-reference index rejection are explicit safety boundaries.',
      'Camera target/timer observations justify every-update notifications but do not validate a full rendered camera.',
      'No codec internals, cryptanalysis, Ready activation, full homepage acceptance or production selection is claimed.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 || (args.length === 2 && args[0] === '--out' && args[1]),
    'Usage: node tools/client/recovery/world-view-probe.mjs [--out report.json]');
  const report = await probeWorldView();
  if (args.length) {
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`);
    console.log(`${report.caseCount} exact view cases: ${output}`);
  } else {
    process.stdout.write(`${JSON.stringify(report, null, 2)}\n`);
  }
}
