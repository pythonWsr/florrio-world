import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { decodeCanvasCommands } from './canvas-commands.mjs';
import { replayCommandScenarios } from './canvas-command-replay.mjs';
import { compareWebPixels } from './web-render-compare.mjs';
import { webStateBuild, webStateInputs, webStateHash } from './web-state-inputs.mjs';
import {
  bindWebStateCandidate, expectedWebStateDependencies, expectedWebStateEnvironment,
  expectedWebStatePacket, rederiveOriginalWebStateIdentity, validateWebStateImports,
} from './web-state-provenance.mjs';

const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const root = fileURLToPath(new URL('../../../', import.meta.url));
const originalSha256 = '049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42';
const jsSha256 = 'bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef';
const hexHash = value => typeof value === 'string' && /^[0-9a-f]{64}$/.test(value);
const u32 = value => Number.isSafeInteger(value) && value >= 0 && value <= 0xffffffff;
const sourceHash = name => hash(readFileSync(path.join(root, 'tools/client/recovery', name)));
const fixture = JSON.parse(JSON.stringify(webStateInputs()));

function identities(values, label) {
  assert(Array.isArray(values) && values.length > 0, `Missing ${label}`);
  const seen = new Map();
  for (const value of values) {
    assert(typeof value?.path === 'string' && value.path && hexHash(value.sha256), `Invalid ${label}`);
    assert(!seen.has(value.path), `Duplicate ${label}`);
    seen.set(value.path, value.sha256);
  }
  return seen;
}

export function validateWebState(report, role, { candidateDirectory } = {}) {
  assert(['original', 'candidate'].includes(role), 'Unknown Web state role');
  assert.equal(report?.schema, `florr.web-state-${role}/1`, 'Wrong Web state schema');
  assert.equal(report.role, role, 'Wrong Web state role');
  assert.equal(report.build, webStateBuild, 'Wrong Web state build');
  assert.equal(report.driverSha256, sourceHash(`web-state-${role}.mjs`), 'Changed Web state driver');
  const dependencies = identities(report.driverDependencies, 'Web state dependencies');
  assert.deepEqual(report.driverDependencies, expectedWebStateDependencies(role), 'Changed Web state dependencies');
  assert.equal(dependencies.get('tools/client/recovery/web-state-inputs.mjs'),
    sourceHash('web-state-inputs.mjs'), 'Changed Web state input driver');
  if (role === 'original') {
    assert.equal(report.originalSha256, originalSha256, 'Wrong original Wasm');
    assert.equal(report.jsSha256, jsSha256, 'Wrong original JS');
    const original = rederiveOriginalWebStateIdentity();
    for (const field of ['instrumentation', 'instrumentedSha256', 'unchangedSections', 'originFunctions']) {
      assert.deepEqual(report[field], original[field], `Wrong original Web state ${field}`);
    }
    assert.equal(dependencies.get('tools/client/recovery/world-probe.mjs'),
      sourceHash('world-probe.mjs'), 'Changed original world driver');
    assert(Array.isArray(report.unchangedSections) && report.unchangedSections.length > 0,
      'Missing original sections');
    const sections = new Map();
    for (const section of report.unchangedSections) {
      assert(u32(section.id) && hexHash(section.sha256) && !sections.has(section.id),
        'Invalid original section identity');
      sections.set(section.id, section.sha256);
    }
    assert(sections.has(10) && sections.has(11), 'Original code/data identities are required');
    assert(Array.isArray(report.originFunctions) && report.originFunctions.length > 0,
      'Missing original function identities');
    const functions = new Map();
    for (const value of report.originFunctions) {
      assert(u32(value.function) && u32(value.fileOffset) && value.bytes > 0 &&
        Number.isSafeInteger(value.bytes) && hexHash(value.sha256) && !functions.has(value.function),
      'Invalid original function identity');
      functions.set(value.function, value);
    }
    for (const index of [1558, 1568]) assert(functions.has(index), 'Missing original Web path');
  } else {
    const candidate = report.candidate;
    assert(candidate && ['diagnostic', 'release'].includes(candidate.configuration), 'Missing candidate configuration');
    assert(hexHash(candidate.wasmSha256) && hexHash(candidate.manifestSha256), 'Missing candidate identity');
    assert(candidate.buildDriver?.path && hexHash(candidate.buildDriver.sha256), 'Missing build driver identity');
    const inputs = identities(candidate.inputs, 'candidate source inputs');
    for (const name of ['render/web_render.cpp', 'world/web_animation.cpp', 'world/web_arrival.cpp']) {
      assert(inputs.has(`client/${name}`), 'Missing Web candidate source');
    }
    assert.deepEqual(report.hostCalls, [], 'Unexpected candidate host call');
    assert.equal(dependencies.get('tools/client/recovery/candidate-runner.mjs'),
      sourceHash('candidate-runner.mjs'), 'Changed candidate runner');
    bindWebStateCandidate(candidate, candidateDirectory);
  }
  assert(report.environment && typeof report.environment === 'object', 'Missing Web state environment');
  for (const key of ['node', 'v8', 'platform', 'architecture', 'osRelease']) {
    assert(typeof report.environment[key] === 'string' && report.environment[key], `Missing environment ${key}`);
  }
  assert.equal(report.environment.endianness, 'LE', 'Unsupported Web state byte order');
  assert.deepEqual(report.environment, expectedWebStateEnvironment(), 'Changed Web state execution environment');
  assert.equal(report.result, role === 'original' ? 'observed-not-accepted' : 'captured-not-compared',
    'Wrong Web state observation result');
  assert(Array.isArray(report.gaps) && report.gaps.length > 0 &&
    report.gaps.every(value => typeof value === 'string' && value), 'Missing Web state limitations');
  assert.deepEqual(report.inputFixture, fixture, 'Changed Web state fixture');
  assert.equal(report.inputFixtureSha256, webStateHash(fixture), 'Changed Web state fixture identity');
  assert(Array.isArray(report.observations) && report.observations.length === fixture.scenarios.length,
    'Missing Web state scenarios');
  const original = role === 'original' ? rederiveOriginalWebStateIdentity() : null;
  for (const [index, expected] of fixture.scenarios.entries()) {
    const observed = report.observations[index];
    assert.equal(observed?.id, expected.id, 'Missing or reordered Web state scenario');
    assert(Array.isArray(observed.frames) && observed.frames.length === expected.frames.length,
      'Missing Web state frames');
    if (role === 'original') validateWebStateImports(observed.imports, original);
    for (const [frame, input] of expected.frames.entries()) {
      const actual = observed.frames[frame];
      assert.equal(actual.frame, frame, 'Missing or reordered Web state frame');
      assert.deepEqual(actual.input, input, 'Changed Web state input');
      assert(u32(actual.progressBits) && u32(actual.phaseBits), 'Missing Web state bits');
      assert(typeof actual.commandsHex === 'string' && /^(?:[0-9a-f]{2})+$/.test(actual.commandsHex),
        'Missing Web state command bytes');
      const commands = Buffer.from(actual.commandsHex, 'hex');
      assert.equal(actual.commandBytes, commands.length, 'Wrong Web state command length');
      assert.equal(actual.commandSha256, hash(commands), 'Wrong Web state command digest');
      decodeCanvasCommands(commands);
      if (role === 'original') {
        assert.equal(actual.packetHex, expectedWebStatePacket(expected, frame), 'Changed original input packet');
      }
    }
  }
  return fixture;
}

export function webStateCommandScenarios(report, role, options) {
  validateWebState(report, role, options);
  return report.observations.map(({ id, frames }) => ({ id,
    frames: frames.map(({ frame, commandBytes, commandSha256, commandsHex }) =>
      ({ frame, commandBytes, commandSha256, commandsHex })) }));
}

export function compareWebStates(original, candidate, options) {
  validateWebState(original, 'original');
  validateWebState(candidate, 'candidate', options);
  assert.deepEqual(original.environment, candidate.environment, 'Different Web state environments');
  let comparedCount = 0, mismatches = 0, firstDifference = null;
  for (const [index, scenario] of original.observations.entries()) {
    for (const [frame, expected] of scenario.frames.entries()) {
      const actual = candidate.observations[index].frames[frame];
      let difference = null;
      for (const field of ['progressBits', 'phaseBits']) {
        if (expected[field] !== actual[field]) {
          difference = { field, expected: expected[field], actual: actual[field] };
          break;
        }
      }
      if (!difference && expected.commandsHex !== actual.commandsHex) {
        const left = Buffer.from(expected.commandsHex, 'hex'), right = Buffer.from(actual.commandsHex, 'hex');
        let offset = 0;
        while (offset < Math.min(left.length, right.length) && left[offset] === right[offset]) ++offset;
        difference = { field: 'commands', byteOffset: offset,
          expected: left[offset] ?? null, actual: right[offset] ?? null,
          expectedBytes: left.length, actualBytes: right.length };
      }
      if (difference) {
        ++mismatches;
        firstDifference ??= { scenario: scenario.id, frame, ...difference };
      }
      ++comparedCount;
    }
  }
  return { expectedCount: fixture.scenarios.reduce((sum, scenario) => sum + scenario.frames.length, 0),
    observedCount: comparedCount, comparedCount, mismatches, missing: 0, unexpected: 0,
    firstDifference, equal: mismatches === 0 };
}

async function main() {
  const args = process.argv.slice(2), options = new Map();
  if (args.length === 1 && args[0] === '--help') {
    console.log('Usage: node tools/client/recovery/web-state-compare.mjs --original <json> --candidate <json> --candidate-artifacts <build-dir> --out <new-dir> [--pixels]');
    return;
  }
  for (let index = 0; index < args.length; ++index) {
    const key = args[index];
    assert(['--original', '--candidate', '--candidate-artifacts', '--out', '--pixels'].includes(key), `Unknown option ${key}`);
    assert(!options.has(key), `Duplicate option ${key}`);
    if (key === '--pixels') options.set(key, true);
    else {
      const value = args[++index];
      assert(value && !value.startsWith('--'), `Missing option value ${key}`);
      options.set(key, value);
    }
  }
  assert(['--original', '--candidate', '--candidate-artifacts', '--out'].every(key => options.has(key)),
    'Missing comparison path or candidate artifacts');
  const originalBytes = await readFile(options.get('--original'));
  const candidateBytes = await readFile(options.get('--candidate'));
  const original = JSON.parse(originalBytes), candidate = JSON.parse(candidateBytes);
  const binding = { candidateDirectory: path.resolve(options.get('--candidate-artifacts')) };
  const commands = compareWebStates(original, candidate, binding), out = path.resolve(options.get('--out'));
  await mkdir(path.dirname(out), { recursive: true });
  await mkdir(out);
  const report = { schema: 'florr.web-state-comparison/1', build: webStateBuild,
    inputFixtureSha256: original.inputFixtureSha256,
    observationSha256: { original: hash(originalBytes), candidate: hash(candidateBytes) },
    candidate: candidate.candidate, commands, pixels: null,
    driverSha256: hash(await readFile(fileURLToPath(import.meta.url))),
    driverDependencies: ['web-state-provenance.mjs', 'wasm-inventory.mjs', 'web-state-inputs.mjs']
      .map(name => ({ path: `tools/client/recovery/${name}`, sha256: sourceHash(name) })),
    gaps: ['Explicit subsystem state and unit-axis context, not a natural browser entry.',
      'Reset starts an external cache epoch; deletion and native destruction remain open.',
      'Original host records have source-bound signatures; full sequence repeatability is a separate O/O check.',
      'Other renderer branches, aliases and the complete environment matrix remain unaccepted.'] };
  if (options.has('--pixels') && commands.equal) {
    const expected = await replayCommandScenarios({ scenarios: webStateCommandScenarios(original, 'original'),
      out: path.join(out, 'original-pixels'), repeat: 3 });
    const actual = await replayCommandScenarios({ scenarios: webStateCommandScenarios(candidate, 'candidate', binding),
      out: path.join(out, 'candidate-pixels'), repeat: 1 });
    report.pixels = compareWebPixels(expected, actual);
  }
  report.result = commands.equal && (!options.has('--pixels') || report.pixels?.equal)
    ? 'bounded-subsystem-compared-not-client-accepted' : 'different';
  await writeFile(path.join(out, 'comparison.json'), `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Web states ${candidate.candidate.configuration}: ${commands.comparedCount} frames; ${report.result}; ${out}`);
  if (report.result === 'different') process.exitCode = 1;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try { await main(); }
  catch (error) { console.error(error.stack); process.exitCode = 1; }
}
