import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { mkdir, mkdtemp, readFile, rm, writeFile } from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { ORIGINAL_SHA } from './fixture.mjs';
import { root } from './original-runner.mjs';
import { runtimeLayout as layout } from '../runtime-layout.mjs';
import { loadOriginal, makeWorld } from './world-probe.mjs';

const sha256 = bytes => createHash('sha256').update(bytes).digest('hex');
const leb = value => {
  const bytes = [];
  do {
    const byte = value & 127;
    value = Math.floor(value / 128);
    bytes.push(byte | (value ? 128 : 0));
  } while (value);
  return Buffer.from(bytes);
};
const byte = value => Buffer.from([value]);
const fixed32 = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(value >>> 0);
  return bytes;
};
const handle = value => fixed32((value << 17) | (value >>> 15));
const tags = rows => {
  let previous = 0;
  return Buffer.concat([...rows.flatMap(([id, payload]) => {
    const tag = leb((id - previous) ^ 1);
    previous = id;
    return [tag, payload];
  }), byte(1)]);
};
const record = (identity, rows = [], components = [], flags = 0) =>
  Buffer.concat([handle(identity), byte(203 ^ flags),
    ...(flags & 64 ? [] : flags & 16
      ? [fixed32(components)] : [tags(components.map(id => [id, Buffer.alloc(0)]))]),
    tags(rows)]);

function pool(state) {
  const count = state.get(state.world + 8 + 576);
  const entries = state.get(state.world + 8 + 584);
  const result = [];
  for (let index = 0; index < count; ++index) {
    const component = state.get(entries + index * 4);
    const entity = state.get(component);
    result.push({ handle: state.get(entity + 28),
      flags: state.view().getUint8(component + 164),
      index: state.view().getUint16(component + 4, true) });
  }
  return result;
}

function dispatch(state, records, tick, { deleted = [], ack = 0, blockLength } = {}) {
  const body = Buffer.concat([leb(deleted.length), byte(0), ...deleted.map(handle),
    byte(0), ...records, fixed32(0)]);
  const packet = Buffer.concat([
    leb(tick), leb(ack), leb(blockLength ?? body.length), body, Buffer.alloc(6),
  ]);
  dispatchPacket(state, packet);
  return packet.toString('hex');
}

function dispatchPacket(state, packet) {
  const queue = state.alloc(12), data = state.alloc(packet.length + 1);
  new Uint8Array(state.e.Nf.buffer).set(packet, data);
  state.put(queue, data);
  state.put(queue + 4, packet.length);
  state.put(queue + 8, (0x80000000 | (packet.length + 1)) >>> 0);
  state.put(state.world + 1840, 1);
  state.put(state.world + 1844, 1);
  state.put(state.world + 1848, queue);
  state.view().setUint8(state.world + 1864, 0);
  state.e.observe_consumeWorld(state.world);
  assert.equal(state.get(state.world + 1840), 0);
}

async function nativeProjection(observations) {
  const directory = await mkdtemp(path.join(os.tmpdir(), 'florr-home-world-'));
  const executable = path.join(directory, 'home-world');
  const sources = [
    'tests/client/home-world-core.test.cpp', 'client/net/home_world.cpp',
    'client/net/world_view_decode.cpp', 'client/net/world_transform_decode.cpp',
    'client/net/packet_reader.cpp',
  ];
  const command = ['-std=c++20', '-Wall', '-Wextra', '-Werror', '-Iclient',
    '-Iserver', '-I.', ...sources, '-o', executable];
  try {
    execFileSync('c++', command, { cwd: root, stdio: 'pipe' });
    execFileSync(executable, [], { cwd: root, stdio: 'pipe' });
    const output = execFileSync(executable, ['observe'], {
      cwd: root, encoding: 'utf8',
      input: observations.map(row => row.packetHex).join('\n') + '\n',
    });
    const rows = output.trim().split('\n').map(line => JSON.parse(line));
    assert.equal(rows.length, observations.length);
    rows.forEach((candidate, index) => {
      const { name, packetHex, ...original } = observations[index];
      assert.deepEqual(candidate, original, name);
      observations[index].candidate = candidate;
    });
    const home = JSON.parse(execFileSync(executable, ['home-fixture'], {
      cwd: root, encoding: 'utf8',
    }));
    const shopTime = JSON.parse(execFileSync(executable, ['shop-time-fixture'], {
      cwd: root, encoding: 'utf8',
    }));
    return { exact: true, home, shopTime,
      command: ['c++', ...command.slice(0, -1), '<temporary-home-world>'],
      sources };
  } finally {
    await rm(directory, { recursive: true, force: true });
  }
}

export async function probeHomeWorld() {
  const original = await loadOriginal(), state = await makeWorld(original.module);
  const observations = [];
  const capture = (name, packetHex) => {
    observations.push({ name, packetHex, pool: pool(state),
      tick: state.get(state.world + 1356),
      maximumTick: state.get(state.world + 1352),
      acknowledgment: state.get(state.world + 1436) });
    return observations.at(-1);
  };
  const flags = value => [[52, byte(value)]];
  capture('tag-list-construction-order', dispatch(state, [
    record(32774, flags(6), [13]),
    record(32770, flags(2), [13]),
    record(32775, flags(7)),
  ], 10, { ack: 4 }));
  assert.deepEqual(pool(state).map(row => row.handle), [32774, 32770, 32775]);
  capture('ensure-existing-does-not-reorder', dispatch(state, [
    record(32770, flags(22), [13]),
  ], 11));
  assert.deepEqual(pool(state).map(row => row.handle), [32774, 32770, 32775]);
  capture('delete-middle-swaps-last', dispatch(state, [], 12, { deleted: [32770] }));
  assert.deepEqual(pool(state).map(row => row.handle), [32774, 32775]);
  capture('stale-delete-retains-live-generation', dispatch(state, [], 13,
    { deleted: [65542] }));
  assert.deepEqual(pool(state).map(row => row.handle), [32774, 32775]);
  capture('same-slot-record-retains-live-identity', dispatch(state, [
    record(65542, flags(66)),
  ], 14));
  assert.deepEqual(pool(state).map(row => [row.handle, row.flags]),
    [[32774, 66], [32775, 7]]);
  capture('delete-first-swaps-last', dispatch(state, [], 15, { deleted: [32774] }));
  assert.deepEqual(pool(state).map(row => row.handle), [32775]);
  capture('reinstalled-generation-appends', dispatch(state, [
    record(65542, flags(9), 1 << 12, 16),
  ], 16));
  assert.deepEqual(pool(state).map(row => row.handle), [32775, 65542]);
  capture('mask-high-bits-ignored', dispatch(state, [
    record(32776, flags(8), (0xc0000000 | (1 << 12)) >>> 0, 16),
  ], 17));
  assert.deepEqual(pool(state).map(row => row.handle), [32775, 65542, 32776]);
  capture('skip-list-still-auto-installs-field-owner', dispatch(state, [
    record(32777, flags(10), [], 64),
  ], 18));
  assert.deepEqual(pool(state).map(row => row.handle), [32775, 65542, 32776, 32777]);
  capture('old-tick-does-not-apply-deletion-or-fields', dispatch(state, [
    record(32775, flags(99)),
  ], 17, { deleted: [65542], ack: 23 }));
  assert.deepEqual(pool(state).map(row => [row.handle, row.flags]),
    [[32775, 7], [65542, 9], [32776, 8], [32777, 10]]);
  assert.equal(observations.at(-1).tick, 17);
  assert.equal(observations.at(-1).maximumTick, 18);
  assert.equal(observations.at(-1).acknowledgment, 23);
  assert(pool(state).every((row, index) => row.index === index));
  const native = await nativeProjection(observations);
  const homeState = await makeWorld(original.module);
  const homePacket = Buffer.from(native.home.packetHex, 'hex');
  assert.equal(homePacket[0], 1);
  assert.equal(homePacket[1], 7);
  dispatchPacket(homeState, homePacket.subarray(2));
  const { get, view, entity } = homeState;
  const regionEntity = entity(32769);
  const radius = get(regionEntity + layout.entity.radius);
  const transform = get(regionEntity + layout.entity.transform);
  const region = get(get(homeState.world + layout.world.regions));
  const camera = get(get(homeState.world + layout.world.views));
  const clock = get(homeState.world + layout.world.rendererOwner);
  const parent = get(transform + layout.transform.parent);
  const homeProjection = {
    radiusFlags: view().getUint8(radius + 12),
    radius: view().getFloat32(radius + layout.radius.value, true),
    x: view().getFloat32(transform + layout.transform.x, true),
    y: view().getFloat32(transform + layout.transform.y, true),
    angle: view().getFloat64(transform + layout.transform.angle, true),
    parent: parent ? get(parent + layout.entity.handle) : 0,
    arriving: Boolean(view().getUint8(regionEntity + 56) & 1),
    resourceKind: view().getUint16(region + layout.region.type, true),
    seed: get(region + layout.region.type + 4),
    cameraX: view().getFloat32(camera + layout.view.cameraX, true),
    cameraY: view().getFloat32(camera + layout.view.cameraY, true),
    zoom: view().getFloat32(camera + layout.view.zoom, true),
    viewFlags: view().getUint8(camera + layout.view.flags),
    unixSeconds: view().getFloat64(clock + layout.renderer.unixSeconds, true),
    monotonicMilliseconds: view().getFloat64(clock + layout.renderer.monotonicMilliseconds, true),
    shopNextRotation: view().getFloat64(clock + 56, true),
    shopOffers: Array.from({ length: 10 }, (_, index) =>
      [...new Uint8Array(homeState.e.Nf.buffer, clock + 20 + index * 3, 3)]),
  };
  assert.deepEqual(native.home.projection, homeProjection,
    'server-generated ordinary homepage snapshot');
  const shopTimeState = await makeWorld(original.module);
  const shopTimeObservations = native.shopTime.map(row => {
    const packet = Buffer.from(row.packetHex, 'hex');
    assert.equal(packet[0], 1);
    assert.equal(packet[1], 7);
    dispatchPacket(shopTimeState, packet.subarray(2));
    const data = shopTimeState.view();
    const owner = shopTimeState.get(shopTimeState.world + layout.world.rendererOwner);
    const shopPresent = Boolean(data.getUint8(shopTimeState.world + 8));
    const timePresent = Boolean(data.getUint8(shopTimeState.world + 12));
    const projection = {
      shopPresent, timePresent,
      shop: shopPresent ? {
        nextRotation: data.getFloat64(owner + 56, true),
        offers: Array.from({ length: 10 }, (_, index) =>
          [...new Uint8Array(shopTimeState.e.Nf.buffer, owner + 20 + index * 3, 3)]),
      } : null,
      time: timePresent ? {
        unixSeconds: data.getFloat64(owner + layout.renderer.unixSeconds, true),
        monotonicMilliseconds:
          data.getFloat64(owner + layout.renderer.monotonicMilliseconds, true),
      } : null,
    };
    assert.deepEqual(row.projection, projection, row.name);
    return { name: row.name, packetHex: row.packetHex, original: projection,
      candidate: row.projection, exact: true };
  });
  return {
    schema: 'client.home-world-comparison/1',
    originalSha256: ORIGINAL_SHA,
    jsSha256: original.jsSha256,
    instrumentation: original.instrumentation,
    unchangedSections: original.unchangedSections,
    originFunctions: original.originFunctions,
    instrumentedSha256: original.instrumentedSha256,
    dependencies: [
      { path: 'tools/client/recovery/home-world-probe.mjs',
        sha256: sha256(await readFile(fileURLToPath(import.meta.url))) },
      { path: 'tools/client/recovery/world-probe.mjs', sha256: original.driverSha256 },
      ...original.driverDependencies,
      ...await Promise.all([...native.sources, 'client/net/home_world.hpp',
        'client/net/world_view_decode.hpp', 'client/net/world_transform_decode.hpp',
        'client/net/packet_reader.hpp', 'client/net/wire/protocol.hpp',
        'server/wire/projection.hpp', 'server/wire/entity_record.hpp',
        'server/wire/shop.hpp', 'server/wire/protocol.hpp',
        'server/wire/writer.hpp'].map(async file => ({
        path: file, sha256: sha256(await readFile(path.join(root, file))),
      }))),
    ],
    environment: { node: process.version, v8: process.versions.v8,
      platform: process.platform, architecture: process.arch },
    observations, exact: native.exact, nativeCommand: native.command,
    caseCount: observations.length + shopTimeObservations.length,
    ordinaryHome: { packetHex: native.home.packetHex, original: homeProjection,
      candidate: native.home.projection, exact: true },
    shopTimeObservations,
    imports: [...state.calls, ...homeState.calls, ...shopTimeState.calls],
    result: 'observed-not-accepted',
    gaps: [
      'Internal world queue entry is not a natural browser or authorized session.',
      'Epoch changes are owned by transport and are not exercised by this queue probe.',
      'Only the listed view lifetime, independent shop/time ownership, and snapshot ordering paths are observed.',
      'The server-generated ordinary homepage fixture is a controlled original-vs-native parser comparison, not live authorization.',
      'Nonempty embedded commands, other full components, pending references, and multi-owner singleton state remain explicit boundaries.',
    ],
  };
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 || (args.length === 2 && args[0] === '--out' && args[1]),
    'Usage: node tools/client/recovery/home-world-probe.mjs [--out report.json]');
  const report = await probeHomeWorld();
  if (args.length) {
    const output = path.resolve(args[1]);
    await mkdir(path.dirname(output), { recursive: true });
    await writeFile(output, `${JSON.stringify(report, null, 2)}\n`);
    console.log(`${report.caseCount} exact home-world cases: ${output}`);
  } else {
    console.log(JSON.stringify(report, null, 2));
  }
}
