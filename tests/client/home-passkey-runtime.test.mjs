import assert from 'node:assert/strict';
import { test } from 'node:test';

import {
  bindHomePasskeyRuntime, createHomePasskeyRuntime,
} from '../../client/host/home_passkey_runtime.mjs';

const settle = () => new Promise(resolve => setImmediate(resolve));
const array = value => Array.from(value);
const registration = () => ({
  rawId: Uint8Array.of(1, 2).buffer,
  response: {
    getPublicKey: () => Uint8Array.of(3, 4).buffer,
    getPublicKeyAlgorithm: () => -7,
    clientDataJSON: Uint8Array.of(5, 6).buffer,
  },
});
const assertion = () => ({
  rawId: Uint8Array.of(15, 16).buffer,
  response: {
    clientDataJSON: Uint8Array.of(7, 8).buffer,
    authenticatorData: Uint8Array.of(9, 10).buffer,
    signature: Uint8Array.of(11, 12).buffer,
    userHandle: Uint8Array.of(13, 14).buffer,
  },
});
const createRequest = () => ({
  requestId: 12,
  challenge: Uint8Array.of(30, 31),
  userId: Uint8Array.of(32, 33),
  name: 'Guest',
  displayName: 'Guest',
});

function fixture({ hostname = 'localhost', behavior = 'success',
  controllerFails = false, advisory = 'success', getCredential = assertion,
  createCredential = registration } = {}) {
  const trace = [], calls = [], completions = [], advisories = [];
  let resolvePending;
  const response = (kind, request) => {
    trace.push(kind);
    calls.push({ kind, request });
    if (behavior === 'throw') throw new Error('synthetic API throw');
    if (behavior === 'reject') return Promise.reject(new Error('synthetic API rejection'));
    if (behavior === 'pending') return new Promise(resolve => { resolvePending = resolve; });
    return Promise.resolve(kind === 'create' ? createCredential() : getCredential());
  };
  const signal = (kind, details) => {
    trace.push(kind);
    advisories.push({ kind, details });
    if (advisory === 'throw') throw new Error('synthetic advisory throw');
    if (advisory === 'reject') return Promise.reject(new Error('synthetic advisory rejection'));
    return Promise.resolve();
  };
  const environment = {
    location: { hostname },
    btoa: globalThis.btoa,
    AbortController: class {
      constructor() {
        trace.push('new-controller');
        if (controllerFails) throw new Error('synthetic controller failure');
        this.signal = { fixture: true };
      }
      abort() { trace.push('abort'); }
    },
    navigator: { credentials: {
      create: request => response('create', request),
      get: request => response('get', request),
      preventSilentAccess: () => signal('preventSilentAccess'),
    } },
    PublicKeyCredential: {
      signalCurrentUserDetails: details => signal('currentUserDetails', details),
      signalUnknownCredential: details => signal('unknownCredential', details),
    },
  };
  if (advisory === 'absent') {
    environment.navigator.credentials = undefined;
    environment.PublicKeyCredential = undefined;
  }
  const runtime = createHomePasskeyRuntime({
    environment,
    onCreate: (requestId, value) => completions.push({ kind: 'create', requestId, value }),
    onGet: (requestId, value) => completions.push({ kind: 'get', requestId, value }),
  });
  return { runtime, environment, trace, calls, completions, advisories,
    resolvePending: value => resolvePending(value) };
}

test('standard create/get options and owned callback bytes match the original boundary', async () => {
  const host = fixture();
  const request = createRequest();
  host.runtime.create(request);
  request.challenge.fill(0);
  request.userId.fill(0);
  await settle();
  const create = host.calls[0].request;
  assert.deepEqual(create.publicKey.authenticatorSelection,
    { userVerification: 'discouraged', residentKey: 'required', requireResidentKey: true });
  assert.equal(create.publicKey.attestation, 'none');
  assert.deepEqual(create.publicKey.pubKeyCredParams,
    [{ alg: -7, type: 'public-key' }, { alg: -257, type: 'public-key' }]);
  assert.deepEqual(create.publicKey.rp, { id: 'localhost', name: 'florr.io' });
  assert.deepEqual(array(create.publicKey.challenge), [30, 31]);
  assert.deepEqual(array(create.publicKey.user.id), [32, 33]);
  assert.equal(create.publicKey.user.name, 'Guest');
  assert.equal(create.publicKey.user.displayName, 'Guest');
  const created = host.completions[0];
  assert.equal(created.requestId, 12);
  assert.deepEqual(array(created.value.credentialId), [1, 2]);
  assert.deepEqual(array(created.value.publicKey), [3, 4]);
  assert.equal(created.value.algorithm, -7);
  assert.deepEqual(array(created.value.clientData), [5, 6]);
  const challenge = Uint8Array.of(40, 41);
  host.runtime.get({ requestId: 13, challenge });
  challenge.fill(0);
  await settle();
  const get = host.calls[1].request;
  assert.equal(get.mediation, 'optional');
  assert.equal(get.publicKey.rpId, 'localhost');
  assert.equal(get.publicKey.userVerification, 'discouraged');
  assert.equal(Object.hasOwn(get.publicKey, 'allowCredentials'), false);
  assert.deepEqual(array(get.publicKey.challenge), [40, 41]);
  assert.deepEqual(host.trace.slice(0, 5),
    ['new-controller', 'create', 'abort', 'new-controller', 'get']);
  const received = host.completions[1];
  assert.equal(received.requestId, 13);
  assert.deepEqual(Object.fromEntries(Object.entries(received.value)
    .map(([key, value]) => [key, array(value)])), {
    clientData: [7, 8], authenticatorData: [9, 10], signature: [11, 12],
    userHandle: [13, 14], credentialId: [15, 16],
  });
  host.runtime.dispose();
});

test('all four RP hosts and cached hostname retain the original selection', async () => {
  for (const [hostname, expected] of [
    ['florr.io', 'florr.io'], ['sandbox.florr.io', 'florr.io'],
    ['notflorr.io', 'notflorr.io'], ['localhost', 'localhost'],
  ]) {
    const host = fixture({ hostname });
    host.runtime.get({ requestId: 1, challenge: [] });
    host.environment.location.hostname = 'changed.invalid';
    host.runtime.create(createRequest());
    await settle();
    assert.equal(host.calls[0].request.publicKey.rpId, expected);
    assert.equal(host.calls[1].request.publicKey.rp.id, expected);
    host.runtime.dispose();
  }
});

test('null key, rejected API, synchronous failure and unreadable response complete once', async () => {
  for (const kind of ['create', 'get']) {
    for (const behavior of ['throw', 'reject', 'unreadable', 'missing-api']) {
      const unreadable = () => ({
        get response() { throw new Error('synthetic unreadable response'); },
      });
      const host = fixture({
        behavior, getCredential: unreadable, createCredential: unreadable,
      });
      if (behavior === 'missing-api') host.environment.navigator.credentials = undefined;
      host.runtime[kind](createRequest());
      await settle();
      assert.equal(host.completions.length, 1, `${kind}:${behavior}`);
      assert.equal(host.completions[0].kind, kind);
      assert.equal(host.completions[0].requestId, 12);
      assert.equal(host.completions[0].value, undefined);
      host.runtime.dispose();
    }
  }
  const host = fixture({
    createCredential: () => {
      const value = registration();
      value.response.getPublicKey = () => null;
      return value;
    },
    getCredential: () => {
      const value = assertion();
      value.response.userHandle = null;
      return value;
    },
  });
  host.runtime.create(createRequest());
  host.runtime.get({ requestId: 14, challenge: [] });
  await settle();
  assert.equal(host.completions[0].value, undefined);
  assert.deepEqual(array(host.completions[1].value.userHandle), []);
  host.runtime.dispose();
});

test('AbortController failure still attempts credentials and teardown suppresses callbacks', async () => {
  const controller = fixture({ controllerFails: true });
  controller.runtime.create(createRequest());
  await settle();
  assert.equal(controller.calls[0].request.signal, undefined);
  assert(controller.completions[0].value);
  controller.runtime.dispose();
  const pending = fixture({ behavior: 'pending' });
  pending.runtime.get({ requestId: 18, challenge: [] });
  pending.runtime.dispose();
  pending.runtime.dispose();
  assert.equal(pending.trace.filter(value => value === 'abort').length, 1);
  pending.resolvePending(assertion());
  await settle();
  assert.deepEqual(pending.completions, []);
  pending.runtime.get({ requestId: 19, challenge: [] });
  assert.equal(pending.calls.length, 1);
});

test('pending requests retain their original callback identity after input mutation', async () => {
  for (const kind of ['create', 'get']) {
    const host = fixture({ behavior: 'pending' });
    const request = createRequest();
    host.runtime[kind](request);
    request.requestId = 999;
    host.resolvePending(kind === 'create' ? registration() : assertion());
    await settle();
    assert.equal(host.completions.length, 1);
    assert.equal(host.completions[0].requestId, 12);
    host.runtime.dispose();
  }
});

test('completion fields own every byte independently of native response buffers', async () => {
  const created = registration(), received = assertion();
  const host = fixture({
    createCredential: () => created, getCredential: () => received,
  });
  host.runtime.create(createRequest());
  host.runtime.get({ requestId: 13, challenge: [] });
  await settle();
  for (const buffer of [created.rawId, created.response.getPublicKey(),
    created.response.clientDataJSON, received.rawId,
    ...Object.values(received.response)]) {
    new Uint8Array(buffer).fill(0);
  }
  const create = host.completions[0].value;
  assert.deepEqual(array(create.credentialId), [1, 2]);
  assert.deepEqual(array(create.publicKey), [3, 4]);
  assert.deepEqual(array(create.clientData), [5, 6]);
  const get = host.completions[1].value;
  assert.deepEqual(Object.fromEntries(Object.entries(get)
    .map(([key, value]) => [key, array(value)])), {
    clientData: [7, 8], authenticatorData: [9, 10], signature: [11, 12],
    userHandle: [13, 14], credentialId: [15, 16],
  });
  host.runtime.dispose();
});

test('advisories swallow absence, throws and rejection without running credential requests', async () => {
  for (const advisory of ['success', 'throw', 'reject', 'absent']) {
    const host = fixture({ advisory });
    host.runtime.preventSilentAccess();
    host.runtime.currentUserDetails({
      userId: new TextEncoder().encode('handle'), name: 'Name', displayName: 'Name',
    });
    host.runtime.unknownCredential(Uint8Array.of(1, 2));
    await settle();
    assert.equal(host.calls.length, 0);
    assert.equal(host.completions.length, 0);
    if (advisory !== 'absent') {
      assert.deepEqual(host.advisories, [
        { kind: 'preventSilentAccess', details: undefined },
        { kind: 'currentUserDetails',
          details: { rpId: 'localhost', userId: 'aGFuZGxl', name: 'Name', displayName: 'Name' } },
        { kind: 'unknownCredential', details: { rpId: 'localhost', credentialId: 'AQI' } },
      ]);
    }
    host.runtime.dispose();
    const before = host.advisories.length;
    host.runtime.preventSilentAccess();
    host.runtime.currentUserDetails({});
    host.runtime.unknownCredential(new Uint8Array());
    assert.equal(host.advisories.length, before);
  }
});

test('advisory byte identifiers use native unpadded base64url for every byte', async () => {
  const host = fixture();
  for (const length of [0, 1, 2, 3, 127, 128, 255, 256, 257]) {
    const bytes = Uint8Array.from({ length }, (_, index) => index & 255);
    const expected = Buffer.from(bytes).toString('base64url');
    host.runtime.currentUserDetails({ userId: bytes, name: 'N', displayName: 'N' });
    host.runtime.unknownCredential(bytes);
    assert.equal(host.advisories.at(-2).details.userId, expected);
    assert.equal(host.advisories.at(-1).details.credentialId, expected);
  }
  await settle();
  host.runtime.dispose();
});

test('external-login reset caches storage access and deletes only its original property', () => {
  for (const unavailable of [false, true]) {
    const deleted = [];
    const data = {
      oauth2_data_DO_NOT_SHARE: 'synthetic external-login fixture',
      oauth2_token: 'synthetic separate token',
      cached_account_data: 'synthetic separate profile',
    };
    const storage = new Proxy(data, {
      deleteProperty(target, key) {
        deleted.push(key);
        return Reflect.deleteProperty(target, key);
      },
    });
    let accesses = 0;
    const environment = {
      get localStorage() {
        ++accesses;
        if (unavailable) throw new Error('synthetic denied storage access');
        return storage;
      },
    };
    const runtime = createHomePasskeyRuntime({
      environment, onCreate() {}, onGet() {},
    });
    runtime.clearExternalLogin();
    runtime.clearExternalLogin();
    assert.equal(accesses, unavailable ? 1 : 3);
    assert.deepEqual(deleted, unavailable ? [] :
      ['oauth2_data_DO_NOT_SHARE', 'oauth2_data_DO_NOT_SHARE']);
    assert.equal(data.oauth2_token, 'synthetic separate token');
    assert.equal(data.cached_account_data, 'synthetic separate profile');
    runtime.dispose();
    runtime.clearExternalLogin();
    assert.equal(accesses, unavailable ? 1 : 3);
  }
  const environment = { localStorage: new Proxy({}, {
    deleteProperty() { throw new Error('synthetic deletion failure'); },
  }) };
  const runtime = createHomePasskeyRuntime({
    environment, onCreate() {}, onGet() {},
  });
  assert.throws(() => runtime.clearExternalLogin(), /synthetic deletion failure/);
  runtime.dispose();
});

test('typed binder forwards native values and disposes failed registrations', async () => {
  const host = fixture();
  const results = [];
  let callbacks;
  const app = {
    setPasskeyHost(...values) { callbacks = values; },
    passkeyCreateResult(id, result) { results.push({ kind: 'create', id, result }); },
    passkeyGetResult(id, result) { results.push({ kind: 'get', id, result }); },
  };
  const runtime = bindHomePasskeyRuntime({ app, environment: host.environment });
  assert.equal(callbacks.length, 6);
  callbacks[0](createRequest());
  callbacks[1]({ requestId: 15, challenge: Uint8Array.of(1) });
  await settle();
  assert.deepEqual(results.map(({ kind, id }) => ({ kind, id })),
    [{ kind: 'create', id: 12 }, { kind: 'get', id: 15 }]);
  assert.deepEqual(array(results[0].result.credentialId), [1, 2]);
  assert.deepEqual(array(results[1].result.signature), [11, 12]);
  runtime.dispose();
  const before = host.calls.length;
  callbacks[0](createRequest());
  callbacks[1]({ requestId: 16, challenge: [] });
  assert.equal(host.calls.length, before);
  host.runtime.dispose();

  let failedCallbacks;
  let failedResults = 0;
  const failure = new Error('synthetic host registration failure');
  assert.throws(() => bindHomePasskeyRuntime({
    app: {
      setPasskeyHost(...values) {
        failedCallbacks = values;
        values[0](createRequest());
        throw failure;
      },
      passkeyCreateResult() { ++failedResults; },
      passkeyGetResult() { ++failedResults; },
    },
    environment: host.environment,
  }), error => error === failure);
  failedCallbacks[0](createRequest());
  failedCallbacks[1]({ requestId: 17, challenge: [] });
  assert.equal(host.calls.length, before + 1);
  await settle();
  assert.equal(failedResults, 0);
  for (const missing of ['setPasskeyHost', 'passkeyCreateResult', 'passkeyGetResult']) {
    const incomplete = { ...app, [missing]: undefined };
    assert.throws(() => bindHomePasskeyRuntime({ app: incomplete }), new RegExp(missing));
  }
  assert.throws(() => bindHomePasskeyRuntime({
    app: { ...app, setPasskeyHost: () => false },
  }), /registration was rejected/);
});
