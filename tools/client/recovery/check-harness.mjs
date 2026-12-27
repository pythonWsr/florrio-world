import assert from 'node:assert/strict';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { BUILD, experienceFixture } from './fixture.mjs';
import { validateFixture } from './fixture.mjs';
import { compareEvents, compareRgba } from './compare.mjs';
import {
  calibrate, baselineIdentity, driverIdentity, environmentIdentity, validateBaselineManifest, CAPABILITIES,
} from './replay.mjs';
import { options, newOutput, writeJson, fail } from './replay-cli.mjs';

const clone = (value) => structuredClone(value);

export function mutationControl() {
  const values = [
    ['state', 'sparse-byte', { field: 7, byte: 255, nextField: 8 }],
    ['network', 'repeated-command', { connection: 'socket-a', cursorBits: 16, bytes: '0001' }],
    ['network', 'connection', { connection: 'socket-b', cursorBits: 16, bytes: '0001' }],
    ['network', 'outbound', { connection: 'socket-a', bytes: '0102', direction: 'out' }],
    ['storage', 'write', { key: 'setting', value: '1' }],
    ['lifecycle', 'release', { resource: 'canvas:1', generation: 1 }],
    ['input', 'hit', { xCss: 20, yCss: 10, hit: 'hide-other-petals' }],
    ['input', 'focus', { focus: 'chat', action: null }],
    ['command', 'offscreen', { pass: 'offscreen', surface: 2, op: 'fillRect', x: 10, y: 20 }],
    ['layer', 'composition', { order: ['world', 'hud'] }],
    ['pixel', 'rgba', { width: 2, height: 1, rgba: [255, 0, 0, 255, 0, 0, 0, 0] }],
    ['frame', 'blink', { visible: true }],
    ['command', 'glyph', { textUtf8: '41', glyph: 'A' }],
    ['dispatch', 'table', { slot: 7, target: 2544 }],
    ['host', 'random', { readOrdinal: 1, bits: '3fe0000000000000' }],
    ['coverage', 'inventory', { ids: ['function:1', 'function:2'] }],
    ['coverage', 'test-reference', { tests: ['core.test.mjs'] }],
    ['coverage', 'environment', { environments: ['desktop-1280', 'desktop-1920'] }],
  ];
  return values.map(([layer, kind, value], index) => ({
    ordinal: index + 1, seq: index + 1, timeUs: index * 16000, frame: index,
    phase: 'task', layer, kind, obligation: `comparator-self-test/${kind}`, value,
  }));
}

export function checkComparatorMutations() {
  const control = mutationControl();
  const mutations = [
    ['sparse-write-removed', 1, '$.value.byte', (events) => { events[0].value.byte = 0; }],
    ['repeat-consumption-removed', 2, '$.value.cursorBits', (events) => { events[1].value.cursorBits = 8; }],
    ['physical-connection-swapped', 3, '$.value.connection', (events) => { events[2].value.connection = 'socket-a'; }],
    ['outbound-byte', 4, '$.value.bytes', (events) => { events[3].value.bytes = '0103'; }],
    ['outbound-one-frame-late', 4, '$.frame', (events) => { ++events[3].frame; }],
    ['storage-write-removed', 5, '$.value.value', (events) => { events[4].value.value = null; }],
    ['release-removed', 6, '$.value.resource', (events) => { events[5].value.resource = null; }],
    ['hit-boundary', 7, '$.value.hit', (events) => { events[6].value.hit = null; }],
    ['focus-leaked-game-input', 8, '$.value.action', (events) => { events[7].value.action = 'move'; }],
    ['offscreen-draw-removed', 9, '$.value.op', (events) => { events[8].value.op = null; }],
    ['layer-order', 10, '$.value.order[0]', (events) => { events[9].value.order.reverse(); }],
    ['one-pixel', 11, '$.value.rgba[0]', (events) => { events[10].value.rgba[0] = 254; }],
    ['one-frame-blink-missing', 12, '$.value.visible', (events) => { events[11].value.visible = false; }],
    ['glyph-substitution', 13, '$.value.glyph', (events) => { events[12].value.glyph = 'B'; }],
    ['table-slot', 14, '$.value.target', (events) => { events[13].value.target = 379; }],
    ['random-read-removed', 15, '$.value.readOrdinal', (events) => { events[14].value.readOrdinal = null; }],
    ['inventory-item-removed', 16, '$.value.ids[1]', (events) => { events[15].value.ids.pop(); }],
    ['test-reference-removed', 17, '$.value.tests[0]', (events) => { events[16].value.tests.pop(); }],
    ['environment-removed', 18, '$.value.environments[1]', (events) => { events[17].value.environments.pop(); }],
  ];
  const results = [];
  for (const [id, ordinal, location, mutate] of mutations) {
    const observed = clone(control);
    mutate(observed);
    const result = compareEvents(control, observed, { caseId: id });
    assert.equal(result.passed, false, `Mutation ${id} escaped detection`);
    assert.equal(result.firstDifference.ordinal, ordinal, `Wrong first ordinal for ${id}`);
    assert.equal(result.firstDifference.path, location, `Wrong first field for ${id}`);
    results.push({ id, expectedFirstDifference: { ordinal, path: location }, result });
  }
  const missing = compareEvents(control, control.slice(0, -1));
  assert.equal(missing.missing, 1);
  assert.equal(missing.firstDifference.ordinal, control.length);
  const extra = clone(control);
  extra.push({ ...clone(control.at(-1)), ordinal: control.length + 1 });
  const unexpected = compareEvents(control, extra);
  assert.equal(unexpected.unexpected, 1);
  assert.equal(unexpected.firstDifference.ordinal, control.length + 1);
  const negative = compareEvents(control, clone(control), { caseId: 'synthetic-unmodified-negative' });
  assert(negative.passed, 'Unmodified comparator control was rejected');
  const rgba = compareRgba(Uint8Array.of(0, 0, 0, 0), Uint8Array.of(1, 0, 0, 0), 1, 1);
  assert.equal(rgba.passed, false);
  assert.deepEqual(rgba.firstDifference, { x: 0, y: 0, channel: 0, expected: 0, observed: 1 });
  return { results, missing, unexpected, negative, rgba };
}

export async function checkIdentityMutations() {
  const fixture = experienceFixture();
  const driver = await driverIdentity();
  const environment = environmentIdentity();
  const manifest = {
    schema: 'florr.client-baseline/1', role: 'original', status: 'stable', repeat: 3,
    caseId: fixture.manifest.caseId, suite: fixture.manifest.suite, eventCount: fixture.events.length,
    identity: baselineIdentity(fixture, driver, environment),
    runs: [{ file: 'original-1.json' }, { file: 'original-2.json' }, { file: 'original-3.json' }],
  };
  const mutations = [
    ['wrong-build', (value) => { value.manifest.build = `${BUILD.slice(0, -1)}0`; }],
    ['empty-suite', (value) => { value.events = []; }],
    ['missing-shard', (value) => { value.events = value.events.filter((event) => event.shard !== 'limits'); }],
    ['event-gap', (value) => { ++value.events[1].seq; }],
    ['unknown-event-field', (value) => { value.events[0].ignore = true; }],
  ];
  const results = [];
  for (const [id, mutate] of mutations) {
    const value = clone(fixture);
    mutate(value);
    assert.throws(() => validateFixture(value), undefined, `Identity mutation ${id} escaped detection`);
    results.push({ id, rejected: true });
  }
  for (const [id, mutate] of [
    ['missing-run-shard', (value) => { value.runs.pop(); }],
    ['wrong-driver', (value) => { value.identity.driverSha256 = '0'.repeat(64); }],
    ['wrong-environment', (value) => { value.identity.environmentSha256 = '0'.repeat(64); }],
    ['wrong-baseline-role', (value) => { value.role = 'candidate'; }],
    ['unstable-baseline', (value) => { value.status = 'unstable'; }],
  ]) {
    const value = clone(manifest);
    mutate(value);
    assert.throws(() => validateBaselineManifest(value, fixture, driver, environment),
      undefined, `Baseline mutation ${id} escaped detection`);
    results.push({ id, rejected: true });
  }
  return results;
}

export async function checkHarness({ suite, out }) {
  assert.equal(suite, 'mutations', 'Only the mutations suite exists');
  const output = await newOutput(out);
  const comparator = checkComparatorMutations();
  const identity = await checkIdentityMutations();
  const originalControl = await calibrate(experienceFixture(), 3);
  assert(originalControl.stable, 'Original negative control was unstable');
  await writeJson(path.join(output, 'original-negative-control.json'), originalControl);
  const report = {
    schema: 'florr.client-harness-check/1', passed: true,
    scope: 'Comparator self-tests plus actual original isolated-function negative control.',
    disclaimer: 'Synthetic mutation observations verify comparison mechanics, not original browser behavior or full H4 acceptance.',
    comparator, identity, originalNegativeControl: { repeat: 3, stable: true, file: 'original-negative-control.json' },
    capabilities: CAPABILITIES,
    taskAcceptance: { H1: 'blocked', H2: 'partial', H3: 'blocked', H4: 'blocked' },
  };
  await writeJson(path.join(output, 'report.json'), report);
  return { output, report };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    const args = options({ suite: { type: 'string' }, out: { type: 'string' } },
      'Usage: client:check-harness --suite mutations --out <new-dir>\nComparator self-tests do not constitute complete browser harness acceptance.');
    if (args) {
      const { output, report } = await checkHarness(args);
      console.log(JSON.stringify({ output, passed: report.passed,
        mutations: report.comparator.results.length, identityRejections: report.identity.length,
        taskAcceptance: report.taskAcceptance }));
    }
  } catch (error) { fail(error); }
}
