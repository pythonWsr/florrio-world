import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { makeWorld } from './world-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const original = {
  owner: 5440336,
  active: 5440332,
  profileGuard: 5662552,
  profileInitialized: 5662553,
  profilePresent: 5662544,
  biomeResourcesInitialized: 6474500,
  biomeMask: 5661164,
  lockPresent: 5661296,
  lockUntil: 5661288,
};

function leb(value) {
  const output = [];
  do {
    const next = value % 128;
    value = Math.floor(value / 128);
    output.push(next | (value ? 128 : 0));
  } while (value);
  return Buffer.from(output);
}

function fixed32(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(value >>> 0);
  return bytes;
}

function handle(value) {
  return fixed32((value << 17) | (value >>> 15));
}

function double(value) {
  const bytes = Buffer.alloc(8);
  bytes.writeDoubleLE(value);
  return bytes;
}

function tags(rows) {
  let previous = 0;
  return Buffer.concat([...rows.flatMap(([id, payload]) => {
    const tag = leb((id - previous) ^ 1);
    previous = id;
    return [tag, payload];
  }), Buffer.from([1])]);
}

function record(identity, fields = [], components = []) {
  return Buffer.concat([handle(identity), Buffer.from([203]),
    tags(components.map(id => [id, Buffer.alloc(0)])), tags(fields)]);
}

export async function probeHomeWorldPresence() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_constructWorld: 1514,
    observe_consumeWorld: 1568,
    observe_clearRegistry: 1225,
    observe_biomeChoicesVisible: 2009,
  });
  const state = await makeWorld(await WebAssembly.compile(patched.bytes));
  const { e, alloc, get, put, view } = state;
  e.observe_constructWorld(original.owner + 8);
  view().setUint8(original.active, 1);
  for (const flag of [original.profileGuard, original.profileInitialized,
    original.profilePresent, original.biomeResourcesInitialized]) {
    view().setUint8(flag, 1);
  }
  view().setUint8(original.biomeMask, 31);
  view().setFloat64(original.lockUntil, 101, true);
  const observations = [];
  let tick = 0;
  const consume = (records = [], deleted = []) => {
    const body = Buffer.concat([leb(deleted.length), Buffer.from([0]),
      ...deleted.map(handle), Buffer.from([0]), ...records, fixed32(0)]);
    const packet = Buffer.concat([leb(++tick), leb(0), leb(body.length), body,
      Buffer.alloc(6)]);
    const queue = alloc(12), data = alloc(packet.length + 1);
    new Uint8Array(e.Nf.buffer).set(packet, data);
    put(queue, data);
    put(queue + 4, packet.length);
    put(queue + 8, (0x80000000 | (packet.length + 1)) >>> 0);
    put(original.owner + 1840, 1);
    put(original.owner + 1844, 1);
    put(original.owner + 1848, queue);
    view().setUint8(original.owner + 1864, 0);
    e.observe_consumeWorld(original.owner);
    assert.equal(get(original.owner + 1840), 0);
    return packet.toString('hex');
  };
  const capture = (name, packetHex = null) => {
    const data = view(), backing = get(original.owner + 1396);
    assert(backing > 0, name);
    const timePresent = data.getUint8(original.owner + 12) !== 0;
    const unixSeconds = timePresent ? data.getFloat64(backing + 536, true) : null;
    data.setUint8(original.lockPresent, 0);
    const unlockedChoices = e.observe_biomeChoicesVisible() !== 0;
    data.setUint8(original.lockPresent, 1);
    const lockedChoices = e.observe_biomeChoicesVisible() !== 0;
    const item = {
      name, packetHex, activeOwner: data.getUint8(original.active) !== 0,
      backingPresent: true, shopPresent: data.getUint8(original.owner + 8) !== 0,
      timePresent, unixSeconds, unlockedChoices, lockedChoices,
    };
    assert.equal(unlockedChoices, item.activeOwner && timePresent, name);
    assert.equal(lockedChoices,
      item.activeOwner && timePresent && !(101 > unixSeconds), name);
    observations.push(item);
  };
  capture('constructed-before-epoch');
  capture('empty-world-snapshot', consume());
  capture('shop-does-not-establish-time', consume([record(32770, [[37, double(1000)]])]));
  capture('unix-field-establishes-time', consume([record(32769, [[92, double(100)]])]));
  capture('deleting-shop-retains-time', consume([], [32770]));
  capture('deleting-time-clears-consumer-gate', consume([], [32769]));
  capture('component-list-default-time', consume([record(65537, [], [25])]));
  capture('deleting-default-time', consume([], [65537]));
  capture('monotonic-field-establishes-time', consume([record(98305, [[94, double(1000)]])]));
  capture('unix-updates-lock-clock', consume([record(98305, [[92, double(102)]])]));
  view().setUint8(original.active, 0);
  capture('inactive-owner-hides-time');
  view().setUint8(original.active, 1);
  assert.equal(e.observe_clearRegistry(original.owner + 8), original.owner + 8);
  e.observe_constructWorld(original.owner + 8);
  capture('epoch-registry-reset-clears-time');
  assert.equal(observations.length, 12);
  return {
    schema: 'client.home-world-presence-original/1', build: BUILD,
    originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    transformation: patched.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    dependencies: [{ path: 'tools/client/recovery/world-probe.mjs',
      sha256: sha256(await fs.readFile(path.join(root, 'tools/client/recovery/world-probe.mjs'))) }],
    observations, imports: state.calls,
    preconditions: [
      'An unrelated standalone world is constructed by the shared probe harness first.',
      'The selected world is initialized with the unchanged registry constructor at owner+8.',
      'Profile and biome-resource initialization are explicit fixture inputs; mask is 31.',
      'LockedInHel deadline is 101; all time component membership changes use entity snapshots.',
      'Epoch reset invokes the unchanged clear-registry then construct-registry functions.',
    ],
    scope: 'Original registry/component lifetimes and original chooser visibility only; '
      + 'full startup, network epoch receipt, browser drawing and authorization are not accepted.',
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  const result = await probeHomeWorldPresence();
  if (args.length) {
    assert.deepEqual(args.slice(0, 1), ['--out']);
    assert.equal(args.length, 2);
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, `${JSON.stringify(result, null, 2)}\n`);
  } else {
    process.stdout.write(`${JSON.stringify(result, null, 2)}\n`);
  }
}
