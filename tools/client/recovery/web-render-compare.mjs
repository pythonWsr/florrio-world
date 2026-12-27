import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { version as acornVersion } from 'acorn';
import { decodeCanvasCommands } from './canvas-commands.mjs';
import { extractCommandInterpreter, replayCommandScenarios } from './canvas-command-replay.mjs';
import { webBuild, webInputHash, webRenderInputs } from './web-render-inputs.mjs';
import { bindWebStateCandidate, expectedWebStateEnvironment, rederiveOriginalWebStateIdentity,
  validateWebStateImports } from './web-state-provenance.mjs';

const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const originalSha256 = '049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42';
const jsSha256 = 'bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef';
const replaySchema = 'florr.native-command-pixel-replay/1';
const replayRole = 'frozen-js-command-interpreter';
const interpreterSchema = 'florr.original-command-interpreter/1';
const replayRoot = path.resolve(fileURLToPath(new URL('../../../', import.meta.url)));
const replayDriverPath = path.join(replayRoot, 'tools/client/recovery/canvas-command-replay.mjs');
const replayDependencyPath = path.join(replayRoot, 'tools/client/recovery/canvas-commands.mjs');
const replayJsPath = path.join(replayRoot, 'reference/52618cae/client.js');
const expectedInterpreter = extractCommandInterpreter(readFileSync(replayJsPath));
const expectedParser = {
  version: acornVersion,
  sha256: hash(readFileSync(fileURLToPath(import.meta.resolve('acorn')))),
};
const expectedDriverSha256 = hash(readFileSync(replayDriverPath));
const expectedDependencySha256 = hash(readFileSync(replayDependencyPath));
const sourceIdentity = relative => ({ path: relative,
  sha256: hash(readFileSync(path.join(replayRoot, relative))) });

function originalPacket(scenario, fixture) {
  const encodedHandle = Buffer.alloc(4);
  const handle = 32769;
  encodedHandle.writeUInt32LE(((handle << 17) | (handle >>> 15)) >>> 0);
  const coordinates = Buffer.alloc(12);
  coordinates.writeFloatLE(fixture.radius);
  coordinates.writeFloatLE(-456.75, 4);
  coordinates.writeFloatLE(123.25, 8);
  const full = Buffer.concat([encodedHandle,
    Buffer.from([202 ^ (scenario.arriving ? 128 : 0), 5, 2, 1, 3]),
    coordinates, Buffer.alloc(6)]);
  const sparse = Buffer.concat([encodedHandle,
    Buffer.from([203, 1, 26, 2, 0, 8, 33, scenario.value, 1])]);
  const body = Buffer.concat([Buffer.alloc(3), full, sparse, Buffer.alloc(4)]);
  const length = [];
  for (let value = body.length; ; value = Math.floor(value / 128)) {
    length.push((value & 127) | (value > 127 ? 128 : 0));
    if (value <= 127) break;
  }
  return Buffer.concat([Buffer.from([1, 0, ...length]), body, Buffer.alloc(6)]).toString('hex');
}

function firstDifference(expected, actual, field = '') {
  if (Object.is(expected, actual)) return null;
  if (!expected || !actual || typeof expected !== 'object' || typeof actual !== 'object' ||
    Array.isArray(expected) !== Array.isArray(actual)) return { field, expected, actual };
  const keys = [...new Set([...Object.keys(expected), ...Object.keys(actual)])];
  for (const key of keys) {
    const current = field ? `${field}.${key}` : key;
    if (!Object.hasOwn(expected, key) || !Object.hasOwn(actual, key)) {
      return { field: current, expected: expected[key], actual: actual[key],
        expectedPresent: Object.hasOwn(expected, key), actualPresent: Object.hasOwn(actual, key) };
    }
    const difference = firstDifference(expected[key], actual[key], current);
    if (difference) return difference;
  }
  return null;
}

export function validateWebObservation(report, role, { candidateDirectory } = {}) {
  assert(['original', 'candidate'].includes(role), 'Unknown Web observation role');
  assert(report && typeof report === 'object' && !Array.isArray(report), 'Missing Web observation');
  assert.equal(report.schema, role === 'original' ? 'client.world-subsystem-observation/1' :
    'florr.web-render-candidate/1', 'Wrong Web observation schema');
  assert.equal(report.build, webBuild, 'Wrong Web build');
  assert.equal(report.mode, `${role}-subsystem`, 'Wrong Web observation role');
  assert(hexSha256(report.driverSha256), 'Missing Web observation driver identity');
  assert(Array.isArray(report.driverDependencies) && report.driverDependencies.length > 0,
    'Missing Web observation dependencies');
  const dependencies = new Map();
  for (const entry of report.driverDependencies) {
    assert(typeof entry?.path === 'string' && entry.path && hexSha256(entry.sha256),
      'Invalid Web observation dependency');
    assert(!dependencies.has(entry.path), 'Duplicate Web observation dependency');
    dependencies.set(entry.path, entry.sha256);
  }
  assert(dependencies.has('tools/client/recovery/web-render-inputs.mjs'), 'Missing shared input identity');
  const driver = role === 'original' ? 'world-probe.mjs' : 'web-render-probe.mjs';
  assert.equal(report.driverSha256, sourceIdentity(`tools/client/recovery/${driver}`).sha256,
    'Changed Web observation driver');
  assert.deepEqual(report.driverDependencies, (role === 'original'
    ? ['tools/client/runtime-layout.mjs', 'tools/client/recovery/web-render-inputs.mjs']
    : ['tools/client/recovery/candidate-runner.mjs', 'tools/client/recovery/web-render-inputs.mjs'])
    .map(sourceIdentity), 'Changed Web observation dependencies');
  for (const key of ['node', 'v8', 'platform', 'architecture', 'osRelease']) {
    assert(typeof report.environment?.[key] === 'string' && report.environment[key],
      `Missing Web observation environment ${key}`);
  }
  assert.equal(report.environment.endianness, 'LE', 'Unsupported Web observation endianness');
  assert.deepEqual(report.environment, expectedWebStateEnvironment(), 'Changed Web execution environment');
  assert.equal(report.result, role === 'original' ? 'observed-not-accepted' : 'captured-not-compared',
    'Wrong Web observation result');
  assert(Array.isArray(report.gaps) && report.gaps.length > 0 &&
    report.gaps.every(value => typeof value === 'string' && value), 'Missing Web observation limitations');
  const original = role === 'original' ? rederiveOriginalWebStateIdentity() : null;
  if (original) {
    assert.equal(report.caseId, 'web-arrival', 'Wrong original Web case');
    assert.equal(report.originalSha256, originalSha256, 'Wrong original identity');
    assert.equal(report.jsSha256, jsSha256, 'Wrong original JS identity');
    assert.equal(report.instrumentation?.kind, 'exports-only', 'Pixels require unchanged original code/data');
    assert(hexSha256(report.instrumentedSha256), 'Missing exports-only artifact identity');
    assert(Array.isArray(report.originFunctions) && report.originFunctions.length > 0,
      'Missing original function identities');
    const functions = new Set();
    for (const entry of report.originFunctions) {
      assert(Number.isSafeInteger(entry?.function) && entry.function >= 362 &&
        Number.isSafeInteger(entry.fileOffset) && entry.fileOffset >= 0 &&
        Number.isSafeInteger(entry.bytes) && entry.bytes > 0 && hexSha256(entry.sha256),
      'Invalid original function identity');
      assert(!functions.has(entry.function), 'Duplicate original function identity');
      functions.add(entry.function);
    }
    assert(functions.has(1558) && functions.has(1568), 'Missing Web renderer or decoder identity');
    assert(Array.isArray(report.unchangedSections) &&
      report.unchangedSections.some(entry => entry.id === 10 && hexSha256(entry.sha256)) &&
      report.unchangedSections.some(entry => entry.id === 11 && hexSha256(entry.sha256)),
    'Missing unchanged original code or data identity');
    for (const field of ['instrumentation', 'instrumentedSha256', 'unchangedSections', 'originFunctions']) {
      assert.deepEqual(report[field], original[field], `Changed original Web ${field}`);
    }
    assert.deepEqual(report.functions, { constructWorld: 1514, consumeWorld: 1568, drawEntity: 1558,
      installPlayer: 650, expm1: 392, nextafter: 388 }, 'Changed original Web function map');
  } else {
    assert(['diagnostic', 'release'].includes(report.candidate?.configuration), 'Missing candidate configuration');
    assert(hexSha256(report.candidate.wasmSha256), 'Missing candidate identity');
    assert(hexSha256(report.candidate.manifestSha256), 'Missing candidate manifest identity');
    assert.equal(report.candidate.buildDriver?.path, 'tools/client/recovery/build.mjs',
      'Wrong candidate build driver');
    assert(hexSha256(report.candidate.buildDriver.sha256), 'Missing candidate build driver identity');
    assert(Array.isArray(report.candidate.inputs) && report.candidate.inputs.length > 0,
      'Missing candidate source identities');
    const sources = new Set();
    for (const input of report.candidate.inputs) {
      assert(typeof input?.path === 'string' && input.path.startsWith('client/') &&
        !input.path.split('/').includes('..') && Number.isSafeInteger(input.bytes) &&
        input.bytes > 0 && hexSha256(input.sha256), 'Invalid candidate source identity');
      assert(!sources.has(input.path), 'Duplicate candidate source identity');
      sources.add(input.path);
    }
    assert(sources.has('client/render/web_render.cpp'), 'Missing candidate Web renderer source');
    assert.deepEqual(report.hostCalls, [], 'Unexpected candidate host calls');
    bindWebStateCandidate(report.candidate, candidateDirectory);
  }
  assert(report.inputFixture && typeof report.inputFixture === 'object', 'Missing external Web inputs');
  const expected = webRenderInputs(report.inputFixture?.rootTranslation);
  assert.deepEqual(report.inputFixture, expected, 'Changed or incomplete external Web inputs');
  assert.equal(report.inputFixtureSha256, webInputHash(expected), 'Changed external Web input identity');
  assert.equal(report.observations?.length, expected.scenarios.length, 'Missing or extra Web scenarios');
  for (const [index, scenario] of report.observations.entries()) {
    const input = expected.scenarios[index];
    for (const key of ['arriving', 'value', 'scheduleName', 'schedule']) {
      assert.deepEqual(scenario[key], input[key], `Changed or reordered Web scenario ${index}:${key}`);
    }
    assert.deepEqual(scenario.preconditions, { styleVisible: expected.styleVisible,
      clockMilliseconds: 1000, rootTranslation: expected.rootTranslation },
    'Changed or missing Web preconditions');
    if (role === 'original') {
      assert.equal(scenario.nativeArriving, input.arriving, 'Original Web arrival flag mismatch');
      assert(typeof scenario.packetHex === 'string' && /^(?:[a-f0-9]{2})+$/.test(scenario.packetHex),
        'Missing original Web packet inputs');
      assert(Array.isArray(scenario.imports), 'Missing original host calls');
      assert.equal(scenario.packetHex, originalPacket(input, expected), 'Changed original Web packet inputs');
      validateWebStateImports(scenario.imports, original);
    }
    assert.equal(scenario.frames?.length, input.schedule.length, 'Missing or extra Web frames');
    for (const [frame, observed] of scenario.frames.entries()) {
      assert.equal(observed.frame, frame, 'Missing or reordered Web frame');
      assert.equal(observed.dt, input.schedule[frame], 'Changed Web elapsed input');
      assert(Number.isSafeInteger(observed.progressBits) && observed.progressBits >= 0 &&
        observed.progressBits <= 0xffffffff, 'Missing f32 progress bits');
      const bytes = Buffer.alloc(4);
      bytes.writeUInt32LE(observed.progressBits);
      assert(Object.is(bytes.readFloatLE(), observed.progress), 'Inconsistent f32 progress observation');
      assert(typeof observed.commandsHex === 'string' && /^(?:[a-f0-9]{2})*$/.test(observed.commandsHex),
        'Invalid Web command encoding');
      const commands = Buffer.from(observed.commandsHex, 'hex');
      assert.equal(observed.commandBytes, commands.length, 'Missing Web command bytes');
      assert.equal(observed.commandSha256, hash(commands), 'Changed Web command identity');
      decodeCanvasCommands(commands);
    }
  }
  return expected;
}

export function webCommandScenarios(report, role, options) {
  const fixture = validateWebObservation(report, role, options);
  return report.observations.map((scenario, index) => ({
    id: fixture.scenarios[index].id,
    frames: scenario.frames.map(({ frame, commandsHex, commandBytes, commandSha256 }) =>
      ({ frame, commandsHex, commandBytes, commandSha256 })),
  }));
}

export function compareWebCommands(original, candidate, options) {
  const fixture = validateWebObservation(original, 'original');
  validateWebObservation(candidate, 'candidate', options);
  assert.equal(original.inputFixtureSha256, candidate.inputFixtureSha256, 'Different Web external inputs');
  assert.deepEqual(original.environment, candidate.environment, 'Different Web execution environments');
  const inputDependency = report => report.driverDependencies.find(entry =>
    entry.path === 'tools/client/recovery/web-render-inputs.mjs').sha256;
  assert.equal(inputDependency(original), inputDependency(candidate), 'Different Web input driver identities');
  const total = fixture.scenarios.reduce((sum, scenario) => sum + scenario.schedule.length, 0);
  let mismatches = 0, comparedCount = 0, first = null;
  for (const [index, scenario] of original.observations.entries()) {
    const actual = candidate.observations[index];
    for (const [frame, expected] of scenario.frames.entries()) {
      const observed = actual.frames[frame];
      let difference = firstDifference({ progressBits: expected.progressBits },
        { progressBits: observed.progressBits });
      if (!difference && expected.commandsHex !== observed.commandsHex) {
        const left = Buffer.from(expected.commandsHex, 'hex'), right = Buffer.from(observed.commandsHex, 'hex');
        let offset = 0;
        while (offset < Math.min(left.length, right.length) && left[offset] === right[offset]) ++offset;
        const commandAt = bytes => decodeCanvasCommands(bytes).find(command =>
          offset >= command.offset && offset < command.offset + command.bytes) ?? null;
        difference = { field: 'commands', byteOffset: offset, expected: left[offset] ?? null,
          actual: right[offset] ?? null, expectedBytes: left.length, actualBytes: right.length,
          expectedCommand: commandAt(left), actualCommand: commandAt(right) };
      }
      if (difference) {
        ++mismatches;
        first ??= { scenario: fixture.scenarios[index].id, frame, ...difference };
      }
      ++comparedCount;
    }
  }
  return { expectedCount: total, observedCount: total, comparedCount, mismatches,
    missing: 0, unexpected: 0, firstDifference: first, equal: mismatches === 0 };
}

const hexSha256 = value => typeof value === 'string' && /^[a-f0-9]{64}$/.test(value);
const safeInteger = value => Number.isSafeInteger(value);

function validateSurfaceHistory(scenario, environment) {
  const physicalRoot = { id: 0, generation: 1, serial: 0,
    width: environment.width, height: environment.height };
  const entries = new Map([[0, physicalRoot]]);
  const live = new Map([[0, physicalRoot]]);
  const bindings = new Map([[0, 0]]);
  const generations = new Map([[0, 1]]);
  let nextSerial = 1;
  for (const frame of scenario.frames) {
    const snapshots = [];
    for (const event of frame.lifecycle) {
      if (event.kind === 'create') {
        assert.equal(event.serial, nextSerial++, 'Missing or reordered surface creation');
        assert.equal(event.generation, (generations.get(event.id) ?? 0) + 1,
          'Surface generation did not advance');
        generations.set(event.id, event.generation);
        const entry = { id: event.id, generation: event.generation, serial: event.serial,
          width: event.width, height: event.height };
        entries.set(entry.serial, entry);
        live.set(entry.serial, entry);
        continue;
      }
      const entry = entries.get(event.serial);
      assert(entry, 'Lifecycle refers to an uncreated surface');
      assert.equal(event.generation, entry.generation, 'Lifecycle surface generation mismatch');
      if (event.kind === 'bind') {
        assert(!bindings.has(event.id), 'Missing surface unbind event');
        bindings.set(event.id, entry.serial);
        live.set(entry.serial, entry);
      } else if (event.kind === 'unbind') {
        assert.equal(bindings.get(event.id), entry.serial, 'Unbound surface identity mismatch');
        bindings.delete(event.id);
      } else {
        assert.equal(event.id, entry.id, 'Lifecycle physical surface identity mismatch');
        if (event.kind === 'resize') {
          assert.equal(event.from, entry[event.dimension], 'Surface resize origin mismatch');
          if (entry.width && entry.height) snapshots.push({ ...entry });
          entry[event.dimension] = event.to;
        } else {
          assert.equal(entry.width, 0, 'Destroyed surface still has width');
          assert.equal(entry.height, 0, 'Destroyed surface still has height');
          assert(live.delete(entry.serial), 'Duplicate surface destruction');
        }
      }
    }
    const expected = [
      ...snapshots.map(entry => ({ ...entry, phase: 'before-resize', frame: frame.frame })),
      ...[...live.values()].filter(entry => entry.width && entry.height)
        .map(entry => ({ ...entry, phase: 'frame', frame: frame.frame })),
    ];
    const identities = frame.surfaces.map(({ rgbaSha256: ignoredHash, alphaPixels: ignoredAlpha,
      ...identity }) => identity);
    assert.deepEqual(identities, expected, 'Missing, extra or inconsistent live surface capture');
  }
}

export function validatePixelReplayReport(report) {
  assert(report && typeof report === 'object' && !Array.isArray(report), 'Missing pixel replay report');
  assert.equal(report.schema, replaySchema, 'Wrong pixel replay schema');
  assert.equal(report.role, replayRole, 'Wrong pixel replay role');
  assert.equal(report.jsSha256, jsSha256, 'Wrong pixel interpreter identity');
  assert.equal(report.stable, true, 'Unstable command pixel replay');
  assert(safeInteger(report.repeat) && report.repeat >= 1 && report.repeat <= 3,
    'Invalid pixel replay repeat');
  assert(hexSha256(report.driverSha256), 'Missing pixel replay driver identity');
  assert.equal(report.driverSha256, expectedDriverSha256, 'Changed pixel replay driver');
  assert(Array.isArray(report.driverDependencies) && report.driverDependencies.length > 0,
    'Missing pixel replay dependencies');
  const dependencies = new Map();
  for (const dependency of report.driverDependencies) {
    assert(typeof dependency?.path === 'string' && dependency.path, 'Invalid pixel replay dependency path');
    assert(hexSha256(dependency.sha256), 'Invalid pixel replay dependency identity');
    assert(!dependencies.has(dependency.path), 'Duplicate pixel replay dependency');
    dependencies.set(dependency.path, dependency.sha256);
  }
  assert.equal(dependencies.get('tools/client/recovery/canvas-commands.mjs'),
    expectedDependencySha256, 'Changed pixel replay command decoder');
  assert.equal(dependencies.size, 1, 'Unexpected pixel replay dependency');
  assert.deepEqual(report.parser, expectedParser, 'Changed pixel replay parser');
  assert(typeof report.browserVersion === 'string' && report.browserVersion, 'Missing browser identity');
  assert(hexSha256(report.browserExecutableSha256), 'Missing browser executable identity');
  assert(hexSha256(report.fixtureSha256), 'Missing pixel fixture identity');
  assert(Array.isArray(report.gaps) && report.gaps.length > 0 &&
    report.gaps.every(value => typeof value === 'string' && value), 'Missing pixel replay limitations');

  assert.deepEqual(report.interpreter?.schema, interpreterSchema, 'Missing interpreter identity');
  assert.equal(report.interpreter.jsPath, 'reference/52618cae/client.js', 'Wrong interpreter source');
  assert.equal(report.interpreter.jsSha256, jsSha256, 'Wrong interpreter source identity');
  assert(Array.isArray(report.interpreter.functions) &&
    report.interpreter.functions.length === expectedInterpreter.functions.length,
  'Missing interpreter function identities');
  assert.deepEqual(report.interpreter.functions, expectedInterpreter.functions,
    'Changed interpreter function identities');
  assert(Array.isArray(report.interpreter.limitations) && report.interpreter.limitations.length > 0,
    'Missing interpreter limitations');

  const environment = report.environment;
  assert(environment && typeof environment === 'object' && !Array.isArray(environment),
    'Missing pixel replay environment');
  for (const key of ['width', 'height']) {
    assert(safeInteger(environment[key]) && environment[key] >= 16 && environment[key] <= 2048,
      `Invalid pixel environment ${key}`);
  }
  for (const [key, value] of Object.entries({ dpr: 1, locale: 'en-US', timezone: 'UTC',
    backend: 'headless-chromium-disable-gpu-angle-swiftshader' })) {
    assert.equal(environment[key], value, `Incompatible pixel environment ${key}`);
  }
  assert.equal(environment.alpha, true, 'Pixel replay must preserve alpha');
  assert.equal(environment.rootSurface, 0, 'Pixel replay root surface must be zero');
  assert.equal(environment.rootClear, 'identity-clearRect-before-each-frame',
    'Changed pixel replay root clear');

  assert(Array.isArray(report.results) && report.results.length > 0, 'Empty pixel replay');
  assert(safeInteger(report.scenarioCount) && report.scenarioCount > 0 &&
    report.scenarioCount === report.results.length, 'Invalid pixel replay scenario count');
  const scenarioIds = new Set();
  let frameCount = 0;
  for (const scenario of report.results) {
    assert(typeof scenario?.id === 'string' && scenario.id && !scenarioIds.has(scenario.id),
      'Duplicate or missing pixel scenario');
    scenarioIds.add(scenario.id);
    assert(Array.isArray(scenario.frames) && scenario.frames.length > 0, 'Empty pixel frame sequence');
    for (const [index, observed] of scenario.frames.entries()) {
      assert.equal(observed.frame, index, 'Missing or reordered pixel frame');
      assert(safeInteger(observed.commandBytes) && observed.commandBytes >= 0,
        'Missing pixel command bytes');
      assert(Array.isArray(observed.surfaces) && observed.surfaces.length > 0,
        'Missing pixel surfaces');
      assert(Array.isArray(observed.lifecycle), 'Missing pixel lifecycle');
      const surfaceKeys = new Set();
      let rootCount = 0;
      for (const surface of observed.surfaces) {
        assert(safeInteger(surface?.id) && surface.id >= 0, 'Invalid pixel surface id');
        assert(safeInteger(surface.generation) && surface.generation >= 1,
          'Invalid pixel surface generation');
        assert(safeInteger(surface.serial) && surface.serial >= 0, 'Invalid pixel surface serial');
        assert(['frame', 'before-resize'].includes(surface.phase), 'Invalid pixel surface phase');
        assert.equal(surface.frame, index, 'Pixel surface frame mismatch');
        assert(safeInteger(surface.width) && surface.width > 0 && surface.width <= 2048,
          'Invalid pixel surface width');
        assert(safeInteger(surface.height) && surface.height > 0 && surface.height <= 2048,
          'Invalid pixel surface height');
        assert(hexSha256(surface.rgbaSha256), 'Missing pixel RGBA identity');
        assert(safeInteger(surface.alphaPixels) && surface.alphaPixels >= 0 &&
          surface.alphaPixels <= surface.width * surface.height, 'Invalid pixel alpha count');
        if (surface.phase === 'frame') {
          assert(!surfaceKeys.has(surface.serial), 'Duplicate live pixel surface observation');
          surfaceKeys.add(surface.serial);
        }
        if (surface.phase === 'frame' && surface.serial === 0) {
          assert.equal(surface.id, 0, 'Physical root surface must use id zero');
          assert.equal(surface.generation, 1, 'Physical root surface generation changed');
          assert.equal(surface.width, environment.width, 'Root surface width mismatch');
          assert.equal(surface.height, environment.height, 'Root surface height mismatch');
          ++rootCount;
        }
      }
      assert.equal(rootCount, 1, 'Missing physical root surface');
      for (const event of observed.lifecycle) {
        assert.equal(event.frame, index, 'Pixel lifecycle frame mismatch');
        assert(safeInteger(event.id) && event.id >= 0, 'Invalid pixel lifecycle id');
        assert(safeInteger(event.generation) && event.generation >= 1,
          'Invalid pixel lifecycle generation');
        assert(safeInteger(event.serial) && event.serial >= 0, 'Invalid pixel lifecycle serial');
        assert(['create', 'bind', 'unbind', 'resize', 'destroy'].includes(event.kind),
          'Invalid pixel lifecycle kind');
        if (event.kind === 'create') {
          assert(safeInteger(event.width) && event.width > 0 && event.width <= 2048 &&
            safeInteger(event.height) && event.height > 0 && event.height <= 2048,
          'Invalid pixel create dimensions');
        } else if (event.kind === 'resize') {
          assert(['width', 'height'].includes(event.dimension), 'Invalid pixel resize dimension');
          assert(safeInteger(event.from) && event.from >= 0 && event.from <= 2048 &&
            safeInteger(event.to) && event.to >= 0 && event.to <= 2048,
          'Invalid pixel resize values');
        }
      }
      ++frameCount;
    }
    validateSurfaceHistory(scenario, environment);
  }
  assert.equal(report.comparedFrames, frameCount, 'Missing or extra pixel frames');
  assert(report.comparedFrames > 0, 'Empty pixel replay');
  return report;
}

export function compareWebPixels(original, candidate) {
  validatePixelReplayReport(original);
  validatePixelReplayReport(candidate);
  assert.equal(original.repeat, 3, 'Original pixels require three calibrated repetitions');
  for (const key of ['schema', 'role', 'jsSha256', 'interpreter', 'driverSha256', 'driverDependencies',
    'parser', 'browserVersion', 'browserExecutableSha256', 'environment', 'fixtureSha256',
    'scenarioCount', 'comparedFrames']) {
    assert.deepEqual(candidate[key], original[key], `Incompatible pixel environment ${key}`);
  }
  assert.equal(candidate.results.length, original.results.length, 'Missing or extra pixel scenarios');
  let comparedCount = 0, mismatches = 0, surfaceComparisons = 0, first = null;
  for (const [index, expected] of original.results.entries()) {
    const actual = candidate.results[index];
    assert.equal(actual.id, expected.id, 'Reordered pixel scenarios');
    assert.equal(actual.frames.length, expected.frames.length, 'Missing or extra pixel frames');
    for (const [frame, expectedFrame] of expected.frames.entries()) {
      const { png: ignoredExpected, ...left } = expectedFrame;
      const { png: ignoredActual, ...right } = actual.frames[frame];
      assert.equal(left.frame, frame, 'Reordered original pixel frame');
      assert.equal(right.frame, frame, 'Reordered candidate pixel frame');
      const difference = firstDifference(left, right);
      if (difference) {
        ++mismatches;
        first ??= { scenario: expected.id, frame, ...difference };
      }
      surfaceComparisons += left.surfaces.length;
      ++comparedCount;
    }
  }
  assert.equal(comparedCount, original.comparedFrames, 'Incomplete pixel replay');
  return { expectedCount: original.comparedFrames, observedCount: candidate.comparedFrames,
    comparedCount, surfaceComparisons, mismatches, missing: 0, unexpected: 0,
    firstDifference: first, equal: mismatches === 0 };
}

async function main() {
  const args = process.argv.slice(2), values = new Map();
  if (args.length === 1 && args[0] === '--help') {
    console.log('Usage: node tools/client/recovery/web-render-compare.mjs --original <observations.json> --candidate <observations.json> --candidate-artifacts <build-dir> --out <new-dir> [--pixels]');
    return;
  }
  for (let index = 0; index < args.length; ++index) {
    const key = args[index];
    assert(['--original', '--candidate', '--candidate-artifacts', '--out', '--pixels'].includes(key), `Unknown option ${key}`);
    assert(!values.has(key), `Duplicate option ${key}`);
    if (key === '--pixels') values.set(key, true);
    else {
      const value = args[++index];
      assert(value && !value.startsWith('--'), `Missing option value ${key}`);
      values.set(key, value);
    }
  }
  assert(['--original', '--candidate', '--candidate-artifacts', '--out'].every(key => values.has(key)),
    'Missing comparison path or candidate artifacts');
  const originalBytes = await readFile(values.get('--original')), candidateBytes = await readFile(values.get('--candidate'));
  const original = JSON.parse(originalBytes), candidate = JSON.parse(candidateBytes);
  const options = { candidateDirectory: path.resolve(values.get('--candidate-artifacts')) };
  const commands = compareWebCommands(original, candidate, options);
  const out = path.resolve(values.get('--out'));
  await mkdir(path.dirname(out), { recursive: true });
  await mkdir(out, { recursive: false });
  const report = {
    schema: 'florr.web-render-comparison/1', build: webBuild,
    originalSha256, jsSha256, inputFixtureSha256: original.inputFixtureSha256,
    observations: { originalSha256: hash(originalBytes), candidateSha256: hash(candidateBytes) },
    candidate: candidate.candidate, commands, pixels: null,
    driverSha256: hash(await readFile(fileURLToPath(import.meta.url))),
    gaps: ['Explicit internal Web context only, not a natural world or browser entry.',
      'Reset is an external replay epoch boundary, not proof of native cache/path destruction.',
      'Remaining f1558 variants, lifecycle, prior states and the complete environment matrix are open.'],
  };
  if (values.has('--pixels') && commands.equal) {
    const expected = await replayCommandScenarios({ scenarios: webCommandScenarios(original, 'original'),
      out: path.join(out, 'original-pixels'), repeat: 3 });
    const actual = await replayCommandScenarios({ scenarios: webCommandScenarios(candidate, 'candidate', options),
      out: path.join(out, 'candidate-pixels'), repeat: 1 });
    report.pixels = compareWebPixels(expected, actual);
  }
  report.result = commands.equal && (!values.has('--pixels') || report.pixels?.equal)
    ? 'subsystem-compared-not-client-accepted' : 'different';
  await writeFile(path.join(out, 'comparison.json'), `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Web ${candidate.candidate.configuration}: ${commands.comparedCount} command frames; ${report.result}; ${out}`);
  if (report.result === 'different') process.exitCode = 1;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try { await main(); }
  catch (error) { console.error(error.stack); process.exitCode = 1; }
}
