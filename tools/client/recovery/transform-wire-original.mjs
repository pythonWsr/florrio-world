import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { loadOriginal, makeWorld } from './world-probe.mjs';

const fixed = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(value >>> 0);
  return bytes;
};
const number = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes;
};
const handle = value => fixed((value << 17) | (value >>> 15));
const byte = value => Buffer.from([value]);
const variable = value => {
  const result = [];
  do {
    const low = value & 127;
    value >>>= 7;
    result.push(low | (value ? 128 : 0));
  } while (value);
  return Buffer.from(result);
};
const indexed = rows => {
  let previous = 0;
  return Buffer.concat([...rows.flatMap(([id, payload]) => {
    assert(id > previous);
    const tag = variable((id - previous) ^ 1);
    previous = id;
    return [tag, payload];
  }), byte(1)]);
};
const sparse = (id, rows = [], components = []) => Buffer.concat([
  handle(id), byte(203), indexed(components.map(component => [component, Buffer.alloc(0)])),
  indexed(rows),
]);
const fullTransform = (id, x, y, map, angle, links) => Buffer.concat([
  handle(id), byte(202), indexed((links ? [7, 27] : [7])
    .map(component => [component, Buffer.alloc(0)])),
  number(x), number(y), handle(map), Buffer.from([angle & 255, angle >>> 8]),
  ...(links ? links.map(handle) : []),
]);
const transformFields = ({ x, y, map, angle }) => [
  [29, number(x)], [30, number(y)], [31, handle(map)],
  [32, Buffer.from([angle & 255, angle >>> 8])],
];

function snapshot(state, id) {
  const { get, view } = state;
  const entity = state.entity(id);
  if (!entity || get(entity + 28) !== id) return null;
  const refAt = address => {
    const value = get(address);
    return value ? get(value + 28) : 0;
  };
  const links = view().getUint8(entity + 60) & 4
    ? { first: refAt(entity + 136), second: refAt(entity + 148) } : null;
  let inbound = 0;
  for (let at = get(entity + 8); at !== entity + 4; at = get(at + 4)) {
    assert(++inbound < 100, 'Bounded intrusive-reference observation');
  }
  const transform = get(entity + 84);
  if (!transform) return { links, inbound, transform: null };
  const readDouble = offset => view().getFloat64(transform + offset, true);
  const readFloat = offset => view().getFloat32(transform + offset, true);
  const pose = offset => ({ handle: get(transform + offset),
    x: readFloat(offset + 4), y: readFloat(offset + 8),
    angle: readDouble(offset + 16) });
  return {
    links, inbound,
    wire: { x: readFloat(12), y: readFloat(16), map: refAt(transform + 20), angle: readDouble(32) },
    x: { previous: readDouble(64), target: readDouble(72), timestamp: readDouble(80), active: view().getUint8(transform + 88) },
    y: { previous: readDouble(96), target: readDouble(104), timestamp: readDouble(112), active: view().getUint8(transform + 120) },
    angle: { previous: readDouble(128), target: readDouble(136), timestamp: readDouble(144), active: view().getUint8(transform + 152) },
    pending: {
      x: { value: readDouble(160), active: view().getUint8(transform + 168) },
      y: { value: readDouble(176), active: view().getUint8(transform + 184) },
      angle: { value: readDouble(192), active: view().getUint8(transform + 200) },
    },
    cachedParent: { active: view().getUint8(transform + 232), pose: pose(208) },
    before: pose(240), after: pose(264),
    snapshotResolved: view().getUint8(transform + 56),
    renderResolved: view().getUint8(transform + 352),
  };
}

export async function probeTransformWireOriginal() {
  const original = await loadOriginal();
  const observations = [];
  const id = 32769, target = 32770, other = 32771, missingTarget = 32772;
  const next = 65538;
  const create = async consumeTransforms => {
    const state = await makeWorld(original.module);
    if (consumeTransforms) state.put(state.renderer, state.world + 8);
    return state;
  };
  const record = (state, scenario, name, packetHex, identities, consumeTransforms) => {
    const row = { scenario, name, consumeTransforms, packetHex,
      entities: Object.fromEntries(identities.map(identity =>
        [identity, snapshot(state, identity)])) };
    observations.push(row);
    return row;
  };
  const run = async (scenario, steps, { consumeTransforms = false,
    identities = [id, target, next, other, missingTarget] } = {}) => {
    const state = await create(consumeTransforms);
    for (const [name, records = [], deleted = [], clock = null] of steps) {
      if (clock !== null) state.view().setFloat64(6236048, clock, true);
      const packetHex = records.length || deleted.length
        ? state.enqueue(records, { deleted, clock: clock ?? 1000 }) : null;
      record(state, scenario, name, packetHex, identities, consumeTransforms);
    }
  };
  await run('wire-timing', [
    ['initial'],
    ['full-first', [fullTransform(target, 0, 0, 0, 0),
      fullTransform(id, 10.5, -2.25, target, 1234)]],
    ['sparse-equal', [sparse(id, transformFields({
      x: 10.5, y: -2.25, map: target, angle: 1234 }))]],
    ['sparse-changed', [sparse(id, transformFields({
      x: 20.25, y: 30.5, map: target, angle: 4321 }))]],
    ['sparse-second-changed', [sparse(id, transformFields({
      x: 21.25, y: 31.5, map: target, angle: 4322 }))]],
    ['full-existing-changed', [fullTransform(id, -8.5, 4.75, target, 2222)]],
    ['full-existing-equal', [fullTransform(id, -8.5, 4.75, target, 2222)]],
    ['full-missing-map', [fullTransform(id, 1, 2, missingTarget, 3333)]],
    ['target-arrival', [sparse(missingTarget)]],
    ['map-replacement', [fullTransform(missingTarget, 0, 0, 0, 0),
      fullTransform(id, 7, 8, target, 4444)]],
  ], { consumeTransforms: true });
  for (const full of [false, true]) {
    const links = value => full
      ? fullTransform(id, 1, 2, value, 0, [value, value])
      : sparse(id, [[29, number(1)], [30, number(2)], [31, handle(value)],
        [100, handle(value)], [101, handle(value)]]);
    await run(`${full ? 'full' : 'sparse'}-reference-lifetime`, [
      ['pending', [links(target)]],
      ['exact-arrival', [sparse(target)]],
      ['stale-delete', [], [next]],
      ['delete-target', [], [target]],
      ['other-generation-arrival', [sparse(next)]],
      ['requested-generation-while-slot-live', [sparse(target)]],
      ['delete-other-generation', [], [next]],
      ['exact-rearrival', [sparse(target)]],
      ['replace-all-links', [links(other)]],
      ['old-identity-rearrival', [sparse(target)], [target]],
      ['replacement-arrival', [sparse(other)]],
      ['delete-owner', [], [id]],
      ['owner-rearrival-with-null-links', [fullTransform(id, 1, 2, 0, 0, [0, 0])]],
    ]);
  }
  for (const targetFirst of [false, true]) {
    const owner = fullTransform(id, 1, 2, target, 0, [target, target]);
    const destination = sparse(target);
    await run(`same-packet-${targetFirst ? 'target-first' : 'owner-first'}`, [
      ['arrivals', targetFirst ? [destination, owner] : [owner, destination]],
    ]);
  }
  for (const value of [0, 1, 32767]) {
    await run(`null-handle-${value}`, [
      ['references', [fullTransform(id, 1, 2, value, 0, [value, value])]],
      ['low-identity-arrival', [sparse(value || missingTarget)]],
    ], { identities: [id, value || missingTarget] });
  }
  await run('composition-links-and-detach', [
    ['first-and-second', [fullTransform(target, 10, 20, 0, 0),
      fullTransform(other, 100, 200, 0, 0),
      fullTransform(id, 1, 2, 0, 0, [target, other])]],
    ['second-replacement', [fullTransform(missingTarget, 1000, 2000, 0, 0),
      sparse(id, [[101, handle(missingTarget)]])]],
    ['first-replacement', [sparse(id, [[100, handle(other)]])]],
    ['explicit-detach', [sparse(id, [[100, handle(0)]])]],
    ['reattach-without-wire-change', [sparse(id, [[100, handle(target)]])]],
    ['parent-deletion', [], [target]],
    ['equal-wire-after-rebase', [sparse(id, [[29, number(1)], [30, number(2)]])]],
    ['parent-exact-rearrival', [fullTransform(target, 10, 20, 0, 0)]],
  ], { consumeTransforms: true });
  await run('composition-pending-and-generation', [
    ['pending', [fullTransform(id, 1, 2, 0, 0, [target, 0])]],
    ['parent-arrival', [fullTransform(target, 10, 20, 0, 0)]],
    ['parent-delete', [], [target]],
    ['other-generation', [fullTransform(next, 100, 200, 0, 0)]],
    ['exact-rearrival', [fullTransform(target, 10, 20, 0, 0)], [next]],
  ], { consumeTransforms: true });
  await run('rotated-changing-clock-detach', [
    ['attach', [fullTransform(target, 10, 20, 0, 16384),
      fullTransform(id, 3, 4, 0, 0, [target, 0])], [], 1000],
    ['parent-move', [sparse(target, transformFields({
      x: 30, y: 40, map: 0, angle: 8192 }))], [], 1060],
    ['parent-delete', [], [target], 1120],
    ['replacement-generation', [fullTransform(next, 100, 200, 0, 0)], [], 1180],
    ['exact-rearrival', [fullTransform(target, 50, 60, 0, 4096)], [next], 1240],
  ], { consumeTransforms: true });
  const row = (scenario, name) => observations.find(item =>
    item.scenario === scenario && item.name === name);
  const timing = name => row('wire-timing', name).entities[id];
  const scalarState = value => Object.fromEntries(
    ['wire', 'x', 'y', 'angle', 'pending'].map(key => [key, value[key]]));
  const first = timing('full-first');
  assert.equal(first.x.previous, 10.5);
  assert.equal(first.x.target, 10.5);
  assert.equal(first.x.timestamp, 1000);
  assert.equal(first.x.active, 1);
  for (const coordinate of ['x', 'y', 'angle']) {
    assert.equal(first.pending[coordinate].active, 0);
  }
  assert.deepEqual(scalarState(timing('sparse-equal')), scalarState(first),
    'Equal sparse values preserve scalar state');
  assert.deepEqual(scalarState(timing('full-existing-equal')),
    scalarState(timing('full-existing-changed')),
    'Equal full values preserve scalar state');
  assert.equal(timing('sparse-changed').x.previous, 10.5);
  assert.equal(timing('sparse-changed').x.target, 20.25);
  assert.equal(timing('target-arrival').wire.map, missingTarget);
  for (const form of ['full', 'sparse']) {
    const get = name => row(`${form}-reference-lifetime`, name).entities;
    for (const name of ['pending', 'delete-target', 'other-generation-arrival',
      'requested-generation-while-slot-live', 'delete-other-generation']) {
      assert.equal(get(name)[id].wire.map, 0, `${form}/${name} map`);
      assert.deepEqual(get(name)[id].links, { first: 0, second: 0 });
    }
    for (const name of ['exact-arrival', 'stale-delete', 'exact-rearrival']) {
      assert.equal(get(name)[id].wire.map, target);
      assert.deepEqual(get(name)[id].links, { first: target, second: target });
      assert.equal(get(name)[target].inbound, 3);
    }
    assert.equal(get('old-identity-rearrival')[target].inbound, 0);
    assert.equal(get('replacement-arrival')[other].inbound, 3);
    assert.equal(get('delete-owner')[other].inbound, 0);
    assert.deepEqual(get('owner-rearrival-with-null-links')[id].links,
      { first: 0, second: 0 });
  }
  const composed = name => row('composition-links-and-detach', name).entities[id];
  assert.equal(composed('first-and-second').after.x, 11);
  assert.equal(composed('first-and-second').after.y, 22);
  assert.deepEqual(composed('second-replacement').after,
    composed('first-and-second').after);
  assert.equal(composed('first-replacement').after.x, 101);
  assert.equal(composed('first-replacement').after.y, 202);
  assert.equal(composed('explicit-detach').x.previous, 101);
  assert.equal(composed('explicit-detach').x.target, 101);
  assert.equal(composed('explicit-detach').y.previous, 202);
  assert.equal(composed('explicit-detach').y.target, 202);
  assert.equal(composed('explicit-detach').cachedParent.active, 0);
  assert.equal(composed('reattach-without-wire-change').after.x, 111);
  assert.equal(composed('parent-deletion').x.target, 111);
  assert.equal(composed('equal-wire-after-rebase').x.target, 111);
  assert.equal(composed('parent-exact-rearrival').after.x, 121);
  const rotated = name => row('rotated-changing-clock-detach', name).entities[id];
  const attached = rotated('attach');
  assert(Math.abs(attached.after.x - 6) < 1e-3);
  assert(Math.abs(attached.after.y - 23) < 1e-3);
  const moved = rotated('parent-move');
  assert.equal(moved.after.x, attached.after.x);
  assert.equal(moved.after.y, attached.after.y);
  const detached = rotated('parent-delete');
  assert.equal(detached.x.previous, moved.after.x);
  assert.equal(detached.x.target, moved.after.x);
  assert.equal(detached.y.previous, moved.after.y);
  assert.equal(detached.y.target, moved.after.y);
  assert.equal(detached.angle.previous, moved.after.angle);
  assert.equal(detached.angle.target, moved.after.angle);
  assert.equal(detached.x.timestamp, 1000);
  assert.equal(detached.y.timestamp, 1000);
  assert.equal(detached.angle.timestamp, 1120);
  const replacement = rotated('replacement-generation');
  assert.deepEqual(replacement.links, { first: 0, second: 0 });
  const rebound = rotated('exact-rearrival');
  assert.deepEqual(rebound.links, { first: target, second: 0 });
  assert.equal(rebound.cachedParent.pose.x, 50);
  assert.equal(rebound.cachedParent.pose.y, 60);
  assert.equal(rebound.x.target, detached.x.target);
  assert.equal(rebound.y.target, detached.y.target);
  return {
    schema: 'client.transform-wire-original/2', build: BUILD,
    originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    instrumentation: original.instrumentation,
    unchangedSections: original.unchangedSections,
    originFunctions: original.originFunctions,
    instrumentedSha256: original.instrumentedSha256,
    driverDependencies: [...original.driverDependencies, {
      path: 'tools/client/recovery/world-probe.mjs', sha256: original.driverSha256,
    }, {
      path: 'tools/client/recovery/transform-wire-original.mjs',
      sha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    }],
    scenarios: new Set(observations.map(item => item.scenario)).size,
    frames: observations.length, observations, result: 'original-observations-passed',
    limitations: [
      'This is original-only evidence, not a candidate differential or browser acceptance.',
      'Only existing functions are exported; original code/data sections are unchanged.',
      'Reference-only cases leave the transform-pool owner disconnected and do not sample composition.',
      'Composition cases bind the pool owner, use acyclic links, live parents with Transform components, and include rotated deletion with changing snapshot clocks.',
      'Cycles, live parent identities without Transform and complete browser/world integration remain unverified.',
      'The second component27 relation is observed as a reference but its broader meaning is unknown.',
      'No server implementation, transport codec, authorization, or cryptographic protection supplies this evidence.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const report = await probeTransformWireOriginal();
  if (process.argv[2]) {
    await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n',
      { flag: 'wx' });
    console.log(`${report.scenarios} scenarios / ${report.frames} observations`);
  } else console.log(JSON.stringify(report));
}
