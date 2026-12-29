import assert from 'node:assert/strict';
import test from 'node:test';
import vm from 'node:vm';
import { BROWSER_SCENARIOS, ORIGINAL_BROWSER_DEVICES, DISCOVERY_FAILURE, discoveryDerivedFixture, installBrowserFixture,
  probeOriginalBrowser } from '../../tools/client/recovery/browser-original.mjs';
import { compareBrowserSamples, calibrateBrowser } from '../../tools/client/recovery/browser-stability.mjs';
import { verifySettingsChain, decodeBrowserMessages } from '../../tools/client/recovery/browser-settings.mjs';
import { BUILD } from '../../tools/client/recovery/fixture.mjs';

function fixtureRuntime({ network = 'controlled-failure', responseFixture = DISCOVERY_FAILURE, cache = 'native' } = {}) {
  const context = vm.createContext({});
  vm.runInContext(`
    globalThis.window = globalThis;
    globalThis.__listeners = new Map();
    globalThis.addEventListener = (name, callback) => __listeners.set(name, callback);
    globalThis.Event = class Event { constructor(type) { this.type = type; } };
    globalThis.EventTarget = class EventTarget {
      constructor() { this.listeners = new Map(); }
      addEventListener(type, callback) { this.listeners.set(type, callback); }
      dispatchEvent(event) { event.target = this; this.listeners.get(event.type)?.(event); }
    };
    globalThis.performance = {};
    globalThis.crypto = {};
    globalThis.localStorage = {
      getItem(key) { return this[key] ?? null; }, setItem(key, value) { this[key] = String(value); },
      removeItem(key) { delete this[key]; }, clear() {},
    };
    globalThis.CanvasRenderingContext2D = class CanvasRenderingContext2D { fillText() {} };
    globalThis.WebSocket = class WebSocket extends EventTarget {
      constructor(url) { super(); this.url = url; this.readyState = 0; }
      send() {}
    };
    globalThis.__nativeFailures = [];
    globalThis.__nativeIDB = [];
    globalThis.IDBRequest = class IDBRequest extends EventTarget {
      dispatchEvent(event) {
        event.isTrusted = true;
        super.dispatchEvent(event);
        this['on' + event.type]?.(event);
      }
    };
    globalThis.IDBTransaction = class IDBTransaction extends EventTarget {
      constructor(database, stores, mode) {
        super(); this.db = database; this.objectStoreNames = stores; this.mode = mode; this.error = null;
      }
      objectStore(name) { return new IDBObjectStore(this, name); }
      complete() { this.dispatchEvent(Object.assign(new Event('complete'), {isTrusted: true})); }
    };
    globalThis.IDBObjectStore = class IDBObjectStore {
      constructor(transaction, name) { this.transaction = transaction; this.name = name; }
      get() {
        const request = new IDBRequest();
        __nativeIDB.push(() => {
          request.result = globalThis.__cacheValue;
          request.dispatchEvent(new Event('success'));
          this.transaction.complete();
        });
        return request;
      }
      put() {}
    };
    globalThis.IDBDatabase = class IDBDatabase {
      constructor(name, version) { this.name = name; this.version = version; this.objectStoreNames = []; }
      transaction(stores, mode = 'readonly') { return new IDBTransaction(this, stores, mode); }
      createObjectStore(name) { this.objectStoreNames.push(name); }
    };
    globalThis.IDBFactory = class IDBFactory {
      open(name, version) {
        const request = new IDBRequest();
        request.result = new IDBDatabase(name, version);
        request.transaction = new IDBTransaction(request.result, [], 'versionchange');
        __nativeIDB.push(() => {
          request.dispatchEvent(Object.assign(new Event('upgradeneeded'), {oldVersion: 0, newVersion: version}));
          request.transaction.complete();
          request.dispatchEvent(new Event('success'));
        });
        return request;
      }
    };
    globalThis.indexedDB = new IDBFactory();
    globalThis.XMLHttpRequest = class XMLHttpRequest extends EventTarget {
      constructor() { super(); this.state = 0; this.result = 0; }
      get readyState() { return this.state; }
      get status() { return this.result; }
      get statusText() { return ''; }
      get response() { return this.responseValue ?? null; }
      get responseURL() { return ''; }
      open() { this.state = 1; this.dispatchEvent(new Event('readystatechange')); }
      send() {
        this.dispatchEvent(new Event('loadstart'));
        __nativeFailures.push(() => {
          this.state = 4;
          this.result = globalThis.__responseStatus ?? 0;
          this.responseValue = this.result ? new ArrayBuffer(__responseBytes) : null;
          this.dispatchEvent(new Event('readystatechange'));
          this.dispatchEvent(new Event(this.result ? 'load' : 'error'));
          this.dispatchEvent(new Event('loadend'));
        });
      }
    };
  `, context);
  context.failure = DISCOVERY_FAILURE;
  context.network = network;
  context.responseFixture = responseFixture;
  context.cache = cache;
  context.__responseStatus = responseFixture.responseStatus;
  context.__responseBytes = responseFixture.responseBytes;
  vm.runInContext(`(${installBrowserFixture.toString()})({network,responseFixture,cache})`, context);
  return context;
}

test('browser fixtures are immutable and reject incomplete or unknown input before launch', async () => {
  for (const fixture of Object.values(BROWSER_SCENARIOS)) {
    assert(Object.isFrozen(fixture) && Object.isFrozen(fixture.actions) && Object.isFrozen(fixture.captures));
    assert(fixture.actions.every(Object.isFrozen));
  }
  assert(Object.isFrozen(ORIGINAL_BROWSER_DEVICES));
  for (const device of Object.values(ORIGINAL_BROWSER_DEVICES))
    assert(Object.isFrozen(device) && Object.isFrozen(device.viewport));
  assert.deepEqual(ORIGINAL_BROWSER_DEVICES.phone.viewport, { width: 390, height: 844 });
  assert.equal(ORIGINAL_BROWSER_DEVICES.phone.deviceScaleFactor, 3);
  assert.equal(ORIGINAL_BROWSER_DEVICES.phone.isMobile, true);
  assert.equal(ORIGINAL_BROWSER_DEVICES.phone.hasTouch, true);
  await assert.rejects(probeOriginalBrowser({ scenario: 'unknown', out: '/no-output' }), /Unknown original browser scenario/);
  await assert.rejects(probeOriginalBrowser({ scenario: 'login-guest', frames: 70, out: '/no-output' }), /capture fixture/);
  await assert.rejects(probeOriginalBrowser({ network: 'success', out: '/no-output' }), /Unknown original network fixture/);
  await assert.rejects(probeOriginalBrowser({ cache: 'empty-success', out: '/no-output' }), /Unknown browser cache capability/);
  await assert.rejects(probeOriginalBrowser({ device: 'unknown', out: '/no-output' }), /Unknown original browser device/);
});

test('cache-unavailable is an explicit capability fixture, not a fabricated cache success', () => {
  const context = fixtureRuntime({ cache: 'unavailable' });
  assert.equal(vm.runInContext('indexedDB', context), undefined);
  assert.equal(vm.runInContext('webkitIndexedDB', context), undefined);
  assert.equal(context.__recovery.events.filter((event) => event.kind === 'host-capability-read').length, 2);
  assert.equal(context.__recovery.events.find((event) => event.kind === 'host-capability-fixture').value.indexedDB,
    'unavailable');
});
test('native IDB draining keeps real upgrade, result and callbacks in the active transaction', async () => {
  const context = fixtureRuntime({ cache: 'native-drained' });
  vm.runInContext(`
    globalThis.delivered = [];
    const open = indexedDB.open('emscripten_filesystem', 1);
    open.onupgradeneeded = (event) => {
      event.target.result.createObjectStore('FILES');
      delivered.push(['upgrade', event.isTrusted]);
    };
    open.onsuccess = (event) => {
      delivered.push(['open', event.target.result.name]);
      const store = event.target.result.transaction(['FILES'], 'readonly').objectStore('FILES');
      globalThis.read = store.get(responseFixture.url);
      read.onsuccess = (event) => delivered.push(['get', event.target.result, event.isTrusted]);
    };
  `, context);
  assert.equal(context.__recovery.pendingIndexedDB, 1);
  await assert.rejects(vm.runInContext('__recoveryStep(16000)', context), /has not settled/);
  vm.runInContext('__nativeIDB.shift()()', context);
  assert.equal(JSON.stringify(context.delivered), '[["upgrade",true],["open","emscripten_filesystem"]]');
  assert.equal(context.__recovery.pendingIndexedDB, 1);
  assert.equal(context.__recovery.pendingIDBTransactions, 1);
  vm.runInContext('__nativeIDB.shift()()', context);
  assert.equal(context.read.result, undefined);
  assert.equal(JSON.stringify(context.delivered), '[["upgrade",true],["open","emscripten_filesystem"],["get",null,true]]');
  assert.equal(context.__recovery.pendingIndexedDB, 0);
  assert.equal(context.__recovery.pendingIDBTransactions, 0);
  assert.equal(context.__recovery.errors.length, 0);
  assert.equal(context.__recovery.events.filter((event) => event.kind === 'indexeddb-request-event').length, 3);
  await vm.runInContext('__recoveryStep(32000)', context);
});
test('native IDB draining rejects unsupported operations and nonempty cache without rewriting the result', () => {
  const context = fixtureRuntime({ cache: 'native-drained' });
  assert.throws(() => vm.runInContext("indexedDB.open('other',1)", context), /database contract/);
  assert.throws(() => vm.runInContext(`
    new IDBDatabase('emscripten_filesystem',1).transaction(['FILES'],'readwrite')
  `, context), /transaction contract/);
  assert.throws(() => vm.runInContext(`
    new IDBDatabase('emscripten_filesystem',1).transaction(['FILES'],'readonly').objectStore('FILES').put('x')
  `, context), /operation put/);
  vm.runInContext(`
    globalThis.__cacheValue = new ArrayBuffer(3);
    globalThis.read = new IDBDatabase('emscripten_filesystem',1).transaction(['FILES'],'readonly').objectStore('FILES').get('x');
    __nativeIDB.shift()();
  `, context);
  assert.equal(context.read.result.byteLength, 3);
  assert.equal(context.__recovery.errors.at(-1), 'Native IndexedDB fixture escaped the fresh empty-cache contract');
});
test('declared failure gates native callbacks, keeps exact result, and never supplies success', async () => {
  const context = fixtureRuntime();
  vm.runInContext(`
    globalThis.delivered = [];
    globalThis.request = new XMLHttpRequest();
    request.open(failure.method, failure.url, true);
    request.onreadystatechange = () => delivered.push(['ready', request.readyState, request.status]);
    request.onerror = () => delivered.push(['error', request.readyState, request.status]);
    request.onload = () => delivered.push(['load', request.status]);
    request.send(null);
  `, context);
  assert.equal(context.__recovery.pendingNetwork, 1);
  await assert.rejects(vm.runInContext('__recoveryStep(16000)', context), /has not settled/);
  vm.runInContext('__nativeFailures.shift()()', context);
  assert.equal(context.delivered.length, 0);
  assert.equal(context.__recovery.pendingNetwork, 0);
  await vm.runInContext('__recoveryStep(16000)', context);
  assert.equal(JSON.stringify(context.delivered), '[["ready",4,0],["error",4,0]]');
  assert.equal(context.__recovery.network[0].responseBytes, 0);
  assert.equal(context.__recovery.errors.length, 0);
  assert.equal(context.__recovery.events.some((event) => event.kind === 'xhr-deliver' && event.value.type === 'load'), false);
});

test('failure fixture rejects request bodies and redacts sensitive storage values', () => {
  const context = fixtureRuntime();
  assert.throws(() => vm.runInContext(`
    globalThis.request = new XMLHttpRequest();
    request.open(failure.method, failure.url, true);
    request.send('unexpected');
  `, context), /no request body/);
  vm.runInContext(`
    localStorage.setItem('oauth2_token_DO_NOT_SHARE', 'private-value');
    localStorage.getItem('oauth2_token_DO_NOT_SHARE');
    localStorage.setItem('florrio_lang', 'en-US');
  `, context);
  assert.equal(JSON.stringify(context.__recovery.storage), JSON.stringify([
    { frame: 0, operation: 'set', key: 'oauth2_token_DO_NOT_SHARE', value: { redacted: true, length: 13 } },
    { frame: 0, operation: 'get', key: 'oauth2_token_DO_NOT_SHARE', value: { redacted: true, length: 13 } },
    { frame: 0, operation: 'set', key: 'florrio_lang', value: 'en-US' },
  ]));
});

test('derived discovery is labelled parser-domain input and gates actual native success callbacks', async () => {
  const fixture = discoveryDerivedFixture(52619);
  assert(Object.isFrozen(fixture));
  assert.equal(fixture.socketUrl, 'ws://127.0.0.1:52619/:443');
  assert.equal(JSON.parse(fixture.body).servers.us.ipv4, '127.0.0.1:52619/');
  assert.match(fixture.domain, /not a production IPv4/);
  assert.equal(discoveryDerivedFixture(52619, 'initialize-derived').serverMessages[0].commandHex, '015a00');
  assert.equal(discoveryDerivedFixture(52619, 'profile-initialize-derived').serverMessages[1].commandHex, '0248020c00');
  assert.throws(() => discoveryDerivedFixture(52619, 'unknown'), /Unknown derived/);
  assert.throws(() => discoveryDerivedFixture(443), /Invalid loopback/);
  const context = fixtureRuntime({ network: 'derived-discovery', responseFixture: fixture });
  vm.runInContext(`
    globalThis.delivered = [];
    globalThis.request = new XMLHttpRequest();
    request.open(responseFixture.method, responseFixture.url, true);
    request.onload = () => delivered.push([request.status, request.response.byteLength]);
    request.send(null);
    __nativeFailures.shift()();
  `, context);
  assert.equal(context.delivered.length, 0);
  await vm.runInContext('__recoveryStep(16000)', context);
  assert.equal(JSON.stringify(context.delivered), JSON.stringify([[200, fixture.responseBytes]]));
  assert.equal(context.__recovery.errors.length, 0);
  assert.equal(context.__recovery.pendingNetworkDeliveries, 0);
});

test('native WebSocket open and terminal failure retain distinct evidence', async () => {
  const fixture = discoveryDerivedFixture(52619);
  for (const type of ['open', 'error', 'close']) {
    const context = fixtureRuntime({ network: 'derived-discovery', responseFixture: fixture });
    vm.runInContext(`
      globalThis.socket = new WebSocket(responseFixture.socketUrl);
      globalThis.delivered = [];
      socket.on${type} = (event) => delivered.push(event.type);
      globalThis.event = new Event('${type}');
      event.isTrusted = true;
      socket.dispatchEvent(event);
    `, context);
    assert.equal(context.__recovery.pendingSocketOpen, 0);
    assert.equal(context.__recovery.sockets[0].settled, true);
    assert.equal(context.__recovery.sockets[0].opened, type === 'open');
    assert.equal(context.delivered.length, 0);
    await vm.runInContext('__recoveryStep(16000)', context);
    assert.equal(JSON.stringify(context.delivered), JSON.stringify([type]));
  }
});

function settingsChainSample() {
  const fixture = BROWSER_SCENARIOS['settings-adjacent-reopen'];
  const networkFixture = discoveryDerivedFixture(52619, 'profile-initialize-derived');
  const settingsBytes = Array(61).fill(0);
  settingsBytes[0] = settingsBytes[22] = settingsBytes[60] = 1;
  const updates = [
    [48, 3, 11, 10, 1, 'frame-55', 28], [68, 4, 11, 10, 0, 'frame-75', 28],
    [88, 5, 3, 2, 0, 'frame-95', 0], [108, 6, 3, 2, 1, 'frame-115', 0],
    [128, 7, 8, 9, 0, 'frame-135', 22], [148, 8, 8, 9, 1, 'frame-155', 22],
  ];
  const alphaBits = new Map([[40, 1064583435], [55, 1065348689], [75, 1065353212],
    [190, 1040399698], [205, 1064596081], [225, 1065352412]]);
  const captures = fixture.captures.map((frame) => {
    const change = updates.find((row) => row[5] === `frame-${frame}`);
    if (change) settingsBytes[change[6]] = change[4];
    return { tag: `frame-${frame}`, native: { accountData: 1, profileReady: 1, settingsInitialized: 1,
      mainPanel: frame === 190 ? 0 : 1, settingsAlphaBits: alphaBits.get(frame) ?? 1065353215,
      settingsBytes: [...settingsBytes] } };
  });
  return {
    report: { scenario: 'settings-adjacent-reopen', frames: 230, fixture, networkFixture,
      socketUpgrades: [{ accepted: true, url: '/:443' }], socketMessages: [{ hex: '30' }],
      serverMessages: networkFixture.serverMessages.map((row) => ({ ...row, url: networkFixture.socketUrl })), captures },
    observation: { state: { events: ['open', 'message', 'message'].map((type) => ({
      kind: 'websocket-deliver', value: { type, trusted: true },
    })), commands: ['original'], labels: [{ frame: 205, text: 'Hide other petals' }],
    input: fixture.actions.map((action) => ({
      frame: action.frame, trusted: true, x: action.x, y: action.y, key: action.key,
      type: { move: 'mousemove', down: 'mousedown', up: 'mouseup', 'key-down': 'keydown', 'key-up': 'keyup' }[action.kind],
    })) } },
    decoded: { frames: updates.map(([frame, sequence, field, encodedTag, value]) => ({
      frame, records: [{ sequence, command: 43, name: 'settings', hex: `${sequence}2b`,
        fields: [{ field, encodedTag, hex: value.toString(16).padStart(2, '0') }] }],
    })) },
  };
}

test('settings evidence rejects wrong row, repeated send, trust, native state and blank-interval mutations', () => {
  const original = settingsChainSample();
  assert.equal(verifySettingsChain(original.report, original.observation, original.decoded).changes.length, 6);
  const mutations = [
    (value) => { value.decoded.frames[0].records[0].fields[0].field = 3; },
    (value) => { value.decoded.frames.push({ frame: 166, records: [{
      sequence: 9, command: 43, name: 'settings', hex: '092b', fields: [{ field: 11, encodedTag: 10, hex: '01' }],
    }] }); },
    (value) => { value.observation.state.input[0].trusted = false; },
    (value) => { value.observation.state.events[0].value.trusted = false; },
    (value) => { value.report.captures[0].native.accountData = 0; },
    (value) => { delete value.report.captures[0].native.settingsAlphaBits; },
    (value) => { value.report.captures[0].native.settingsAlphaBits = 0x7fc00000; },
    (value) => { value.report.captures.find((capture) => capture.tag === 'frame-190').native.mainPanel = 1; },
    (value) => { value.report.captures.find((capture) => capture.tag === 'frame-205').native.mainPanel = 0; },
    (value) => { value.report.captures.find((capture) => capture.tag === 'frame-205').native.settingsAlphaBits = 0; },
    (value) => { value.report.captures.push(value.report.captures[0]); },
    (value) => { value.report.captures.find((capture) => capture.tag === 'frame-175').native.settingsBytes[28] = 1; },
    (value) => { value.decoded.frames[0].frame = 49; },
    (value) => { value.decoded.frames.push({ frame: 162, records: [{
      ...value.decoded.frames[0].records[0], hex: 'changed',
    }] }); },
  ];
  for (const mutate of mutations) {
    const value = settingsChainSample();
    mutate(value);
    assert.throws(() => verifySettingsChain(value.report, value.observation, value.decoded));
  }
});

test('browser transport decoding reuses the established codec and checks server receive parity', () => {
  const report = { build: BUILD, socketMessages: [{ kind: 'binary', hex: '30' }] };
  const state = { events: [{ kind: 'websocket-send', frame: 1, value: { hex: '30' } }] };
  assert.deepEqual(decodeBrowserMessages(report, state).frames, [{ frame: 1, logicalHex: '30', records: [] }]);
  assert.throws(() => decodeBrowserMessages(report, { events: [] }), /count mismatch/);
  assert.throws(() => decodeBrowserMessages(report, {
    events: [{ kind: 'websocket-send', frame: 1, value: { hex: '31' } }],
  }), /bytes mismatch/);
});

function sample() {
  const report = {
    schema: 'probe', build: 'build', originalSha256: 'original', jsSha256: 'js', role: 'original',
    browserVersion: 'version', browserExecutableSha256: 'browser', hostSha256: 'host',
    instrumentationSha256: 'instrumentation', driverSha256: 'driver', environment: { dpr: 1 },
    frames: 1, scenario: 'test', fixture: { actions: [] }, fixtureSha256: 'fixture', networkFixture: null,
    requests: [], steps: [1], captures: [], canvas: { width: 1, height: 1 },
  };
  return { report, observation: { state: { input: [{ x: 45, trusted: true }], commands: ['aa'] } },
    pixels: Buffer.from([1, 2, 3, 255]), capturePixels: {} };
}

test('browser O/O comparator detects input, order, native command, missing, extra and one-channel mutations', () => {
  const expected = sample();
  assert(compareBrowserSamples(expected, sample()).passed);
  const mutations = [
    (value) => { value.observation.state.input[0].x = 46; },
    (value) => { value.observation.state.input[0].trusted = false; },
    (value) => { value.observation.state.commands[0] = 'ab'; },
    (value) => { value.observation.state.commands.push('aa'); },
    (value) => { value.observation.state.commands.pop(); },
    (value) => { value.report.requests.push({ method: 'GET', url: 'unexpected' }); },
    (value) => { value.report.socketMessages = [{ hex: '00' }]; },
    (value) => { value.report.serverMessages = [{ hex: '00' }]; },
    (value) => { value.report.socketUpgrades = [{ accepted: false }]; },
    (value) => { value.report.networkDiagnostics = [{ event: 'unexpected' }]; },
    (value) => { value.report.steps[0] = 2; },
    (value) => { value.pixels[2] = 4; },
  ];
  for (const mutate of mutations) {
    const observed = sample();
    mutate(observed);
    assert.equal(compareBrowserSamples(expected, observed).passed, false);
  }
  const wrongIdentity = sample();
  wrongIdentity.report.driverSha256 = 'different';
  assert.throws(() => compareBrowserSamples(expected, wrongIdentity), /identity changed/);
});

test('browser baseline rejects fewer than three or duplicate original runs before reading artifacts', async () => {
  await assert.rejects(calibrateBrowser({ samples: ['a', 'b'], out: '/no-output' }), /three fresh runs/);
  await assert.rejects(calibrateBrowser({ samples: ['a', 'b', 'a'], out: '/no-output' }), /Duplicate original run/);
});
