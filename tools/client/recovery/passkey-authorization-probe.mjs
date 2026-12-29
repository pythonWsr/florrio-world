import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, JS_SHA, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports } from './original-runner.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));

// Analysis-only locations for isolated execution of unchanged original Wasm.
const original = Object.freeze({
  mode: 5650720, inFlight: 5650721, generation: 5650724,
  ownerPresent: 5440332, requests: 5440344, activeOwner: 5441732,
  oauthInitialized: 5650640, oauthPresent: 5650632,
  guestSelected: 4655592, temporaryLogin: 4655652,
  passkeySkipped: 4663825, timerStarted: 6245296, timerStart: 6245288,
  capability: 5402655, capabilityInitialized: 5402656,
  rp: 6370592, rpInitialized: 6370596,
  accountPresent: 5662544, profileFresh: 5662554,
  accountInitialized: 5662552, accountConstructed: 5662553,
  accountHandle: 5650736, nickname: 5650760, retained: 5650716,
  getRegistryCount: 6302892, createRegistryCount: 6302864,
});
const functions = Object.freeze({
  observe_advance: 1233,
  observe_get_completion: 5333,
  observe_create_completion: 5336,
  observe_get_dispatch: 2455,
  observe_create_dispatch: 2456,
  observe_server_dispatch: 2418,
  observe_transient_reset: 1535,
  observe_reset: 1539,
  observe_release_request: 534,
});

function leb(value) {
  const bytes = [];
  do {
    const next = value & 127;
    value = Math.floor(value / 128);
    bytes.push(next | (value ? 128 : 0));
  } while (value);
  return Buffer.from(bytes);
}

const field = bytes => Buffer.concat([leb(bytes.length), bytes]);
const cstring = bytes => {
  const at = bytes.indexOf(0);
  return Buffer.concat([bytes.subarray(0, at < 0 ? bytes.length : at), Buffer.from([0])]);
};
const fixtureBytes = (length, seed = 1) =>
  Buffer.from(Array.from({ length }, (_, index) => (index * 73 + seed) & 255));
const fixtureText = (length, seed = 1) =>
  Buffer.from(Array.from({ length }, (_, index) => 33 + (index + seed) % 90));

export function passkeyWireCases() {
  const cases = [];
  const shapes = [
    [0, 0, 0], [1, 1, 1], [10, 10, 10], [11, 11, 11],
    [63, 64, 65], [127, 128, 129], [255, 256, 257], [1024, 2048, 8192],
  ];
  for (const algorithm of [-2147483648, -257, -7, 0, 1, 2147483647]) {
    for (const [idLength, keyLength, textLength] of shapes) {
      for (const nul of [false, true]) {
        const credentialId = fixtureBytes(idLength, 3);
        const publicKey = fixtureBytes(keyLength, 7);
        const clientData = fixtureText(textLength, 9);
        if (nul && clientData.length) clientData[Math.floor(clientData.length / 2)] = 0;
        cases.push({ kind: 'create',
          name: `create:${algorithm}:${idLength}:${keyLength}:${textLength}:nul=${nul}`,
          algorithm, credentialId, publicKey, clientData });
      }
    }
  }
  for (const [idLength, dataLength, textLength] of shapes) {
    for (const nul of [false, true]) {
      const clientData = fixtureText(textLength, 5);
      const userHandle = fixtureText(textLength, 11);
      if (nul && clientData.length) clientData[Math.floor(clientData.length / 2)] = 0;
      if (nul && userHandle.length) userHandle[Math.floor(userHandle.length / 3)] = 0;
      cases.push({ kind: 'get',
        name: `get:${idLength}:${dataLength}:${textLength}:nul=${nul}`,
        clientData, authenticatorData: fixtureBytes(dataLength, 9),
        signature: fixtureBytes(dataLength + 1, 15), userHandle,
        credentialId: fixtureBytes(idLength, 21) });
    }
  }
  return cases;
}

export function passkeyWireInputLine(fixture) {
  const hex = value => value.toString('hex') || '-';
  return fixture.kind === 'create'
    ? `create ${fixture.algorithm} ${hex(fixture.credentialId)} ${hex(fixture.publicKey)} ${hex(fixture.clientData)}`
    : `get ${hex(fixture.clientData)} ${hex(fixture.authenticatorData)} ${hex(fixture.signature)} ${hex(fixture.userHandle)} ${hex(fixture.credentialId)}`;
}

function expectedPacket(fixture) {
  const algorithm = fixture.algorithm;
  const inner = fixture.kind === 'create'
    ? Buffer.concat([field(fixture.credentialId),
      leb(((algorithm << 1) ^ (algorithm >> 31)) >>> 0),
      field(fixture.publicKey), cstring(fixture.clientData)])
    : Buffer.concat([cstring(fixture.clientData), field(fixture.authenticatorData),
      field(fixture.signature), cstring(fixture.userHandle), field(fixture.credentialId)]);
  return Buffer.concat([Buffer.from([fixture.kind === 'create' ? 1 : 57]), field(inner)]);
}

async function openOriginalPasskey() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  assert(js.includes('4632807:()=>{try{return window.localStorage,!1}catch(a){return!0}}'));
  assert(js.includes('4624956:a=>{delete window.localStorage[y(a)]}'));
  const patched = addFunctionExports(wasm, functions);
  assert.equal(patched.transformation.codeAndDataUnchanged, true);
  const module = await WebAssembly.compile(patched.bytes);
  const imports = {}, calls = [];
  let exports;
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      const call = { name: `${entry.module}.${entry.name}`, args };
      calls.push(call);
      if (entry.module === 'a' && entry.name === 'Ka') {
        new Uint8Array(exports.Nf.buffer).copyWithin(args[0], args[1], args[1] + args[2]);
        return 0;
      }
      if (entry.module === 'a' && entry.name === 'a' &&
          [4618435, 4616735, 4619823, 4620284].includes(args[0])) {
        if (args[0] === 4618435 || args[0] === 4616735) {
          call.requestId = new DataView(exports.Nf.buffer).getUint32(args[2], true);
        }
        if (args[0] === 4620284) {
          const bytes = new Uint8Array(exports.Nf.buffer), view = new DataView(bytes.buffer);
          const at = view.getUint32(args[2] + 8, true);
          const size = view.getUint32(args[2] + 12, true);
          call.credentialId = Buffer.from(bytes.subarray(at, at + size)).toString('ascii');
        }
        return 0;
      }
      if (entry.module === 'a' && entry.name === 'a' &&
          args[0] === 4632807) return 0;
      if (entry.module === 'a' && entry.name === 'a' &&
          args[0] === 4624956) {
        const bytes = new Uint8Array(exports.Nf.buffer);
        const at = new DataView(bytes.buffer).getUint32(args[2], true);
        call.key = Buffer.from(bytes.subarray(at, bytes.indexOf(0, at))).toString('utf8');
        assert.equal(call.key, 'oauth2_data_DO_NOT_SHARE');
        return 0;
      }
      throw new Error(`Undeclared Passkey import ${entry.module}.${entry.name} ${args}`);
    };
  }
  ({ exports } = await WebAssembly.instantiate(module, imports));
  const heap = new Uint8Array(exports.Nf.buffer);
  const view = new DataView(heap.buffer);
  const get = at => view.getUint32(at, true);
  const put = (at, value) => view.setUint32(at, value, true);
  const alloc = size => {
    const at = exports.Qf(size);
    assert(at > 0 && at + size <= heap.length);
    heap.fill(0, at, at + size);
    return at;
  };
  const owner = alloc(65536), ownerState = alloc(25000);
  const context = alloc(8), response = alloc(4), result = alloc(80);
  const challenge = alloc(32), relyingParty = alloc(10);
  heap.set(Buffer.from('localhost\0'), relyingParty);
  put(original.rp, relyingParty);
  heap[original.rpInitialized] = 1;
  heap[original.capabilityInitialized] = 1;
  heap[original.capability] = 1;
  heap[original.accountInitialized] = 1;
  heap[original.accountConstructed] = 1;
  heap[original.oauthInitialized] = 1;
  const reset = () => {
    heap.fill(0, owner, owner + 65536);
    heap.fill(0, ownerState, ownerState + 25000);
    heap.fill(0, result, result + 80);
    heap.fill(0, context, context + 8);
    heap[original.ownerPresent] = 1;
    put(original.activeOwner, ownerState);
    put(ownerState, owner);
    put(original.generation, 7);
    put(context + 4, 7);
    put(ownerState + 24908, 32);
    put(ownerState + 24916, challenge);
    heap[ownerState + 24920] = 0;
    put(original.requests + 1408, 0);
    put(original.requests + 1412, 0);
    put(original.requests + 1416, 0);
    put(original.requests + 1420, 100);
    heap[original.mode] = 0;
    heap[original.inFlight] = 0;
    heap[original.oauthPresent] = 0;
    heap[original.temporaryLogin] = 0;
    heap[original.guestSelected] = 0;
  };
  const allocations = [];
  const source = value => {
    const at = alloc(Math.max(1, value.length));
    heap.set(value, at);
    allocations.push(at);
    return at;
  };
  const string = (at, value) => {
    if (value.length <= 10) {
      heap.set(value, at);
      heap[at + 11] = value.length;
      return;
    }
    put(at, source(value));
    put(at + 4, value.length);
    put(at + 8, (0x80000000 | (value.length + 1)) >>> 0);
  };
  const blob = (at, value) => {
    put(at + 4, value.length);
    put(at + 8, value.length);
    put(at + 12, source(value));
  };
  const releaseSources = () => {
    for (const at of allocations.splice(0)) exports.Pf(at);
  };
  const queue = queueOwner => {
    const count = get(queueOwner + 1408), data = get(queueOwner + 1416);
    return Array.from({ length: count }, (_, index) => {
      const at = data + index * 16, buffer = get(at + 4);
      return { sequence: get(at),
        packetHex: Buffer.from(heap.slice(get(buffer + 12),
          get(buffer + 12) + get(buffer + 4))).toString('hex') };
    });
  };
  const releaseQueue = queueOwner => {
    const count = get(queueOwner + 1408), data = get(queueOwner + 1416);
    for (let index = 0; index < count; ++index) {
      exports.observe_release_request(data + index * 16);
    }
    if (data) exports.Pf(data);
    put(queueOwner + 1408, 0);
    put(queueOwner + 1412, 0);
    put(queueOwner + 1416, 0);
  };
  const snapshot = () => ({
    mode: heap[original.mode], inFlight: heap[original.inFlight],
    ownerSubmitted: heap[ownerState + 24900],
    challengeSize: get(ownerState + 24908),
    challengeRequested: heap[ownerState + 24920],
    retained: heap[original.retained],
    passkeySkipped: heap[original.passkeySkipped],
    timerStarted: heap[original.timerStarted],
    timerStart: view.getFloat64(original.timerStart, true),
    guestSelected: heap[original.guestSelected],
  });
  return { exports, heap, view, get, put, alloc, owner, ownerState,
    context, response, result, reset, source, string, blob, releaseSources,
    queue, releaseQueue, snapshot, calls, transformation: patched.transformation,
    close() {
      for (const at of [relyingParty, challenge, result, response, context, ownerState, owner]) {
        exports.Pf(at);
      }
    } };
}

export async function probePasskeyAuthorization() {
  const state = await openOriginalPasskey();
  const { exports: e, heap, view, put, ownerState, context, response,
    result, snapshot } = state;
  const wire = [], lifecycle = [], registries = [], server = [];
  const installResult = fixture => {
    if (fixture.kind === 'create') {
      state.blob(result, fixture.credentialId);
      state.blob(result + 16, fixture.publicKey);
      put(result + 32, fixture.algorithm);
      state.string(result + 36, fixture.clientData);
    } else {
      state.string(result, fixture.clientData);
      state.blob(result + 12, fixture.authenticatorData);
      state.blob(result + 28, fixture.signature);
      state.string(result + 44, fixture.userHandle);
      state.blob(result + 56, fixture.credentialId);
    }
  };
  try {
    for (const fixture of passkeyWireCases()) {
      state.reset();
      heap[original.mode] = fixture.kind === 'create' ? 2 : 1;
      heap[original.inFlight] = 1;
      heap[ownerState + 24900] = 1;
      installResult(fixture);
      put(response, result);
      e[fixture.kind === 'create' ? 'observe_create_completion' : 'observe_get_completion'](
        context, response);
      const queue = state.queue(original.requests);
      assert.equal(queue.length, 1, fixture.name);
      assert.equal(queue[0].sequence, 100);
      assert.equal(queue[0].packetHex, expectedPacket(fixture).toString('hex'), fixture.name);
      assert.equal(snapshot().inFlight, 0);
      assert.equal(snapshot().challengeSize, 0);
      assert.equal(snapshot().mode, fixture.kind === 'create' ? 0 : 1);
      wire.push({ name: fixture.name, kind: fixture.kind, ...queue[0], state: snapshot() });
      state.releaseQueue(original.requests);
      state.releaseSources();
      heap[original.mode] = 0;
      e.observe_reset();
      assert.equal(heap[original.retained], 0);
    }

    for (const kind of ['get', 'create']) {
      for (const owner of [false, true]) {
        for (const generation of [false, true]) {
          for (const success of [false, true]) {
            if (success && owner && generation) continue;
            state.reset();
            heap[original.ownerPresent] = Number(owner);
            put(context + 4, generation ? 7 : 6);
            heap[original.mode] = kind === 'get' ? 1 : 2;
            heap[original.inFlight] = 1;
            heap[ownerState + 24900] = 1;
            heap[original.passkeySkipped] = 1;
            heap[original.timerStarted] = 1;
            view.setFloat64(original.timerStart, 12345.25, true);
            heap[original.guestSelected] = 1;
            put(response, success ? result : 0);
            e[kind === 'get' ? 'observe_get_completion' : 'observe_create_completion'](
              context, response);
            const observed = snapshot();
            assert.equal(observed.mode, 0);
            assert.equal(observed.inFlight, 0);
            assert.equal(observed.challengeSize, 32);
            assert.equal(observed.ownerSubmitted, kind === 'get' && owner ? 0 : 1);
            assert.equal(observed.passkeySkipped, kind === 'get' ? 0 : 1);
            assert.equal(observed.timerStarted, kind === 'get' ? 0 : 1);
            assert.equal(observed.guestSelected, kind === 'get' ? 0 : 1);
            assert.equal(observed.timerStart, 12345.25);
            assert.deepEqual(state.queue(original.requests), []);
            lifecycle.push({ name: `${kind}:owner=${owner}:generation=${generation}:success=${success}`,
              ...observed });
          }
        }
      }
    }

    for (const mode of [0, 1, 2]) {
      for (const pending of [false, true]) {
        for (const requested of [false, true]) {
          state.reset();
          heap[original.mode] = mode;
          heap[original.inFlight] = Number(pending);
          put(ownerState + 24908, 0);
          heap[ownerState + 24920] = Number(requested);
          e.observe_advance(ownerState + 24900);
          const observed = snapshot();
          const requestedNow = mode !== 0 && !pending && !requested;
          const queue = state.queue(state.owner);
          assert.equal(queue.length, Number(requestedNow));
          if (requestedNow) assert.equal(queue[0].packetHex, '2e');
          assert.equal(observed.challengeRequested, Number(requested || requestedNow));
          lifecycle.push({ name: `empty-challenge:mode=${mode}:pending=${pending}:requested=${requested}`,
            ...observed, queue });
          state.releaseQueue(state.owner);
        }
      }
    }

    for (const owner of [false, true]) {
      for (const submitted of [false, true]) {
        state.reset();
        heap[original.ownerPresent] = Number(owner);
        heap[ownerState + 24900] = Number(submitted);
        heap[original.mode] = 1;
        heap[original.inFlight] = 1;
        heap[original.passkeySkipped] = 1;
        heap[original.timerStarted] = 1;
        view.setFloat64(original.timerStart, 9876.5, true);
        heap[original.guestSelected] = 1;
        heap[5442248] = 0;
        const before = state.calls.length;
        e.observe_reset();
        const observed = snapshot();
        assert.equal(observed.mode, 0);
        assert.equal(observed.inFlight, 1);
        assert.equal(observed.passkeySkipped, 0);
        assert.equal(observed.timerStarted, 0);
        assert.equal(observed.timerStart, 9876.5);
        assert.equal(observed.guestSelected, 0);
        assert.equal(heap[5442248], Number(!owner || submitted));
        assert(state.calls.slice(before).some(call =>
          call.name === 'a.a' && call.args[0] === 4619823));
        lifecycle.push({ name: `reset:owner=${owner}:submitted=${submitted}`,
          refreshOwner: heap[5442248] !== 0, ...observed });
      }
    }

    for (const kind of ['get', 'create']) {
      for (const owner of [false, true]) {
        for (const generation of [false, true]) {
          for (const success of [false, true]) {
            state.reset();
            heap[original.mode] = kind === 'get' ? 1 : 2;
            heap[ownerState + 24900] = 1;
            heap[original.profileFresh] = 1;
            heap[original.accountPresent] = 1;
            state.string(original.accountHandle, Buffer.from('handle'));
            state.string(original.nickname, Buffer.from('Nick'));
            const before = state.calls.length;
            e.observe_advance(ownerState + 24900);
            const request = state.calls.slice(before).find(call =>
              call.name === 'a.a' && call.args[0] === (kind === 'get' ? 4618435 : 4616735));
            assert(request?.requestId > 0);
            const registryCount = kind === 'get'
              ? original.getRegistryCount : original.createRegistryCount;
            assert.equal(state.get(registryCount), 1);
            heap[original.ownerPresent] = Number(owner);
            put(original.generation, generation ? 7 : 8);
            const fixture = passkeyWireCases().find(value =>
              value.kind === kind && value.credentialId.length === 11 &&
              !value.name.endsWith('true'));
            installResult(fixture);
            const dispatch = kind === 'get' ? e.observe_get_dispatch : e.observe_create_dispatch;
            dispatch(request.requestId, success ? result : 0);
            assert.equal(state.get(registryCount), 0);
            const accepted = success && owner && generation;
            const observed = snapshot();
            assert.equal(observed.inFlight, 0);
            assert.equal(observed.mode, accepted && kind === 'get' ? 1 : 0);
            const queue = state.queue(original.requests);
            assert.equal(queue.length, Number(accepted));
            if (accepted) assert.equal(queue[0].packetHex, expectedPacket(fixture).toString('hex'));
            heap[original.inFlight] = 1;
            heap[ownerState + 24900] = 1;
            const consumed = snapshot();
            dispatch(request.requestId, result);
            dispatch(request.requestId + 100000, result);
            assert.deepEqual(snapshot(), consumed);
            assert.equal(state.get(registryCount), 0);
            registries.push({ name: `${kind}:owner=${owner}:generation=${generation}:success=${success}`,
              requestId: request.requestId, accepted, duplicateAndUnknownIgnored: true,
              registryCount: state.get(registryCount), queue, state: observed });
            state.releaseQueue(original.requests);
            state.releaseSources();
            e.observe_reset();
            heap[original.accountPresent] = 0;
            heap[original.profileFresh] = 0;
          }
        }
      }
    }

    const dispatch = (bytes, effects) => {
      const source = state.alloc(bytes.length), reader = state.alloc(16);
      heap.set(bytes, source);
      put(reader, source);
      put(reader + 4, bytes.length);
      e.observe_server_dispatch(state.owner, reader, Number(!effects));
      const cursor = state.get(reader + 8), bits = state.get(reader + 12);
      e.Pf(reader);
      e.Pf(source);
      return { cursor, bits };
    };
    for (const fixture of [
      { name: 'exact', retained: true, effects: true, supported: true, id: Buffer.from([1, 2, 255]) },
      { name: 'unsupported-browser', retained: true, effects: true, supported: false, id: Buffer.from([1, 2, 255]) },
      { name: 'mismatched-byte', retained: true, effects: true, supported: true, id: Buffer.from([1, 3, 255]) },
      { name: 'mismatched-length', retained: true, effects: true, supported: true, id: Buffer.from([1, 2]) },
      { name: 'missing-retained', retained: false, effects: true, supported: true, id: Buffer.from([1, 2, 255]) },
      { name: 'empty-retained-id', retained: true, empty: true, effects: true, supported: true, id: Buffer.alloc(0) },
      { name: 'skip-effects', retained: true, effects: false, supported: true, id: Buffer.from([1, 2, 255]) },
    ]) {
      state.reset();
      if (fixture.retained) {
        const value = { kind: 'get', clientData: Buffer.from('json'),
          authenticatorData: Buffer.from([8]), signature: Buffer.from([9]),
          userHandle: Buffer.from('handle'),
          credentialId: fixture.empty ? Buffer.alloc(0) : Buffer.from([1, 2, 255]) };
        installResult(value);
        heap[original.mode] = 1;
        heap[original.inFlight] = 1;
        put(response, result);
        e.observe_get_completion(context, response);
        state.releaseQueue(original.requests);
        state.releaseSources();
      }
      heap[original.capability] = Number(fixture.supported);
      const before = state.calls.length;
      const packet = Buffer.concat([Buffer.from([3]), field(fixture.id)]);
      const position = dispatch(Buffer.concat([packet, Buffer.from([0xa5])]), fixture.effects);
      assert.deepEqual(position, { cursor: packet.length, bits: 0 });
      const matches = fixture.name === 'exact' || fixture.name === 'unsupported-browser';
      assert.equal(snapshot().retained, Number(fixture.retained && !matches));
      const advisory = state.calls.slice(before).filter(call => call.credentialId !== undefined);
      assert.equal(advisory.length, Number(matches && fixture.supported));
      if (advisory.length) assert.equal(advisory[0].credentialId, 'AQL_');
      server.push({ command: 3, name: fixture.name, effects: fixture.effects,
        payloadHex: field(fixture.id).toString('hex'), ...position,
        retained: snapshot().retained !== 0,
        advisories: advisory.map(call => call.credentialId) });
      e.observe_reset();
    }
    heap[original.capability] = 1;
    for (const effects of [false, true]) {
      state.reset();
      heap[original.mode] = 1;
      heap[original.inFlight] = 1;
      heap[original.passkeySkipped] = 1;
      heap[original.timerStarted] = 1;
      heap[original.guestSelected] = 1;
      heap[ownerState + 24900] = 1;
      heap[5442248] = 0;
      const position = dispatch(Buffer.from([82, 0xa5]), effects);
      assert.deepEqual(position, { cursor: 1, bits: 0 });
      const observed = snapshot();
      assert.equal(observed.mode, effects ? 0 : 1);
      assert.equal(observed.inFlight, 1);
      assert.equal(observed.passkeySkipped, effects ? 0 : 1);
      assert.equal(observed.timerStarted, effects ? 0 : 1);
      assert.equal(observed.guestSelected, effects ? 0 : 1);
      assert.equal(heap[5442248], Number(effects));
      server.push({ command: 82, effects, ...position,
        refreshOwner: heap[5442248] !== 0, state: observed });
    }
  } finally {
    state.releaseSources();
    state.close();
  }
  return {
    schema: 'client.passkey-authorization-original/1',
    build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    functions, transformation: state.transformation,
    wireCaseCount: wire.length, lifecycleCaseCount: lifecycle.length,
    registryCaseCount: registries.length, serverCaseCount: server.length,
    wire, lifecycle, registries, server,
    declaredHostImports: {
      'a.Ka': 'bounded complete-memory copyWithin',
      'a.a': 'record original credential create/get, preventSilentAccess and unknown-credential requests; report localStorage available and record/assert OAuth-key deletions; no browser or authenticator',
    },
    hostCalls: Object.fromEntries(Array.from(new Set(state.calls.map(call => call.name)))
      .map(name => [name, state.calls.filter(call => call.name === name).length])),
    storageDeletes: state.calls.filter(call => call.key).map(call => call.key),
    limits: [
      'Isolated execution of original callback, challenge gate and reset functions with explicit owner/profile/callback fixtures.',
      'Only exports are appended; all original code and data sections remain unchanged.',
      'Wire values are synthetic fixtures, not credentials; no signature generation or verification is implemented or bypassed.',
      'Natural homepage, real WebAuthn, server acceptance, persistence and browser promise scheduling remain unverified here.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 || (args.length === 2 && args[0] === '--out' && args[1]),
    'Usage: node tools/client/recovery/passkey-authorization-probe.mjs [--out report.json]');
  const report = `${JSON.stringify(await probePasskeyAuthorization(), null, 2)}\n`;
  if (args.length) {
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, report);
    console.log(output);
  } else process.stdout.write(report);
}
