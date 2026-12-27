import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import {
  BUILD, ORIGINAL_SHA, JS_SHA, COMPARISONS_VERSION, canonical, sha256, fixtureHash, validateFixture,
} from './fixture.mjs';
import { compareEvents } from './compare.mjs';

const directory = path.dirname(fileURLToPath(import.meta.url));
export const CAPABILITIES = Object.freeze({
  implemented: [
    'isolated-original-experience-function',
    'independent-process-three-run-calibration',
    'immutable-hashed-function-fixtures',
    'exact-typed-state-and-event-comparison',
    'comparator-mutation-self-tests',
    'exact-rgba-comparison',
  ],
  blocked: [
    'original-js-cold-start-browser-scheduler',
    'full-memory-write-order-and-alias-observation',
    'real-http-websocket-session-replay',
    'render-command-and-layer-capture',
    'original-browser-login-map-interaction-calibration',
    'real-input-routing-and-focus-traces',
    'full-task-harness-signoff',
  ],
});

export async function driverIdentity() {
  const files = [
    'fixture.mjs', 'compare.mjs', 'replay.mjs', 'original-runner.mjs',
  ];
  const hashes = {};
  for (const name of files) hashes[name] = sha256(await fs.readFile(path.join(directory, name)));
  return { files: hashes, sha256: sha256(canonical(hashes)), comparisonsVersion: COMPARISONS_VERSION };
}

export function environmentIdentity() {
  return {
    engine: 'node-webassembly', node: process.version, v8: process.versions.v8,
    platform: process.platform, architecture: process.arch, timezone: 'UTC', locale: 'en-US',
    browser: null, renderingBackend: null, viewport: null, dpr: null,
    scope: 'isolated-function-only',
  };
}

export async function runOriginalProcess(fixture) {
  validateFixture(fixture);
  return runProcess(path.join(directory, 'original-runner.mjs'), [], fixture);
}

export async function runProcess(script, args, fixture) {
  const child = spawn(process.execPath, [script, ...args], {
    stdio: ['pipe', 'pipe', 'pipe'], env: { PATH: process.env.PATH, TZ: 'UTC', LANG: 'en_US.UTF-8' },
    cwd: directory,
  });
  let output = '';
  let errorOutput = '';
  const limit = 32 * 1024 * 1024;
  child.stdout.on('data', (bytes) => {
    output += bytes;
    if (output.length > limit) child.kill('SIGKILL');
  });
  child.stderr.on('data', (bytes) => {
    errorOutput += bytes;
    if (errorOutput.length > limit) child.kill('SIGKILL');
  });
  const timer = setTimeout(() => child.kill('SIGKILL'), 30000);
  child.stdin.end(JSON.stringify(fixture));
  try {
    const result = await new Promise((resolve, reject) => {
      child.on('error', reject);
      child.on('close', (code, signal) => resolve({ code, signal }));
    });
    assert(output.length <= limit && errorOutput.length <= limit, 'Observation overflow');
    assert.equal(result.code, 0, `Replay process failed (${result.signal ?? result.code}): ${errorOutput}`);
    const execution = JSON.parse(output);
    assert.equal(execution.schema, 'florr.client-execution/1', 'Wrong execution schema');
    assert.equal(execution.build, BUILD, 'Execution build mismatch');
    assert.equal(execution.eventsConsumed, fixture.events.length, 'Event tape not fully consumed');
    assert(Array.isArray(execution.hostCalls) && execution.hostCalls.length === 0, 'Unexpected host calls');
    return execution;
  } finally {
    clearTimeout(timer);
    if (child.exitCode === null && child.signalCode === null) child.kill('SIGKILL');
  }
}

export async function calibrate(fixture, repeat = 3) {
  assert(Number.isInteger(repeat) && repeat >= 3, 'Original calibration requires at least three independent runs');
  const runs = [];
  for (let index = 0; index < repeat; ++index) {
    const run = await runOriginalProcess(fixture);
    assert.equal(run.role, 'original', 'Calibration only accepts the original');
    assert.equal(run.originalSha256, ORIGINAL_SHA, 'Original identity mismatch');
    assert.equal(run.transformation.codeAndDataUnchanged, true, 'Original code or data changed');
    runs.push(run);
  }
  const comparisons = runs.slice(1).map((run, index) => compareEvents(
    runs[0].observations, run.observations,
    { caseId: fixture.manifest.caseId, kind: 'original-original', run: index + 2 },
  ));
  return { runs, comparisons, stable: comparisons.every((comparison) => comparison.passed) };
}

export function baselineIdentity(fixture, driver, environment) {
  return {
    build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    fixtureSha256: fixtureHash(fixture), driverSha256: driver.sha256,
    environmentSha256: sha256(canonical(environment)), comparisonsVersion: COMPARISONS_VERSION,
  };
}

export function validateBaselineManifest(manifest, fixture, driver, environment) {
  assert.equal(manifest.schema, 'florr.client-baseline/1', 'Wrong baseline schema');
  assert.equal(manifest.role, 'original', 'A baseline must be original-only');
  assert.equal(manifest.status, 'stable', 'An unstable or incomplete baseline cannot be compared');
  assert(manifest.repeat >= 3, 'Baseline lacks original repetitions');
  assert.equal(canonical(manifest.identity), canonical(baselineIdentity(fixture, driver, environment)),
    'Baseline identity invalidated by fixture, environment, original, or driver change');
  assert.equal(manifest.caseId, fixture.manifest.caseId, 'Baseline case mismatch');
  assert.equal(manifest.suite, fixture.manifest.suite, 'Baseline suite mismatch');
  assert.equal(manifest.eventCount, fixture.events.length, 'Baseline event tape incomplete');
  assert.equal(manifest.runs.length, manifest.repeat, 'Missing baseline run shard');
  assert.equal(new Set(manifest.runs.map((run) => run.file)).size, manifest.repeat, 'Duplicate baseline run');
}
