import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { lstatSync, readFileSync, readdirSync } from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { Reader } from './wasm-inventory.mjs';
import { webStateBuild } from './web-state-inputs.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const originalSha256 = '049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42';
const jsSha256 = 'bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef';
const observedFunctions = [
  ['constructWorld', 1514], ['consumeWorld', 1568], ['drawEntity', 1558],
  ['installPlayer', 650], ['expm1', 392], ['nextafter', 388],
];

function read(relative) {
  return readFileSync(path.join(root, relative));
}

const identity = relative => ({ path: relative, sha256: hash(read(relative)) });

function unsigned(value) {
  assert(Number.isSafeInteger(value) && value >= 0 && value <= 0xffffffff);
  const bytes = [];
  do {
    const next = value % 128;
    value = Math.floor(value / 128);
    bytes.push(next | (value ? 128 : 0));
  } while (value);
  return Buffer.from(bytes);
}

function sections(bytes) {
  assert.deepEqual(bytes.subarray(0, 8), Buffer.from('0061736d01000000', 'hex'));
  const reader = new Reader(bytes, 8), result = [], seen = new Set();
  while (reader.offset < reader.end) {
    const start = reader.offset, id = reader.byte(), length = reader.unsigned();
    assert(id > 0 && !seen.has(id), 'Unexpected original section set');
    seen.add(id);
    const begin = reader.offset, payload = reader.take(length);
    result.push({ id, begin, end: reader.offset, payload, bytes: bytes.subarray(start, reader.offset) });
  }
  reader.done();
  return result;
}

export function expectedWebStateEnvironment() {
  return { node: process.version, v8: process.versions.v8, platform: process.platform,
    architecture: process.arch, osRelease: os.release(), endianness: os.endianness() };
}

export function expectedWebStateDependencies(role) {
  assert(['original', 'candidate'].includes(role));
  const files = role === 'original'
    ? ['tools/client/runtime-layout.mjs', 'tools/client/recovery/web-render-inputs.mjs',
      'tools/client/recovery/world-probe.mjs', 'tools/client/recovery/web-state-inputs.mjs']
    : ['tools/client/recovery/candidate-runner.mjs', 'tools/client/recovery/web-state-inputs.mjs'];
  return files.map(identity);
}

export function rederiveOriginalWebStateIdentity() {
  const bytes = read('reference/52618cae/client.wasm'), js = read('reference/52618cae/client.js');
  assert.equal(hash(bytes), originalSha256, 'Frozen original Web state Wasm drifted');
  assert.equal(hash(js), jsSha256, 'Frozen original Web state JS drifted');
  const sourceSections = sections(bytes), module = new WebAssembly.Module(bytes);
  const imports = WebAssembly.Module.imports(module);
  assert(imports.every(entry => entry.kind === 'function'), 'Unsupported original Web import');
  const selected = new Set(observedFunctions.map(([, index]) => index));
  const code = sourceSections.find(section => section.id === 10);
  const reader = new Reader(bytes, code.begin, code.end), count = reader.unsigned(), originFunctions = [];
  for (let index = imports.length; index < imports.length + count; ++index) {
    const size = reader.unsigned(), fileOffset = reader.offset, body = reader.take(size);
    if (selected.has(index)) originFunctions.push({ function: index, fileOffset, bytes: size, sha256: hash(body) });
  }
  reader.done();
  assert.equal(originFunctions.length, observedFunctions.length, 'Missing selected original Web functions');
  const instrumented = Buffer.concat([bytes.subarray(0, 8), ...sourceSections.map(section => {
    if (section.id !== 7) return section.bytes;
    const exports = new Reader(section.payload), beforeCount = exports.unsigned();
    const additions = observedFunctions.map(([name, index]) => {
      const text = Buffer.from(`observe_${name}`);
      return Buffer.concat([unsigned(text.length), text, Buffer.from([0]), unsigned(index)]);
    });
    const payload = Buffer.concat([unsigned(beforeCount + additions.length),
      section.payload.subarray(exports.offset), ...additions]);
    return Buffer.concat([Buffer.from([7]), unsigned(payload.length), payload]);
  })]);
  assert(WebAssembly.validate(instrumented), 'Independently derived Web observation exports are invalid');
  const typeSection = new Reader(sourceSections.find(section => section.id === 1).payload);
  const types = typeSection.vector(reader => {
    assert.equal(reader.byte(), 0x60);
    return { parameters: reader.vector(reader => reader.byte()), results: reader.vector(reader => reader.byte()) };
  });
  typeSection.done();
  const importSection = new Reader(sourceSections.find(section => section.id === 2).payload);
  const importTypes = importSection.vector(reader => {
    const module = reader.text(), name = reader.text();
    assert.equal(reader.byte(), 0, 'Unexpected original Web import kind');
    return { name: `${module}.${name}`, ...types[reader.unsigned()] };
  });
  importSection.done();
  return { originalSha256, jsSha256, instrumentation: { kind: 'exports-only' },
    instrumentedSha256: hash(instrumented),
    unchangedSections: sourceSections.filter(section => section.id !== 7)
      .map(section => ({ id: section.id, sha256: hash(section.payload) })),
    originFunctions, importTypes };
}

export function expectedWebStatePacket(scenario, frame) {
  assert(Number.isSafeInteger(frame) && frame >= 0 && frame < scenario.frames.length);
  const handle = Buffer.alloc(4);
  handle.writeUInt32LE(131073);
  const value = scenario.frames[frame].value;
  assert(Number.isSafeInteger(value) && value >= 0 && value <= 255);
  const records = [];
  if (frame === 0) {
    const coordinates = Buffer.alloc(12);
    coordinates.writeUInt32LE(scenario.radiusBits);
    coordinates.writeFloatLE(-456.75, 4);
    coordinates.writeFloatLE(123.25, 8);
    records.push(Buffer.concat([handle, Buffer.from([scenario.arriving ? 74 : 202, 5, 2, 1, 3]),
      coordinates, Buffer.alloc(6)]));
  }
  records.push(Buffer.concat([handle, Buffer.from(frame === 0
    ? [203, 1, 26, 2, 0, 8, 33, value, 1] : [203, 1, 61, value, 1])]));
  const body = Buffer.concat([Buffer.alloc(3), ...records, Buffer.alloc(4)]);
  return Buffer.concat([unsigned(frame + 1), Buffer.from([0]), unsigned(body.length),
    body, Buffer.alloc(6)]).toString('hex');
}

export function validateWebStateImports(calls, original) {
  assert(Array.isArray(calls) && calls.length > 0, 'Missing original host observations');
  const signatures = new Map(original.importTypes.map(entry => [entry.name, entry.parameters]));
  const dispatchSelectors = new Set([4614215, 4614309, 4614591, 4632807, 4624956, 4625006,
    4626668, 4626717, 4626764, 4626812, 4632879, 4633018]);
  for (const call of calls) {
    assert(call && typeof call === 'object' && !Array.isArray(call), 'Invalid original host observation');
    assert.deepEqual(Object.keys(call).sort(), ['args', 'name'], 'Malformed original host observation');
    const parameters = signatures.get(call.name);
    assert(parameters && ['a.a', 'a.c', 'a.Ka'].includes(call.name), 'Undeclared original Web host observation');
    assert(Array.isArray(call.args) && call.args.length === parameters.length, 'Wrong original host argument count');
    for (const [index, type] of parameters.entries()) {
      assert.equal(type, 0x7f, 'Unsupported Web observation host argument type');
      assert(Number.isSafeInteger(call.args[index]) && call.args[index] >= -0x80000000 &&
        call.args[index] <= 0x7fffffff, 'Invalid original host argument');
    }
    if (call.name !== 'a.Ka') {
      assert(dispatchSelectors.has(call.args[0]), 'Undeclared original Web host selector');
    } else assert(call.args[2] >= 0, 'Invalid original Web memory-copy length');
  }
  assert.equal(calls[0].name, 'a.a', 'Missing original world-constructor host observation');
  assert.equal(calls[0].args[0], 4614215, 'Missing original world-constructor selector');
}

function candidateInputs(directory) {
  const result = [];
  for (const entry of readdirSync(directory, { withFileTypes: true }).sort((a, b) => a.name.localeCompare(b.name))) {
    const full = path.join(directory, entry.name);
    assert(!entry.isSymbolicLink(), 'Candidate source cannot be a symlink');
    if (entry.isDirectory()) result.push(...candidateInputs(full));
    else if (/\.(cpp|hpp|json|txt)$/.test(entry.name)) {
      const bytes = readFileSync(full);
      result.push({ path: path.relative(root, full), bytes: bytes.length, sha256: hash(bytes) });
    }
  }
  return result;
}

export function bindWebStateCandidate(candidate, candidateDirectory) {
  assert(typeof candidateDirectory === 'string' && candidateDirectory, 'Candidate artifact directory is required');
  const directory = path.resolve(candidateDirectory), manifestPath = path.join(directory, 'manifest.json');
  assert(lstatSync(manifestPath).isFile() && !lstatSync(manifestPath).isSymbolicLink(), 'Invalid candidate manifest file');
  const manifestBytes = readFileSync(manifestPath), manifest = JSON.parse(manifestBytes);
  assert.equal(manifest.schema, 'florr.client-candidate/1', 'Wrong candidate manifest schema');
  assert.equal(manifest.build, webStateBuild, 'Wrong candidate artifact build');
  assert.equal(manifest.maturity, 'subsystem-only', 'Wrong candidate artifact scope');
  assert.equal(manifest.originalWasmRequired, false, 'Candidate requires the original Wasm');
  assert(['diagnostic', 'release'].includes(manifest.configuration), 'Wrong candidate artifact configuration');
  assert.equal(manifest.wasm?.path, 'client.wasm', 'Invalid candidate Wasm path');
  const wasmPath = path.join(directory, 'client.wasm');
  assert(lstatSync(wasmPath).isFile() && !lstatSync(wasmPath).isSymbolicLink(), 'Invalid candidate Wasm file');
  const bytes = readFileSync(wasmPath);
  assert.equal(manifest.wasm.bytes, bytes.length, 'Candidate artifact size drifted');
  assert.equal(manifest.wasm.sha256, hash(bytes), 'Candidate artifact Wasm drifted');
  assert.notEqual(manifest.wasm.sha256, originalSha256, 'Original Wasm cannot be a candidate artifact');
  assert.deepEqual(manifest.buildDriver, identity('tools/client/recovery/build.mjs'), 'Candidate build driver drifted');
  assert.deepEqual(manifest.inputs, candidateInputs(path.join(root, 'client')), 'Candidate source inputs drifted');
  assert.equal(manifest.compiler?.lockSha256, hash(read('client/toolchain-lock.json')), 'Candidate toolchain lock drifted');
  const module = new WebAssembly.Module(bytes);
  assert.deepEqual(manifest.imports, WebAssembly.Module.imports(module), 'Candidate artifact imports drifted');
  assert.deepEqual(manifest.exports, WebAssembly.Module.exports(module), 'Candidate artifact exports drifted');
  assert.deepEqual(candidate, {
    configuration: manifest.configuration, wasmSha256: manifest.wasm.sha256,
    manifestSha256: hash(manifestBytes), buildDriver: manifest.buildDriver, inputs: manifest.inputs,
  }, 'Candidate Web observations are not bound to the selected artifact');
}
