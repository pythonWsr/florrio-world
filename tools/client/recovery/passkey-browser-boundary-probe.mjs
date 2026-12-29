import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import vm from 'node:vm';
import { parse } from 'acorn';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const originalSha256 = 'bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef';
const selectors = Object.freeze({
  create: 4616735,
  get: 4618435,
  preventSilentAccess: 4619823,
  currentUser: 4619999,
  unknownCredential: 4620284,
  relyingParty: 4632611,
});
const digest = value => createHash('sha256').update(value).digest('hex');
const plain = value => JSON.parse(JSON.stringify(value));
const byteArray = value => Array.from(new Uint8Array(value));

function expressions(source) {
  const ast = parse(source, { ecmaVersion: 2022, sourceType: 'script', locations: true });
  const found = new Map();
  function visit(node) {
    if (node.type === 'Property' && node.key.type === 'Literal' &&
        Object.values(selectors).includes(node.key.value)) {
      assert.equal(node.value.type, 'ArrowFunctionExpression');
      assert(!found.has(node.key.value));
      const { start, end, loc } = node.value;
      found.set(node.key.value, {
        source: source.slice(start, end),
        range: { charOffset: start, charLength: end - start,
          byteOffset: Buffer.byteLength(source.slice(0, start)),
          byteLength: Buffer.byteLength(source.slice(start, end)),
          line: loc.start.line, column: loc.start.column,
          sha256: digest(source.slice(start, end)) },
      });
    }
    for (const child of Object.values(node)) {
      if (Array.isArray(child)) {
        for (const item of child) if (item?.type) visit(item);
      } else if (child?.type) visit(child);
    }
  }
  visit(ast);
  assert.equal(found.size, Object.keys(selectors).length);
  return found;
}

// This is an isolated observation host for unchanged original expressions.
// Its synthetic byte array and pointers are not a candidate browser interface.
function observationHost(selected, { method, credential, failure, hostname = 'localhost',
  signals = 'success', previousController = true, controllerFailure = false } = {}) {
  const memory = new Uint8Array(65536), trace = [], callbacks = [], allocations = new Map();
  const encoder = new TextEncoder(), decoder = new TextDecoder();
  let cursor = 256, options;
  const bytes = value => {
    const pointer = cursor;
    cursor += value.length || 1;
    memory.set(value, pointer);
    return [pointer, value.length];
  };
  const text = value => bytes(encoder.encode(value));
  const read = (pointer, length) => Array.from(memory.slice(pointer, pointer + length));
  const request = value => {
    options = value;
    trace.push(method);
    if (failure === 'throw') throw new Error('synthetic synchronous failure');
    if (failure === 'reject') return Promise.reject(new Error('synthetic rejection'));
    return Promise.resolve(credential);
  };
  const signal = value => {
    trace.push(value);
    if (signals === 'throw') throw new Error('synthetic signal failure');
    return signals === 'reject' ? Promise.reject(new Error('synthetic signal rejection'))
      : Promise.resolve();
  };
  const module = previousController
    ? { cp6AuthAbortController: { abort() { trace.push('abort-previous'); } } } : {};
  const context = vm.createContext({
    E: undefined,
    k: module,
    P: memory,
    X: memory,
    Uint8Array,
    R: value => value,
    y: (pointer, length) => decoder.decode(memory.subarray(pointer, pointer + length)),
    ba(length) {
      const [pointer] = bytes(new Uint8Array(length));
      allocations.set(pointer, length);
      trace.push('allocate');
      return pointer;
    },
    ra(pointer) {
      assert(allocations.delete(pointer));
      trace.push('free');
    },
    Vb(requestId, success, rawId, rawLength, key, keyLength, algorithm, client, clientLength) {
      trace.push('callback-create');
      callbacks.push({ requestId, success, rawId: read(rawId, rawLength),
        publicKey: read(key, keyLength), algorithm, clientData: read(client, clientLength) });
    },
    Wb(requestId, success, client, clientLength, authenticator, authenticatorLength,
      signature, signatureLength, handle, handleLength, rawId, rawLength) {
      trace.push('callback-get');
      callbacks.push({ requestId, success, clientData: read(client, clientLength),
        authenticatorData: read(authenticator, authenticatorLength),
        signature: read(signature, signatureLength), userHandle: read(handle, handleLength),
        rawId: read(rawId, rawLength) });
    },
    AbortController: class {
      constructor() {
        trace.push('new-controller');
        if (controllerFailure) throw new Error('synthetic controller failure');
        this.signal = { synthetic: true };
      }
    },
    navigator: { credentials: signals === 'absent' ? undefined : {
      create: request,
      get: request,
      preventSilentAccess() { return signal('preventSilentAccess'); },
    } },
    PublicKeyCredential: signals === 'absent' ? {} : {
      signalCurrentUserDetails(value) { options = value; return signal('currentUser'); },
      signalUnknownCredential(value) { options = value; return signal('unknownCredential'); },
    },
    location: { hostname },
    console: { warn() { trace.push('warn'); } },
  });
  const call = name => vm.runInContext(`(${selected.get(selectors[name]).source})`, context,
    { timeout: 1000 });
  return { call, text, bytes, callbacks, trace, allocations,
    options: () => options, module };
}

const registrationCredential = ({ publicKey = true, unreadable = false } = {}) => unreadable
  ? { get response() { throw new Error('synthetic response failure'); } }
  : { rawId: Uint8Array.of(1, 2).buffer, response: {
    getPublicKey: () => publicKey ? Uint8Array.of(3, 4, 5).buffer : null,
    getPublicKeyAlgorithm: () => -7,
    clientDataJSON: Uint8Array.of(6, 7, 8).buffer,
  } };

const assertionCredential = ({ handle = [15, 16], unreadable = false } = {}) => unreadable
  ? { get response() { throw new Error('synthetic response failure'); } }
  : { rawId: Uint8Array.of(17, 18).buffer, response: {
    clientDataJSON: Uint8Array.of(9, 10).buffer,
    authenticatorData: Uint8Array.of(11, 12).buffer,
    signature: Uint8Array.of(13, 14).buffer,
    userHandle: handle === null ? null : Uint8Array.from(handle).buffer,
  } };

async function settle() {
  await new Promise(resolve => setImmediate(resolve));
}

export async function probePasskeyBrowserBoundary() {
  const source = await fs.readFile(path.join(root, 'reference/52618cae/client.js'), 'utf8');
  assert.equal(digest(source), originalSha256);
  const selected = expressions(source), cases = [];
  const accept = (name, detail = {}) => cases.push({ name, ...detail });

  for (const fixture of [
    { name: 'create-success', credential: registrationCredential(), success: 1 },
    { name: 'create-null-public-key', credential: registrationCredential({ publicKey: false }), success: 0 },
    { name: 'create-rejection', failure: 'reject', success: 0 },
    { name: 'create-synchronous-failure', failure: 'throw', success: 0 },
    { name: 'create-unreadable-response', credential: registrationCredential({ unreadable: true }), success: 0 },
    { name: 'create-controller-failure', credential: registrationCredential(), controllerFailure: true, success: 1 },
  ]) {
    const host = observationHost(selected, { ...fixture, method: 'create' });
    const rp = host.text('localhost'), rpName = host.text('florr.io');
    const user = host.text('synthetic-public-handle'), name = host.text('Synthetic Guest');
    const challenge = host.bytes(Uint8Array.of(20, 21, 22));
    host.call('create')(41, ...rp, ...rpName, ...user, ...name, ...challenge, ...name);
    await settle();
    const options = host.options();
    assert.deepEqual(plain(options.publicKey.authenticatorSelection), {
      userVerification: 'discouraged', residentKey: 'required', requireResidentKey: true,
    });
    assert.equal(options.publicKey.attestation, 'none');
    assert.deepEqual(plain(options.publicKey.pubKeyCredParams), [
      { alg: -7, type: 'public-key' }, { alg: -257, type: 'public-key' },
    ]);
    assert.deepEqual(plain(options.publicKey.rp), { id: 'localhost', name: 'florr.io' });
    assert.deepEqual(byteArray(options.publicKey.challenge), [20, 21, 22]);
    assert.deepEqual(byteArray(options.publicKey.user.id),
      Array.from(new TextEncoder().encode('synthetic-public-handle')));
    assert.equal(options.publicKey.user.name, 'Synthetic Guest');
    assert.equal(options.publicKey.user.displayName, 'Synthetic Guest');
    assert.equal(options.signal === undefined, fixture.controllerFailure === true);
    assert.deepEqual(host.trace.slice(0, 3), ['abort-previous', 'new-controller', 'create']);
    assert.equal(host.callbacks.length, 1);
    assert.equal(host.callbacks[0].requestId, 41);
    assert.equal(host.callbacks[0].success, fixture.success);
    if (fixture.success) assert.deepEqual(host.callbacks[0], {
      requestId: 41, success: 1, rawId: [1, 2], publicKey: [3, 4, 5],
      algorithm: -7, clientData: [6, 7, 8],
    });
    else assert.deepEqual(host.callbacks[0], {
      requestId: 41, success: 0, rawId: [], publicKey: [], algorithm: 0, clientData: [],
    });
    assert.equal(host.allocations.size, 0);
    accept(fixture.name, { result: host.callbacks[0], trace: host.trace });
  }

  for (const fixture of [
    { name: 'get-success', credential: assertionCredential(), success: 1 },
    { name: 'get-null-user-handle', credential: assertionCredential({ handle: null }), success: 1 },
    { name: 'get-rejection', failure: 'reject', success: 0 },
    { name: 'get-synchronous-failure', failure: 'throw', success: 0 },
    { name: 'get-unreadable-response', credential: assertionCredential({ unreadable: true }), success: 0 },
    { name: 'get-controller-failure', credential: assertionCredential(), controllerFailure: true, success: 1 },
  ]) {
    const host = observationHost(selected, { ...fixture, method: 'get' });
    const rp = host.text('localhost'), challenge = host.bytes(Uint8Array.of(23, 24, 25));
    host.call('get')(42, ...rp, ...challenge);
    await settle();
    const options = host.options();
    assert.equal(options.mediation, 'optional');
    assert.equal(options.publicKey.rpId, 'localhost');
    assert.equal(options.publicKey.userVerification, 'discouraged');
    assert.deepEqual(byteArray(options.publicKey.challenge), [23, 24, 25]);
    assert.equal('allowCredentials' in options.publicKey, false);
    assert.equal(options.signal === undefined, fixture.controllerFailure === true);
    assert.deepEqual(host.trace.slice(0, 3), ['abort-previous', 'new-controller', 'get']);
    assert.equal(host.callbacks.length, 1);
    assert.equal(host.callbacks[0].requestId, 42);
    assert.equal(host.callbacks[0].success, fixture.success);
    if (fixture.success) assert.deepEqual(host.callbacks[0], {
      requestId: 42, success: 1, clientData: [9, 10], authenticatorData: [11, 12],
      signature: [13, 14], userHandle: fixture.name === 'get-null-user-handle' ? [] : [15, 16],
      rawId: [17, 18],
    });
    else assert.deepEqual(host.callbacks[0], {
      requestId: 42, success: 0, clientData: [], authenticatorData: [],
      signature: [], userHandle: [], rawId: [],
    });
    assert.equal(host.allocations.size, 0);
    accept(fixture.name, { result: host.callbacks[0], trace: host.trace });
  }

  for (const [hostname, expected] of [
    ['florr.io', 'florr.io'], ['test.florr.io', 'florr.io'],
    ['notflorr.io', 'notflorr.io'], ['localhost', 'localhost'],
  ]) {
    const host = observationHost(selected, { hostname });
    assert.equal(host.call('relyingParty')(), expected);
    accept(`rp-${hostname}`, { relyingParty: expected });
  }

  for (const signals of ['success', 'absent', 'reject', 'throw']) {
    const host = observationHost(selected, { signals });
    const rp = host.text('localhost'), id = host.text('c3ludGhldGlj');
    const name = host.text('Synthetic Guest');
    assert.doesNotThrow(() => host.call('preventSilentAccess')());
    assert.doesNotThrow(() => host.call('currentUser')(...rp, ...id, ...name, ...name));
    assert.doesNotThrow(() => host.call('unknownCredential')(...rp, ...id));
    await settle();
    if (signals !== 'absent') assert.deepEqual(plain(host.options()), {
      rpId: 'localhost', credentialId: 'c3ludGhldGlj',
    });
    assert.deepEqual(host.trace, signals === 'absent' ? []
      : ['preventSilentAccess', 'currentUser', 'unknownCredential']);
    accept(`advisory-signals-${signals}`, { trace: host.trace });
  }

  return {
    schema: 'client.passkey-browser-boundary/1',
    build: '52618caec8c835bda88ce34c17aa6214ef3f7f84',
    originalJavaScriptSha256: originalSha256,
    expressions: Object.fromEntries(Object.entries(selectors).map(([name, selector]) =>
      [name, { selector, ...selected.get(selector).range }])),
    caseCount: cases.length,
    cases,
    limitations: [
      'Only unchanged original JavaScript expressions run; no candidate runtime is evaluated.',
      'The navigator, credentials, abort controller and byte storage are synthetic fixtures.',
      'No real browser, authenticator, cryptographic operation, HTTP or WebSocket is used.',
      'This does not accept original Wasm callback state, wire payloads, or live account authorization.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 || (args.length === 2 && args[0] === '--out' && args[1]),
    'Usage: node tools/client/recovery/passkey-browser-boundary-probe.mjs [--out report.json]');
  const report = `${JSON.stringify(await probePasskeyBrowserBoundary(), null, 2)}\n`;
  if (args.length) {
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, report);
    console.log(output);
  } else console.log(report);
}
