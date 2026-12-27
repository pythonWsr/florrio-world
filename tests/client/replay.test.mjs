import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';
import {
  experienceFixture, validateFixture, writeFixture, readFixture, fixtureHash, canonical, sha256,
} from '../../tools/client/recovery/fixture.mjs';
import { compareEvents, compareRgba } from '../../tools/client/recovery/compare.mjs';
import { writeJson } from '../../tools/client/recovery/replay-cli.mjs';
import { runOriginalProcess, calibrate } from '../../tools/client/recovery/replay.mjs';
import { createBaseline } from '../../tools/client/recovery/baseline.mjs';
import {
  checkComparatorMutations, checkIdentityMutations, mutationControl,
} from '../../tools/client/recovery/check-harness.mjs';

test('experience fixture is deterministic, versioned, and has all 398 original boundary inputs', () => {
  const fixture = experienceFixture();
  assert.equal(canonical(fixture), canonical(experienceFixture()));
  assert.equal(fixture.events.filter((event) => event.shard === 'boundaries' && event.kind === 'update').length, 398);
  assert.equal(fixture.events.length, 822);
  assert.equal(fixtureHash(fixture).length, 64);
  const unknown = structuredClone(fixture);
  unknown.events[0].args.ignored = true;
  assert.throws(() => validateFixture(unknown), /Unsupported field/);
});

test('fixture files have event and combined hashes, never overwrite, and reject incomplete tapes', async () => {
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'client-replay-fixture-'));
  const directory = path.join(temporary, 'fixture');
  const fixture = experienceFixture();
  await writeFixture(directory, fixture);
  assert.deepEqual(await readFixture(directory), fixture);
  await assert.rejects(writeFixture(directory, fixture), /EEXIST/);
  await fs.appendFile(path.join(directory, 'events.ndjson'), '{}\n');
  await assert.rejects(readFixture(directory), /hash mismatch/);
});

test('real original function has unchanged code/data and zero host calls, including extreme i64 inputs', async () => {
  const fixture = experienceFixture();
  const result = await runOriginalProcess(fixture);
  assert.equal(result.eventsConsumed, 822);
  assert.equal(result.transformation.codeAndDataUnchanged, true);
  assert.equal(result.hostCalls.length, 0);
  assert.equal(result.observations.length, 822);
  assert.equal(result.observations[1].value.displayedLevel, 1);
  assert.equal(result.observations[3].value.displayedLevel, 2);
  assert.deepEqual(result.observations.at(-1).value,
    { totalExperience: '0', displayedLevel: 1, experienceRemainder: '0' });
});

test('three independent original processes produce identical typed observations', async () => {
  const result = await calibrate(experienceFixture(), 3);
  assert(result.stable);
  assert.equal(result.comparisons.length, 2);
  assert(result.comparisons.every((item) => item.comparedCount === 822 && item.passed));
  await assert.rejects(calibrate(experienceFixture(), 2), /at least three/);
});

test('baseline is original-only, hashes every run, and cannot overwrite a previous run', async () => {
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'client-replay-baseline-'));
  const output = path.join(temporary, 'baseline');
  const { manifest } = await createBaseline({ suite: 'experience-boundaries', repeat: 3, out: output });
  assert.equal(manifest.role, 'original');
  assert.equal(manifest.status, 'stable');
  assert.equal(manifest.runs.length, 3);
  assert(manifest.runs.every((run) => /^[0-9a-f]{64}$/.test(run.sha256)));
  await assert.rejects(createBaseline({ suite: 'experience-boundaries', repeat: 3, out: output }), /EEXIST/);
  await assert.rejects(createBaseline({ suite: 'settings-adjacent-rows', repeat: 3,
    out: path.join(temporary, 'wrong-suite') }), /not implemented/);
});

test('each single mutation reports the specified first event and exact field', () => {
  const result = checkComparatorMutations();
  assert.equal(result.results.length, 19);
  assert(result.negative.passed);
  assert.equal(result.missing.firstDifference.observedEvent, null);
  assert.equal(result.unexpected.firstDifference.expectedEvent, null);
  assert.equal(canonical(JSON.parse(JSON.stringify(result))), canonical(result));
});

test('wrong identities, incomplete shards and empty selections fail closed', async () => {
  const result = await checkIdentityMutations();
  assert.equal(result.length, 10);
  assert(result.every((item) => item.rejected));
});

test('comparison refuses empty evidence, unsafe numbers and extra fields', () => {
  assert.throws(() => compareEvents([], []), /Empty observations/);
  const expected = mutationControl();
  for (const unsafe of [-0, NaN, Infinity, -Infinity, 0.5, Number.MAX_SAFE_INTEGER + 1]) {
    const observed = structuredClone(expected);
    observed[0].value.byte = unsafe;
    assert.throws(() => compareEvents(expected, observed), /Unsafe JSON number/);
  }
  const extra = structuredClone(expected);
  extra[0].value.extra = 1;
  assert.equal(compareEvents(expected, extra).firstDifference.path, '$.value.extra');
});

test('evidence serialization rejects JSON coercions before writing and keeps float bits lossless', async () => {
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'client-replay-numbers-'));
  for (const [index, value] of [-0, NaN, Infinity, -Infinity, 0.5, Number.MAX_SAFE_INTEGER + 1].entries()) {
    const file = path.join(temporary, `unsafe-${index}.json`);
    assert.throws(() => canonical({ value }), /Unsafe JSON number/);
    await assert.rejects(writeJson(file, { value }), /Unsafe JSON number/);
    await assert.rejects(fs.stat(file), /ENOENT/);
  }
  for (const value of [undefined, () => 0, Symbol('value'), 1n, new Date(), [,]]) {
    assert.throws(() => canonical({ value }), /Unsupported JSON value|Non-JSON object/);
  }
  const bits = ['0000000000000000', '0000000000000080', '010000000000f87f',
    '000000000000f07f', '000000000000f0ff', '000000000000e03f'];
  const documents = [null, ...bits.map((f64le) => ({ f64le }))];
  const hashes = new Set();
  for (const [index, value] of documents.entries()) {
    const document = { value };
    const file = path.join(temporary, `typed-${index}.json`);
    await writeJson(file, document);
    const restored = JSON.parse(await fs.readFile(file, 'utf8'));
    assert.deepEqual(restored, document);
    assert.equal(canonical(restored), canonical(document));
    assert.equal(sha256(canonical(restored)), sha256(canonical(document)));
    hashes.add(sha256(canonical(restored)));
  }
  assert.equal(hashes.size, documents.length, 'null, signed zeros, NaN, infinity and fractions must not alias');
  const positiveZero = mutationControl();
  positiveZero[0].value.byte = { f64le: bits[0] };
  const negativeZero = structuredClone(positiveZero);
  negativeZero[0].value.byte = { f64le: bits[1] };
  assert.equal(compareEvents(positiveZero, negativeZero).passed, false);
});

test('RGBA comparison is exact, checks dimensions, and does not dilute a single changed pixel', () => {
  const expected = new Uint8Array(1280 * 720 * 4);
  const observed = expected.slice();
  observed[4 * 1280 + 4 * 2 + 3] = 1;
  const result = compareRgba(expected, observed, 1280, 720);
  assert.equal(result.passed, false);
  assert.equal(result.changedPixels, 1);
  assert.deepEqual(result.firstDifference, { x: 2, y: 1, channel: 3, expected: 0, observed: 1 });
  assert.throws(() => compareRgba(expected, observed.subarray(4), 1280, 720), /Missing candidate/);
});

test('browser probe help and invalid options do not launch a browser or create evidence', async () => {
  const script = fileURLToPath(new URL('../../tools/client/recovery/browser-original.mjs', import.meta.url));
  const run = (args) => spawnSync(process.execPath, [script, ...args], {
    encoding: 'utf8', timeout: 5000, env: { ...process.env, WORLD_BROWSER: '/missing-browser-for-cli-test' },
  });
  const help = run(['--help']);
  assert.equal(help.status, 0, help.stderr);
  assert.match(help.stdout, /Original-only browser investigation/);
  const missing = run([]);
  assert.equal(missing.status, 1);
  assert.match(missing.stderr, /Missing --out/);
  const unknown = run(['--unknown']);
  assert.equal(unknown.status, 1);
  assert.match(unknown.stderr, /Unknown option/);
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'client-browser-probe-cli-'));
  for (const frames of ['0', '601', '1.5', 'NaN']) {
    const output = path.join(temporary, `invalid-${frames}`);
    const invalid = run(['--out', output, '--frames', frames]);
    assert.equal(invalid.status, 1);
    assert.match(invalid.stderr, /Frame count must be 1\.\.600/);
    await assert.rejects(fs.stat(output), /ENOENT/);
  }
});
