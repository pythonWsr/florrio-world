import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { addFunctionExports, sections } from './original-runner.mjs';
import { runtimeLayout as layout } from '../runtime-layout.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const functions = { settings: 1281, profile: 2545, dispatch: 2418 };

function readLeb(bytes, cursor) {
  let value = 0;
  for (let shift = 0; shift <= 28; shift += 7) {
    const part = bytes[cursor.at++];
    value += (part & 127) * 2 ** shift;
    if (!(part & 128)) return value;
  }
  throw new Error('Oversized Wasm integer');
}

export async function observeReadyContract() {
  const bytes = await fs.readFile(path.join(root, layout.source));
  assert.equal(hash(bytes), layout.wasmSha256);
  const changed = addFunctionExports(bytes, Object.fromEntries(
    Object.entries(functions).map(([name, index]) => [`observe_${name}`, index])));
  const module = await WebAssembly.compile(changed.bytes);
  const imported = WebAssembly.Module.imports(module);
  const code = sections(bytes).find(section => section.id === 10), cursor = { at: code.payload };
  const count = readLeb(bytes, cursor), originFunctions = [];
  for (let index = imported.length; index < imported.length + count; ++index) {
    const length = readLeb(bytes, cursor);
    if (Object.values(functions).includes(index)) originFunctions.push({ function: index,
      fileOffset: cursor.at, bytes: length, sha256: hash(bytes.subarray(cursor.at, cursor.at + length)) });
    cursor.at += length;
  }
  assert.equal(cursor.at, code.end);
  const observations = [];
  for (const [operation, inputs] of [
    ['settings', ['', '00', '0101', '0100']],
    ['profile', ['', '0c', '0c00', '0c4100', '0b00']],
    ['dispatch', ['5a00', '5a020101', '48020c00']],
  ]) for (const inputHex of inputs) {
    let e;
    const imports = {}, hostCalls = [];
    for (const item of imported) {
      assert.equal(item.kind, 'function');
      imports[item.module] ??= {};
      imports[item.module][item.name] = (...args) => {
        hostCalls.push({ name: `${item.module}.${item.name}`, args });
        if (item.module === 'a' && item.name === 'Ka') {
          new Uint8Array(e.Nf.buffer).copyWithin(args[0], args[1], args[1] + args[2]);
          return 0;
        }
        throw new Error(`Undeclared import ${item.module}.${item.name}`);
      };
    }
    ({ exports: e } = await WebAssembly.instantiate(module, imports));
    const heap = new Uint8Array(e.Nf.buffer), view = new DataView(heap.buffer);
    const alloc = size => {
      const at = e.Qf(size);
      assert(at > 0 && at + size <= heap.length);
      heap.fill(0, at, at + size);
      return at;
    };
    const input = Buffer.from(inputHex, 'hex'), data = alloc(input.length + 16), reader = alloc(16);
    heap.set(input, data);
    view.setUint32(reader, data, true);
    view.setUint32(reader + 4, input.length, true);
    const object = alloc(65536), renderer = alloc(65536);
    view.setUint32(object + 1388, renderer, true);
    let failure = null;
    try {
      if (operation === 'settings') e.observe_settings(object, reader);
      else if (operation === 'profile') e.observe_profile(reader);
      else e.observe_dispatch(object, reader, 0);
    } catch (error) { failure = { name: error.name, message: error.message }; }
    observations.push({ operation, inputHex, failure, hostCalls,
      reader: { cursor: view.getUint32(reader + 8, true), bitCursor: view.getUint32(reader + 12, true) },
      flags: { accountData: heap[5662544], profileReady: heap[5662554], settingsInitialized: heap[6245084] },
      ...(operation === 'settings' ? {
        settingsSha256: hash(heap.subarray(object, object + 967)),
        settingsPrefix: Buffer.from(heap.subarray(object, object + 16)).toString('hex'),
      } : {}) });
  }
  return { schema: 'client.ready-input-contract-observation/1', build: layout.buildHash,
    originalSha256: layout.wasmSha256, originalSource: layout.source, originFunctions,
    transformation: changed.transformation,
    driverSha256: hash(await fs.readFile(fileURLToPath(import.meta.url))),
    environment: { node: process.version, v8: process.versions.v8, platform: process.platform,
      architecture: process.arch }, observations,
    result: 'observed-not-accepted',
    preconditions: ['Each case is a fresh original instance with zeroed native input/context objects.',
      'Only the original memcpy import a.Ka is implemented; all other imports stop the case.',
      'Decoded command bytes bypass transport and are sent only to the actual original dispatch function.'],
    gaps: ['This is not natural browser initialization or a complete identity/profile/settings parser.',
      'Transport encoding, receive epoch, original JS storage and full frame readiness remain external.'] };
}

async function main() {
  assert.equal(process.argv.length, 4, 'Expected --out <new-directory>');
  assert.equal(process.argv[2], '--out', 'Expected --out <new-directory>');
  const out = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(out), { recursive: true });
  await fs.mkdir(out, { recursive: false });
  const result = await observeReadyContract();
  await fs.writeFile(path.join(out, 'original.json'), `${JSON.stringify(result, null, 2)}\n`);
  console.log(`Observed ${result.observations.length} bounded original ready-input cases.`);
}

if (process.argv[1] &&
    await fs.realpath(path.resolve(process.argv[1])).catch(() => undefined) === fileURLToPath(import.meta.url)) {
  main().catch(error => { console.error(error.stack ?? String(error)); process.exitCode = 1; });
}
