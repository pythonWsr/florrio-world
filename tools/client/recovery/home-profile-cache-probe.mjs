import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { addFunctionExports } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const original = {
  accountPresent: 5662544,
  subsystemInitialized: 5662552,
  dataInitialized: 5662553,
  profileReady: 5662554,
  storageUnavailable: 4632807,
  writeStorage: 4624894,
};

export async function probeHomeProfileCache() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  assert(js.includes('4624894:(a,b)=>{window.localStorage[y(a)]=y(b)}'));
  assert(js.includes('4632807:()=>{try{return window.localStorage,!1}catch(a){return!0}}'));
  const patched = addFunctionExports(wasm, { observe_dispatch: 2418 });
  const module = await WebAssembly.compile(patched.bytes);
  const modes = [];
  for (const mode of ['available', 'unavailable', 'write-fails']) {
    let e, bytes, view, reader;
    let memoryCopies = 0;
    const events = [];
    const text = pointer => {
      assert(pointer >= 0 && pointer < bytes.length);
      const end = bytes.indexOf(0, pointer);
      assert(end >= pointer);
      return Buffer.from(bytes.subarray(pointer, end)).toString('utf8');
    };
    const state = () => ({
      accountPresent: bytes[original.accountPresent] !== 0,
      profileReady: bytes[original.profileReady] !== 0,
      outerCursor: view.getUint32(reader + 8, true),
    });
    const imports = {};
    for (const entry of WebAssembly.Module.imports(module)) {
      assert.equal(entry.kind, 'function');
      imports[entry.module] ??= {};
      imports[entry.module][entry.name] = (...args) => {
        const name = `${entry.module}.${entry.name}`;
        if (name === 'a.Ka') {
          const [destination, source, length] = args;
          assert(destination >= 0 && source >= 0 && length >= 0);
          assert(destination + length <= bytes.length && source + length <= bytes.length);
          bytes.copyWithin(destination, source, source + length);
          ++memoryCopies;
          return 0;
        }
        assert.equal(name, 'a.a', `Undeclared profile-cache import ${name}`);
        const [operation, signature, argumentsPointer] = args;
        if (operation === original.storageUnavailable) {
          events.push({ kind: 'storage-access', signature: text(signature),
            unavailable: mode === 'unavailable', ...state() });
          return Number(mode === 'unavailable');
        }
        assert.equal(operation, original.writeStorage, 'Undeclared profile-cache ASM_CONST');
        const key = text(view.getUint32(argumentsPointer, true));
        const value = text(view.getUint32(argumentsPointer + 4, true));
        assert.equal(key, 'cached_account_data');
        const decoded = Buffer.from(value, 'base64');
        assert.equal(decoded.subarray(0, BUILD.length + 1).toString('ascii'), `${BUILD}\0`);
        assert.equal(decoded[BUILD.length + 1], 12);
        assert(decoded.length > 42);
        events.push({ kind: 'storage-write', signature: text(signature), key,
          textBytes: Buffer.byteLength(value), textSha256: sha256(Buffer.from(value)),
          snapshotBytes: decoded.length, snapshotSha256: sha256(decoded),
          build: BUILD, profileVersion: decoded[BUILD.length + 1], ...state() });
        if (mode === 'write-fails') throw new Error('fixture storage write failure');
        return 0;
      };
    }
    e = (await WebAssembly.instantiate(module, imports)).exports;
    bytes = new Uint8Array(e.Nf.buffer);
    view = new DataView(bytes.buffer);
    const allocate = size => {
      const pointer = e.Qf(size);
      assert(pointer > 0 && pointer + size <= bytes.length);
      bytes.fill(0, pointer, pointer + size);
      return pointer;
    };
    const source = allocate(256);
    reader = allocate(16);
    const owner = allocate(65536);
    bytes[original.subsystemInitialized] = 1;
    bytes[original.dataInitialized] = 1;
    const operations = mode === 'write-fails'
      ? [{ name: 'first', inputHex: '0c00', effects: true }]
      : [
        { name: 'first', inputHex: '0c00', effects: true },
        { name: 'duplicate', inputHex: '0c00', effects: true },
        { name: 'changed', inputHex: '0c68656c6c6f00', effects: true },
        { name: 'skip-effects', inputHex: '0c776f726c6400', effects: false },
      ];
    const observations = [];
    for (const operation of operations) {
      const input = Buffer.from(operation.inputHex, 'hex');
      const envelope = Buffer.from([72, input.length, ...input]);
      bytes.fill(0, source, source + 256);
      bytes.set(envelope, source);
      view.setUint32(reader, source, true);
      view.setUint32(reader + 4, envelope.length, true);
      view.setUint32(reader + 8, 0, true);
      view.setUint32(reader + 12, 0, true);
      const before = events.length;
      let failure = null;
      try { e.observe_dispatch(owner, reader, Number(!operation.effects)); }
      catch (error) { failure = { name: error.name, message: error.message }; }
      const after = state();
      assert.equal(after.accountPresent, true);
      assert.equal(after.profileReady, true);
      assert.equal(after.outerCursor, envelope.length);
      if (mode === 'write-fails') {
        assert.deepEqual(failure, { name: 'Error', message: 'fixture storage write failure' });
      } else {
        assert.equal(failure, null);
      }
      observations.push({ ...operation, ...after, failure,
        events: events.slice(before) });
    }
    assert(events.every(event => event.accountPresent && event.profileReady));
    assert.equal(events.filter(event => event.kind === 'storage-access').length, 1);
    assert.equal(events.filter(event => event.kind === 'storage-write').length,
      mode === 'available' ? 2 : mode === 'write-fails' ? 1 : 0);
    if (mode === 'available') {
      assert.equal(observations[1].events.length, 0);
      assert.equal(observations[3].events.length, 0);
      assert.notEqual(observations[0].events[1].snapshotSha256,
        observations[2].events[0].snapshotSha256);
    }
    for (const pointer of [owner, reader, source]) e.Pf(pointer);
    modes.push({ mode, memoryCopies, events, observations });
  }
  return {
    schema: 'client.home-profile-cache-observation/1',
    build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    transformation: patched.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    modes,
    result: 'observed-not-accepted',
    preconditions: [
      'Original code and data are unchanged; only f2418 is exported for the fixture.',
      'Subsystem/profile initialization guards are explicit fixture inputs.',
      'The localStorage access probe and write bridge use fixture responses, never actual browser storage.',
      'Only a.Ka memcpy and a.a for the two source-checked storage operations are allowed.',
      'Persisted text is decoded with Node standard Base64 solely to verify build/version framing.',
    ],
    gaps: [
      'This is not natural startup, browser storage acceptance, account authorization or rendering.',
      'The profile payloads intentionally use the original minimal/fallback parser domain.',
      'The optional post-cache Passkey/name continuation is not enabled by this fixture.',
      'A thrown write stops this isolated call; no exception recovery or retry policy is inferred.',
    ],
  };
}

async function main() {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out', 'Expected --out <new-file>');
  const destination = path.resolve(process.argv[3]);
  const result = await probeHomeProfileCache();
  await fs.mkdir(path.dirname(destination), { recursive: true });
  await fs.writeFile(destination, `${JSON.stringify(result, null, 2)}\n`, { flag: 'wx' });
  console.log(`Observed ${result.modes.length} original profile-cache storage modes.`);
}

if (process.argv[1] &&
    await fs.realpath(path.resolve(process.argv[1])).catch(() => undefined) === fileURLToPath(import.meta.url)) {
  main().catch(error => { console.error(error.stack ?? String(error)); process.exitCode = 1; });
}
