import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { BUILD, ORIGINAL_SHA, JS_SHA, canonical, sha256 } from './fixture.mjs';
import { compareRgba } from './compare.mjs';
import { newOutput, options, writeJson, fail } from './replay-cli.mjs';

function firstDifference(expected, observed, location = '$') {
  if (Object.is(expected, observed)) return null;
  if (typeof expected !== typeof observed || expected === null || observed === null) {
    return { path: location, expected, observed };
  }
  if (Array.isArray(expected) || Array.isArray(observed)) {
    if (!Array.isArray(expected) || !Array.isArray(observed)) return { path: location, expected, observed };
    for (let index = 0; index < Math.max(expected.length, observed.length); ++index) {
      if (index >= expected.length) return { path: `${location}[${index}]`, expected: null, observed: observed[index], extra: true };
      if (index >= observed.length) return { path: `${location}[${index}]`, expected: expected[index], observed: null, missing: true };
      const result = firstDifference(expected[index], observed[index], `${location}[${index}]`);
      if (result) return result;
    }
    return null;
  }
  if (typeof expected === 'object') {
    for (const key of [...new Set([...Object.keys(expected), ...Object.keys(observed)])].sort()) {
      if (!Object.hasOwn(expected, key)) return { path: `${location}.${key}`, expected: null, observed: observed[key], extra: true };
      if (!Object.hasOwn(observed, key)) return { path: `${location}.${key}`, expected: expected[key], observed: null, missing: true };
      const result = firstDifference(expected[key], observed[key], `${location}.${key}`);
      if (result) return result;
    }
    return null;
  }
  return { path: location, expected, observed };
}

function exact(expected, observed) {
  const difference = firstDifference(expected, observed);
  return { passed: difference === null, expectedSha256: sha256(canonical(expected)),
    observedSha256: sha256(canonical(observed)), firstDifference: difference };
}

export function browserIdentity(report) {
  return { ...Object.fromEntries(['schema', 'build', 'originalSha256', 'jsSha256', 'role',
    'browserVersion', 'browserExecutableSha256', 'hostSha256', 'instrumentationSha256',
    'driverSha256', 'environment', 'frames', 'scenario', 'fixture', 'fixtureSha256', 'networkFixture']
    .map((name) => [name, report[name]])), cacheFixture: report.cacheFixture ?? null };
}

export function compareBrowserSamples(expected, observed) {
  assert.equal(canonical(browserIdentity(expected.report)), canonical(browserIdentity(observed.report)),
    'Original browser identity changed');
  const layers = {
    observation: exact(expected.observation, observed.observation),
    requests: exact(expected.report.requests, observed.report.requests),
    socketMessages: exact(expected.report.socketMessages ?? [], observed.report.socketMessages ?? []),
    serverMessages: exact(expected.report.serverMessages ?? [], observed.report.serverMessages ?? []),
    socketUpgrades: exact(expected.report.socketUpgrades ?? [], observed.report.socketUpgrades ?? []),
    networkDiagnostics: exact(expected.report.networkDiagnostics ?? [], observed.report.networkDiagnostics ?? []),
    steps: exact(expected.report.steps, observed.report.steps),
    captures: exact(expected.report.captures, observed.report.captures),
    pixels: compareRgba(expected.pixels, observed.pixels,
      expected.report.canvas.width, expected.report.canvas.height),
  };
  for (const capture of expected.report.captures) {
    const counterpart = observed.report.captures.find((entry) => entry.tag === capture.tag);
    if (counterpart) layers[`pixels:${capture.tag}`] = compareRgba(
      expected.capturePixels[capture.tag], observed.capturePixels[capture.tag], capture.width, capture.height);
  }
  return { passed: Object.values(layers).every((layer) => layer.passed), layers };
}

export async function loadBrowserSample(directory, { allowDeclaredSockets = false } = {}) {
  const source = path.resolve(directory);
  const reportBytes = await fs.readFile(path.join(source, 'report.json'));
  const observationBytes = await fs.readFile(path.join(source, 'observation.json'));
  const report = JSON.parse(reportBytes);
  const observation = JSON.parse(observationBytes);
  assert.equal(report.schema, 'florr.client-original-browser-probe/1');
  assert.equal(report.build, BUILD);
  assert.equal(report.originalSha256, ORIGINAL_SHA);
  assert.equal(report.jsSha256, JS_SHA);
  assert.equal(report.role, 'original');
  assert.equal(report.status, 'observed', 'Incomplete or blocked browser run cannot be calibrated');
  assert.equal(report.undeclared.length, 0);
  assert.equal(report.errors.length, 0);
  assert.equal(observation.state.errors.length, 0);
  if (allowDeclaredSockets) {
    assert(observation.state.sockets.every((socket) => socket.declared && socket.settled && socket.opened),
      'Unopened or undeclared browser socket');
  } else assert.equal(observation.state.sockets.length, 0);
  assert.equal(observation.state.pendingNetwork, 0);
  assert.equal(observation.state.pendingNetworkDeliveries, 0);
  assert.equal(observation.state.pendingSocketOpen, 0);
  assert.equal(observation.state.pendingSocketMessages, 0);
  assert.equal(observation.state.pendingIndexedDB ?? 0, 0);
  assert.equal(observation.state.pendingIDBTransactions ?? 0, 0);
  assert.equal(observation.state.overflow, false);
  assert.equal(observation.state.runtimeInitialized, true);
  assert(observation.state.events.length > 0 && observation.state.commands.length > 0, 'Empty browser observations');
  assert.equal(report.canvas.nonblank, true, 'Blank browser canvas cannot be calibrated');
  assert.equal(sha256(canonical(observation)), report.observationSha256, 'Browser observation hash mismatch');
  assert.equal(sha256(canonical(report.fixture)), report.fixtureSha256, 'Browser input fixture hash mismatch');
  const pixels = await fs.readFile(path.join(source, 'canvas.rgba'));
  assert.equal(sha256(pixels), report.canvas.rgbaSha256, 'Final pixel hash mismatch');
  const capturePixels = {};
  for (const capture of report.captures) {
    assert(/^[a-z0-9-]+\.rgba$/.test(capture.pixels), 'Unsafe capture path');
    assert(!Object.hasOwn(capturePixels, capture.tag), 'Duplicate capture');
    capturePixels[capture.tag] = await fs.readFile(path.join(source, capture.pixels));
    assert.equal(sha256(capturePixels[capture.tag]), capture.rgbaSha256, 'Capture pixel hash mismatch');
  }
  return { source, report, observation, pixels, capturePixels,
    reportSha256: sha256(reportBytes), observationFileSha256: sha256(observationBytes) };
}

export async function calibrateBrowser({ samples, out }) {
  assert(Array.isArray(samples) && samples.length >= 3, 'Original browser calibration requires at least three fresh runs');
  assert.equal(new Set(samples.map((sample) => path.resolve(sample))).size, samples.length, 'Duplicate original run');
  const runs = await Promise.all(samples.map(loadBrowserSample));
  const comparisons = runs.slice(1).map((sample, index) => ({
    first: 1, second: index + 2, ...compareBrowserSamples(runs[0], sample),
  }));
  const output = await newOutput(out);
  const manifest = {
    schema: 'florr.client-browser-original-baseline/1', role: 'original',
    identity: browserIdentity(runs[0].report), repeat: runs.length,
    status: comparisons.every((comparison) => comparison.passed) ? 'stable' : 'unstable',
    runs: runs.map((run) => ({ source: run.source, reportSha256: run.reportSha256,
      observationFileSha256: run.observationFileSha256, observationSha256: run.report.observationSha256,
      rgbaSha256: run.report.canvas.rgbaSha256 })),
    comparisons,
    excludedControllerMetadata: ['startupStep: real-time readiness poll count, never input to original code'],
    limitations: ['Original-original only; no candidate equivalence claim.',
      'Only the recorded offline scenario and declared native network failures are covered.'],
  };
  await writeJson(path.join(output, 'manifest.json'), manifest);
  return { output, manifest };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    const args = options({ sample: { type: 'string', multiple: true }, out: { type: 'string' } },
      'Usage: node tools/client/recovery/browser-stability.mjs --sample <run-1> --sample <run-2> --sample <run-3> --out <new-dir>\nExact original-only browser calibration, including every recorded import, state, input, request, native command and RGBA byte.');
    if (args) {
      const { output, manifest } = await calibrateBrowser({ samples: args.sample, out: args.out });
      console.log(JSON.stringify({ output, status: manifest.status, repeat: manifest.repeat }));
      if (manifest.status !== 'stable') process.exitCode = 1;
    }
  } catch (error) {
    fail(error);
  }
}
