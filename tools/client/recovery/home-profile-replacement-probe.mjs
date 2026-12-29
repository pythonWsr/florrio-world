import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, JS_SHA, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports } from './original-runner.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));

// These locations only observe and prepare an isolated original-Wasm fixture.
const original = Object.freeze({
  accountPresent: 5662544,
  subsystemInitialized: 5662552,
  dataInitialized: 5662553,
  profileReady: 5662554,
});

export const rejectedHomeProfileInputs = Object.freeze([
  '', '0b00', '0c', '0c68', '0c68656c6c6f',
]);

export async function probeHomeProfileReplacement() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_home_profile: 2545,
    observe_dispatch: 2418,
  });
  assert.equal(patched.transformation.codeAndDataUnchanged, true);
  const module = await WebAssembly.compile(patched.bytes);
  const imports = {}, calls = new Map();
  let exports;
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      const name = `${entry.module}.${entry.name}`;
      calls.set(name, (calls.get(name) ?? 0) + 1);
      assert.equal(name, 'a.Ka', `Undeclared profile-replacement import ${name}`);
      const [destination, source, length] = args;
      const heap = new Uint8Array(exports.Nf.buffer);
      assert(destination >= 0 && source >= 0 && length >= 0);
      assert(destination + length <= heap.length && source + length <= heap.length);
      heap.copyWithin(destination, source, source + length);
      return 0;
    };
  }
  exports = (await WebAssembly.instantiate(module, imports)).exports;
  const heap = new Uint8Array(exports.Nf.buffer), view = new DataView(heap.buffer);
  const allocate = size => {
    const pointer = exports.Qf(size);
    assert(pointer > 0 && pointer + size <= heap.length);
    heap.fill(0, pointer, pointer + size);
    return pointer;
  };
  const source = allocate(256), reader = allocate(16), owner = allocate(65536);
  const prepareReader = input => {
    assert(input.length <= 256);
    heap.fill(0, source, source + 256);
    heap.set(input, source);
    view.setUint32(reader, source, true);
    view.setUint32(reader + 4, input.length, true);
    view.setUint32(reader + 8, 0, true);
    view.setUint32(reader + 12, 0, true);
  };
  const observations = [];
  try {
    for (const priorReady of [false, true]) {
      for (const effects of [false, true]) {
        for (const inputHex of rejectedHomeProfileInputs) {
          prepareReader(Buffer.from([12, 99, 97, 99, 104, 101, 100, 0]));
          exports.observe_home_profile(reader);
          assert.equal(heap[original.accountPresent], 1);
          heap[original.subsystemInitialized] = 1;
          heap[original.dataInitialized] = 1;
          heap[original.profileReady] = Number(priorReady);
          const input = Buffer.from(inputHex, 'hex');
          const envelope = Buffer.from([72, input.length, ...input]);
          prepareReader(envelope);
          exports.observe_dispatch(owner, reader, Number(!effects));
          assert.equal(heap[original.accountPresent], Number(!effects));
          assert.equal(heap[original.profileReady], Number(priorReady));
          assert.equal(view.getUint32(reader + 8, true), envelope.length);
          assert.equal(view.getUint32(reader + 12, true), 0);
          observations.push({
            priorReady, effects, inputHex,
            accountPresent: heap[original.accountPresent] !== 0,
            profileReady: heap[original.profileReady] !== 0,
            outerCursor: view.getUint32(reader + 8, true),
            envelopeBytes: envelope.length,
          });
        }
      }
    }
  } finally {
    for (const pointer of [owner, reader, source]) exports.Pf(pointer);
  }
  return {
    schema: 'world.client-home-profile-replacement-observation/1',
    build: BUILD, originalSha256: sha256(wasm), jsSha256: sha256(js),
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    transformation: patched.transformation,
    declaredHostImports: { 'a.Ka': 'original complete-memory copyWithin' },
    hostCalls: Object.fromEntries(calls),
    caseCount: observations.length, observations,
    limits: [
      'Isolated original f2418 command-72 rejection and skip-effects paths only.',
      'Prior account data is installed by original f2545; initialization and freshness flags are fixture inputs.',
      'All non-memcpy imports trap, including browser storage; no persistence operation was invoked.',
      'Successful profile dispatch, natural browser startup, authorization and full homepage are not tested.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 || (args.length === 2 && args[0] === '--out' && args[1]),
    'Usage: node tools/client/recovery/home-profile-replacement-probe.mjs [--out report.json]');
  const text = `${JSON.stringify(await probeHomeProfileReplacement(), null, 2)}\n`;
  if (args.length) {
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, text);
    console.log(output);
  } else {
    process.stdout.write(text);
  }
}
