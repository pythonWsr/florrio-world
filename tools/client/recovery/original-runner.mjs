import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256, validateFixture } from './fixture.mjs';
import { runtimeLayout } from '../runtime-layout.mjs';

export const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../..');

function readLeb(bytes, offset) {
  let value = 0;
  for (let shift = 0; shift < 35; shift += 7) {
    assert(offset < bytes.length, 'Truncated unsigned LEB128');
    const byte = bytes[offset++];
    value += (byte & 127) * 2 ** shift;
    if (!(byte & 128)) {
      assert(value <= 0xffffffff, 'Oversized unsigned LEB128');
      return [value, offset];
    }
  }
  throw new Error('Invalid unsigned LEB128');
}

function leb(value) {
  const bytes = [];
  do {
    const next = value % 128;
    value = Math.floor(value / 128);
    bytes.push(next | (value ? 128 : 0));
  } while (value);
  return Buffer.from(bytes);
}

export function sections(bytes) {
  assert.equal(bytes.subarray(0, 8).toString('hex'), '0061736d01000000', 'Not a Wasm v1 binary');
  const result = [];
  for (let offset = 8; offset < bytes.length;) {
    const start = offset;
    const id = bytes[offset++];
    const [length, payload] = readLeb(bytes, offset);
    assert(payload + length <= bytes.length, 'Truncated Wasm section');
    result.push({ id, start, payload, end: payload + length });
    offset = payload + length;
  }
  return result;
}

export function addFunctionExports(bytes, addedExports) {
  const originalSections = sections(bytes);
  const exportSection = originalSections.find((section) => section.id === 7);
  assert(exportSection, 'Missing export section');
  const [count, entries] = readLeb(bytes, exportSection.payload);
  const additions = Object.entries(addedExports).map(([name, index]) => {
    assert(Number.isSafeInteger(index) && index >= 0);
    const text = Buffer.from(name);
    return Buffer.concat([leb(text.length), text, Buffer.from([0]), leb(index)]);
  });
  assert(additions.length > 0, 'No test exports requested');
  const payload = Buffer.concat([leb(count + additions.length),
    bytes.subarray(entries, exportSection.end), ...additions]);
  const instrumented = Buffer.concat([
    bytes.subarray(0, exportSection.start), Buffer.from([7]), leb(payload.length), payload,
    bytes.subarray(exportSection.end),
  ]);
  const patchedSections = sections(instrumented);
  const preserved = originalSections.filter((section) => section.id !== 7).map((section) => {
    const patched = patchedSections.find((entry) => entry.id === section.id);
    assert(patched, 'Test exports deleted an original section');
    const originalSha256 = sha256(bytes.subarray(section.start, section.end));
    const patchedSha256 = sha256(instrumented.subarray(patched.start, patched.end));
    assert.equal(patchedSha256, originalSha256, 'Test exports changed an original section');
    return { section: section.id, originalSha256, patchedSha256 };
  });
  return { bytes: instrumented, transformation: {
    kind: 'append-function-exports-only', exports: addedExports,
    instrumentedSha256: sha256(instrumented), preservedSections: preserved,
    codeAndDataUnchanged: preserved.filter((item) => [10, 11].includes(item.section)).length === 2,
  } };
}

export async function openOriginal(extraExports = {}) {
  assert.equal(runtimeLayout.buildHash, BUILD);
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA, 'Original Wasm identity mismatch');
  assert.equal(sha256(js), JS_SHA, 'Original JS identity mismatch');
  const patched = addFunctionExports(wasm, {
    recovery_update_experience: runtimeLayout.functions.updateExperience, ...extraExports,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const imports = {};
  const hostCalls = [];
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function', `Unexpected import kind ${entry.kind}`);
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      hostCalls.push({ module: entry.module, name: entry.name, args: args.map(String) });
      throw new Error(`Unexpected host import ${entry.module}.${entry.name}`);
    };
  }
  const instance = await WebAssembly.instantiate(module, imports);
  return { instance, hostCalls, transformation: patched.transformation, originalSha256: sha256(wasm) };
}

export function experienceState(memory) {
  return {
    totalExperience: memory.getBigInt64(runtimeLayout.globals.totalExperience, true).toString(),
    displayedLevel: memory.getUint32(runtimeLayout.globals.displayedLevel, true),
    experienceRemainder: memory.getBigInt64(runtimeLayout.globals.experienceRemainder, true).toString(),
  };
}

export function experienceObservation(event, value) {
  return {
    ordinal: event.seq, seq: event.seq, timeUs: event.timeUs, frame: event.frame, phase: event.phase,
    layer: 'state', obligation: `${BUILD}/func/${runtimeLayout.functions.updateExperience}`,
    kind: 'experience', value,
  };
}

export async function runOriginalSuite(fixture) {
  validateFixture(fixture);
  const { instance, transformation, hostCalls, originalSha256 } = await openOriginal();
  const memory = new DataView(instance.exports[runtimeLayout.exports.memory].buffer);
  const observations = [];
  for (const event of fixture.events) {
    if (event.kind === 'reset') {
      memory.setBigInt64(runtimeLayout.globals.totalExperience, BigInt(event.args.totalExperience), true);
      memory.setUint32(runtimeLayout.globals.displayedLevel, event.args.displayedLevel, true);
      memory.setBigInt64(runtimeLayout.globals.experienceRemainder, BigInt(event.args.experienceRemainder), true);
    } else {
      instance.exports.recovery_update_experience(BigInt(event.args.totalExperience));
    }
    observations.push(experienceObservation(event, experienceState(memory)));
  }
  assert.equal(hostCalls.length, 0, 'An unexpected host call occurred');
  return { schema: 'florr.client-execution/1', role: 'original', build: BUILD,
    originalSha256, transformation, eventsConsumed: fixture.events.length, hostCalls, observations };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    assert.equal(process.argv.length, 2, 'The worker accepts fixture JSON on stdin, not file paths');
    let input = '';
    for await (const chunk of process.stdin) input += chunk;
    const result = await runOriginalSuite(JSON.parse(input));
    process.stdout.write(`${JSON.stringify(result)}\n`);
  } catch (error) {
    console.error(error.stack ?? String(error));
    process.exitCode = 1;
  }
}
