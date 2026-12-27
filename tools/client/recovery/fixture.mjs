import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import path from 'node:path';

export const REPLAY_SCHEMA = 'florr.client-replay/1';
export const BUILD = '52618caec8c835bda88ce34c17aa6214ef3f7f84';
export const ORIGINAL_SHA = '049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42';
export const JS_SHA = 'bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef';
export const COMPARISONS_VERSION = 'exact-typed-events/2';
export const sha256 = (bytes) => createHash('sha256').update(bytes).digest('hex');

export function canonical(value, location = '$') {
  if (typeof value === 'number') {
    assert(Number.isSafeInteger(value) && !Object.is(value, -0),
      `Unsafe JSON number at ${location}; encode floats as exact bit strings`);
    return JSON.stringify(value);
  }
  if (Array.isArray(value)) {
    return `[${Array.from(value, (item, index) => canonical(item, `${location}[${index}]`)).join(',')}]`;
  }
  if (value && typeof value === 'object') {
    assert([Object.prototype, null].includes(Object.getPrototypeOf(value)),
      `Non-JSON object at ${location}`);
    assert.equal(Object.getOwnPropertySymbols(value).length, 0, `Symbol key at ${location}`);
    return `{${Object.keys(value).sort().map((key) => {
      assert(Object.hasOwn(Object.getOwnPropertyDescriptor(value, key), 'value'),
        `Accessor at ${location}.${key}`);
      return `${JSON.stringify(key)}:${canonical(value[key], `${location}.${key}`)}`;
    }).join(',')}}`;
  }
  assert(value === null || typeof value === 'string' || typeof value === 'boolean',
    `Unsupported JSON value at ${location}`);
  return JSON.stringify(value);
}

function exactKeys(value, required, optional = []) {
  assert(value && typeof value === 'object' && !Array.isArray(value), 'Expected an object');
  const keys = new Set([...required, ...optional]);
  for (const key of required) assert(Object.hasOwn(value, key), `Missing ${key}`);
  for (const key of Object.keys(value)) assert(keys.has(key), `Unsupported field ${key}`);
}

function integer(value, label, minimum = 0) {
  assert(Number.isSafeInteger(value) && value >= minimum, `Invalid ${label}`);
}

function int64(value, label) {
  assert(typeof value === 'string' && /^-?(0|[1-9][0-9]*)$/.test(value), `Invalid ${label}`);
  assert.notEqual(value, '-0', `Invalid ${label}`);
  const number = BigInt(value);
  assert(number >= -(1n << 63n) && number < (1n << 63n), `${label} outside signed i64`);
}

export function fixtureHash(fixture) {
  return sha256(canonical(fixture));
}

export function validateFixture(fixture) {
  exactKeys(fixture, ['manifest', 'events']);
  const manifest = fixture.manifest;
  exactKeys(manifest, [
    'schema', 'caseId', 'suite', 'build', 'originalSha256', 'jsSha256', 'mode',
    'environment', 'initial', 'shards', 'assertions', 'termination',
  ]);
  assert.equal(manifest.schema, REPLAY_SCHEMA, 'Wrong fixture schema');
  assert.equal(manifest.build, BUILD, 'Wrong build');
  assert.equal(manifest.originalSha256, ORIGINAL_SHA, 'Wrong original identity');
  assert.equal(manifest.jsSha256, JS_SHA, 'Wrong JS identity');
  assert.equal(manifest.mode, 'function', 'Only isolated function fixtures are implemented');
  assert.equal(manifest.suite, 'experience-boundaries', 'Unsupported suite');
  assert.equal(manifest.caseId, 'experience-boundaries', 'Unsupported case');
  assert.equal(manifest.environment.engine, 'node-webassembly', 'Wrong execution environment');
  assert.equal(manifest.environment.timezone, 'UTC', 'Timezone must be fixed');
  assert.equal(manifest.environment.locale, 'en-US', 'Locale must be fixed');
  assert.equal(manifest.initial.externalRequests, 'deny', 'External requests must be denied');
  assert.equal(manifest.initial.hostImports, 'throw', 'Unexpected host imports must fail');
  assert.equal(manifest.initial.clientStartup, false, 'Function fixtures do not claim startup');
  assert(Array.isArray(manifest.shards) && manifest.shards.length > 0, 'Missing shards');
  const shards = new Set();
  for (const shard of manifest.shards) {
    exactKeys(shard, ['id', 'eventCount']);
    assert(typeof shard.id === 'string' && shard.id.length > 0, 'Invalid shard ID');
    assert(!shards.has(shard.id), 'Duplicate shard');
    shards.add(shard.id);
    integer(shard.eventCount, 'shard event count', 1);
  }
  assert(Array.isArray(manifest.assertions) && manifest.assertions.length > 0, 'Missing assertions');
  assert.equal(new Set(manifest.assertions).size, manifest.assertions.length, 'Duplicate assertion');
  for (const assertion of manifest.assertions) assert(typeof assertion === 'string' && assertion.length > 0);
  exactKeys(manifest.termination, ['eventsConsumed', 'pendingHostCalls', 'tailTimeUs']);
  assert.equal(manifest.termination.eventsConsumed, 'all');
  assert.equal(manifest.termination.pendingHostCalls, 0);
  integer(manifest.termination.tailTimeUs, 'tail time');
  assert(Array.isArray(fixture.events) && fixture.events.length > 0, 'Empty event tape');
  let time = -1;
  let frame = -1;
  const counts = new Map([...shards].map((id) => [id, 0]));
  for (const [index, event] of fixture.events.entries()) {
    exactKeys(event, ['seq', 'timeUs', 'frame', 'phase', 'source', 'target', 'kind', 'args', 'shard', 'origin']);
    assert.equal(event.seq, index + 1, 'Event sequence has a gap or duplicate');
    integer(event.timeUs, 'event time');
    integer(event.frame, 'event frame');
    assert(event.timeUs >= time && event.frame >= frame, 'Event tape moves backwards');
    time = event.timeUs;
    frame = event.frame;
    assert.equal(event.phase, 'task');
    assert.equal(event.source, 'function');
    assert.equal(event.target, 'experience');
    assert(shards.has(event.shard), 'Unlisted shard');
    counts.set(event.shard, counts.get(event.shard) + 1);
    assert(typeof event.origin === 'string' && event.origin.length > 0, 'Missing event provenance');
    assert(['reset', 'update'].includes(event.kind), 'Unsupported event kind');
    exactKeys(event.args, event.kind === 'reset'
      ? ['totalExperience', 'displayedLevel', 'experienceRemainder'] : ['totalExperience']);
    int64(event.args.totalExperience, 'total experience');
    if (event.kind === 'reset') {
      integer(event.args.displayedLevel, 'displayed level', 1);
      assert(event.args.displayedLevel <= 200, 'Displayed level outside fixture contract');
      int64(event.args.experienceRemainder, 'experience remainder');
    }
  }
  for (const shard of manifest.shards) assert.equal(counts.get(shard.id), shard.eventCount, `Missing shard ${shard.id}`);
  canonical(fixture);
  return fixture;
}

export function experienceFixture() {
  const events = [];
  const shards = [];
  function add(shard, kind, args, origin) {
    events.push({
      seq: events.length + 1, timeUs: events.length * 1000, frame: events.length,
      phase: 'task', source: 'function', target: 'experience', kind, args, shard, origin,
    });
  }
  function reset(shard, totalExperience = '-1', displayedLevel = 1, experienceRemainder = '-1') {
    add(shard, 'reset', { totalExperience, displayedLevel, experienceRemainder }, 'typed initial state');
  }
  let cumulative = 0;
  for (let level = 1; level < 200; ++level) {
    let cost = 15;
    if (level >= 2) {
      const integer = Math.round(Math.pow(1.05, 2 * level - 1) * (82 * level + 21));
      const scale = 10 ** (String(integer).length - 2);
      cost = Math.floor(integer / scale + 0.5) * scale;
    }
    cumulative += cost;
    assert(Number.isSafeInteger(cumulative));
    for (const delta of [-1, 0]) {
      reset('boundaries');
      add('boundaries', 'update', { totalExperience: String(cumulative + delta) },
        `external input at level-${level + 1} boundary${delta}`);
    }
  }
  shards.push({ id: 'boundaries', eventCount: events.length });
  reset('sequences', '15', 2, '0');
  for (const value of ['15', '16', '14', '0', '15', '103', '1000', '1000', '999', '0']) {
    add('sequences', 'update', { totalExperience: value }, 'continuous nonzero state, increments/decrements/no-change');
  }
  shards.push({ id: 'sequences', eventCount: events.length - shards[0].eventCount });
  const limitsStart = events.length;
  for (const value of ['0', '-1', '-2', '-9223372036854775808', '9223372036854775807', '9007199254740991']) {
    reset('limits');
    add('limits', 'update', { totalExperience: value }, 'signed i64 boundary input');
  }
  reset('limits', '9223372036854775807', 200, '0');
  add('limits', 'update', { totalExperience: '9223372036854775807' }, 'upper-level no-change');
  add('limits', 'update', { totalExperience: '0' }, 'upper-level decrement');
  shards.push({ id: 'limits', eventCount: events.length - limitsStart });
  return validateFixture({
    manifest: {
      schema: REPLAY_SCHEMA, caseId: 'experience-boundaries', suite: 'experience-boundaries',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA, mode: 'function',
      environment: { engine: 'node-webassembly', timezone: 'UTC', locale: 'en-US' },
      initial: { externalRequests: 'deny', hostImports: 'throw', clientStartup: false },
      shards, assertions: ['experience-total-i64', 'experience-level-u32', 'experience-remainder-i64', 'no-host-calls'],
      termination: { eventsConsumed: 'all', pendingHostCalls: 0, tailTimeUs: 0 },
    },
    events,
  });
}

export async function writeFixture(directory, fixture) {
  validateFixture(fixture);
  await fs.mkdir(directory);
  const eventBytes = fixture.events.map((event) => JSON.stringify(event)).join('\n') + '\n';
  const manifest = { ...fixture.manifest, eventsSha256: sha256(eventBytes), fixtureSha256: fixtureHash(fixture) };
  await fs.writeFile(path.join(directory, 'events.ndjson'), eventBytes, { flag: 'wx' });
  await fs.writeFile(path.join(directory, 'manifest.json'), `${JSON.stringify(manifest, null, 2)}\n`, { flag: 'wx' });
}

export async function readFixture(directory) {
  const stored = JSON.parse(await fs.readFile(path.join(directory, 'manifest.json'), 'utf8'));
  const { eventsSha256, fixtureSha256, ...manifest } = stored;
  assert.match(eventsSha256, /^[0-9a-f]{64}$/, 'Missing event tape hash');
  const bytes = await fs.readFile(path.join(directory, 'events.ndjson'));
  assert.equal(sha256(bytes), eventsSha256, 'Event tape hash mismatch');
  const text = bytes.toString('utf8');
  assert(text.endsWith('\n'), 'Incomplete event tape');
  const events = text.trimEnd().split('\n').map((line) => JSON.parse(line));
  const fixture = validateFixture({ manifest, events });
  assert.equal(fixtureHash(fixture), fixtureSha256, 'Fixture hash mismatch');
  return fixture;
}
