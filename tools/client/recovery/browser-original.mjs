import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { createServer } from 'node:http';
import { chromium } from 'playwright-core';
import { WebSocketServer } from 'ws';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256, canonical } from './fixture.mjs';
import { newOutput, options, writeJson, fail } from './replay-cli.mjs';

const directory = path.dirname(fileURLToPath(import.meta.url));
const root = path.resolve(directory, '../../..');
const browserScenarios = {
  'cold-start': { actions: [], captures: [] },
  'login-guest': {
    actions: [
      { frame: 5, kind: 'move', x: 640, y: 315 },
      { frame: 6, kind: 'down', button: 'left' },
      { frame: 7, kind: 'up', button: 'left' },
      { frame: 30, kind: 'move', x: 27, y: 27 },
      { frame: 31, kind: 'down', button: 'left' },
      { frame: 32, kind: 'up', button: 'left' },
      { frame: 60, kind: 'key-down', key: 'Escape' },
      { frame: 61, kind: 'key-up', key: 'Escape' },
    ],
    captures: [4, 15, 40, 80],
  },
  'settings-adjacent': {
    actions: [
      { frame: 5, kind: 'move', x: 640, y: 315 },
      { frame: 6, kind: 'down', button: 'left' },
      { frame: 7, kind: 'up', button: 'left' },
      { frame: 30, kind: 'move', x: 27, y: 27 },
      { frame: 31, kind: 'down', button: 'left' },
      { frame: 32, kind: 'up', button: 'left' },
      { frame: 45, kind: 'move', x: 45, y: 279 },
      { frame: 46, kind: 'down', button: 'left' },
      { frame: 47, kind: 'up', button: 'left' },
      { frame: 65, kind: 'move', x: 45, y: 279 },
      { frame: 66, kind: 'down', button: 'left' },
      { frame: 67, kind: 'up', button: 'left' },
      { frame: 85, kind: 'move', x: 45, y: 310 },
      { frame: 86, kind: 'down', button: 'left' },
      { frame: 87, kind: 'up', button: 'left' },
      { frame: 105, kind: 'move', x: 45, y: 247 },
      { frame: 106, kind: 'down', button: 'left' },
      { frame: 107, kind: 'up', button: 'left' },
      { frame: 125, kind: 'move', x: 45, y: 294 },
      { frame: 126, kind: 'down', button: 'left' },
      { frame: 127, kind: 'up', button: 'left' },
    ],
    captures: [40, 55, 75, 95, 115, 135],
  },
  'settings-graphics': {
    actions: [
      { frame: 5, kind: 'move', x: 640, y: 315 },
      { frame: 6, kind: 'down', button: 'left' },
      { frame: 7, kind: 'up', button: 'left' },
      { frame: 30, kind: 'move', x: 27, y: 27 },
      { frame: 31, kind: 'down', button: 'left' },
      { frame: 32, kind: 'up', button: 'left' },
      { frame: 45, kind: 'move', x: 134, y: 101 },
      { frame: 46, kind: 'down', button: 'left' },
      { frame: 47, kind: 'up', button: 'left' },
      { frame: 60, kind: 'move', x: 191, y: 138 },
      { frame: 61, kind: 'down', button: 'left' },
      { frame: 62, kind: 'up', button: 'left' },
    ],
    captures: [40, 55, 70],
  },
  'settings-local': {
    actions: [
      { frame: 5, kind: 'move', x: 640, y: 315 },
      { frame: 6, kind: 'down', button: 'left' },
      { frame: 7, kind: 'up', button: 'left' },
      { frame: 30, kind: 'move', x: 27, y: 27 },
      { frame: 31, kind: 'down', button: 'left' },
      { frame: 32, kind: 'up', button: 'left' },
      { frame: 45, kind: 'move', x: 134, y: 101 },
      { frame: 46, kind: 'down', button: 'left' },
      { frame: 47, kind: 'up', button: 'left' },
      { frame: 60, kind: 'move', x: 191, y: 138 },
      { frame: 61, kind: 'down', button: 'left' },
      { frame: 62, kind: 'up', button: 'left' },
      { frame: 75, kind: 'move', x: 130, y: 154 },
      { frame: 76, kind: 'down', button: 'left' },
      { frame: 77, kind: 'up', button: 'left' },
      { frame: 95, kind: 'move', x: 191, y: 138 },
      { frame: 96, kind: 'down', button: 'left' },
      { frame: 97, kind: 'up', button: 'left' },
      { frame: 105, kind: 'move', x: 130, y: 181 },
      { frame: 106, kind: 'down', button: 'left' },
      { frame: 107, kind: 'up', button: 'left' },
      { frame: 125, kind: 'move', x: 20, y: 138 },
      { frame: 126, kind: 'down', button: 'left' },
      { frame: 127, kind: 'up', button: 'left' },
    ],
    captures: [40, 55, 70, 85, 110, 135],
  },
};
browserScenarios['settings-adjacent-reopen'] = {
  actions: [
    ...browserScenarios['settings-adjacent'].actions.filter((action) => action.frame < 105),
    { frame: 105, kind: 'move', x: 45, y: 310 },
    { frame: 106, kind: 'down', button: 'left' },
    { frame: 107, kind: 'up', button: 'left' },
    { frame: 125, kind: 'move', x: 45, y: 247 },
    { frame: 126, kind: 'down', button: 'left' },
    { frame: 127, kind: 'up', button: 'left' },
    { frame: 145, kind: 'move', x: 45, y: 247 },
    { frame: 146, kind: 'down', button: 'left' },
    { frame: 147, kind: 'up', button: 'left' },
    { frame: 165, kind: 'move', x: 45, y: 294 },
    { frame: 166, kind: 'down', button: 'left' },
    { frame: 167, kind: 'up', button: 'left' },
    { frame: 185, kind: 'key-down', key: 'Escape' },
    { frame: 186, kind: 'key-up', key: 'Escape' },
    { frame: 195, kind: 'move', x: 27, y: 27 },
    { frame: 196, kind: 'down', button: 'left' },
    { frame: 197, kind: 'up', button: 'left' },
    { frame: 215, kind: 'move', x: 45, y: 279 },
    { frame: 216, kind: 'down', button: 'left' },
    { frame: 217, kind: 'move', x: 20, y: 400 },
    { frame: 218, kind: 'up', button: 'left' },
  ],
  captures: [40, 55, 75, 95, 115, 135, 155, 175, 190, 205, 225],
};
// Natural offline-Guest toolbar observations. Only group-zero actions visible
// with missing native profile are included, at their original click centers.
for (const [name, x] of [
  ['account', 52], ['changelog', 85], ['discord', 118],
]) {
  browserScenarios[`inspect-${name}`] = {
    actions: [
      { frame: 5, kind: 'move', x: 640, y: 315 },
      { frame: 6, kind: 'down', button: 'left' },
      { frame: 7, kind: 'up', button: 'left' },
      { frame: 35, kind: 'move', x, y: 27 },
      { frame: 36, kind: 'down', button: 'left' },
      { frame: 37, kind: 'up', button: 'left' },
    ],
    captures: name === 'changelog' ? [30, 50, 75] : [30, 50, 75, 110],
  };
}
export const BROWSER_SCENARIOS = Object.freeze(browserScenarios);
for (const fixture of Object.values(BROWSER_SCENARIOS)) {
  for (const action of fixture.actions) Object.freeze(action);
  Object.freeze(fixture.actions);
  Object.freeze(fixture.captures);
  Object.freeze(fixture);
}
export const ORIGINAL_BROWSER_DEVICES = Object.freeze({
  desktop: Object.freeze({
    viewport: Object.freeze({ width: 1280, height: 720 }),
    deviceScaleFactor: 1,
  }),
  'desktop-dpr2': Object.freeze({
    viewport: Object.freeze({ width: 1280, height: 720 }),
    deviceScaleFactor: 2,
  }),
  phone: Object.freeze({
    viewport: Object.freeze({ width: 390, height: 844 }),
    deviceScaleFactor: 3,
    isMobile: true,
    hasTouch: true,
    userAgent: 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) Mobile',
  }),
});
export const DISCOVERY_FAILURE = Object.freeze({
  schema: 'florr.client-discovery-failure/1',
  url: 'https://api.n.m28.io/endpoint/florrio-map-0-green/findEach/',
  method: 'GET', responseStatus: 0, responseBytes: 0, delayUs: 16000,
  source: 'Native Chromium blockedbyclient failure, never a successful discovery response.',
});
export const CACHE_UNAVAILABLE = Object.freeze({
  schema: 'florr.client-browser-cache-capability/1', indexedDB: 'unavailable',
  source: 'Explicit external host-capability fixture; IndexedDB and vendor aliases are absent. Original fallback behavior remains unchanged.',
  domain: 'Cache-unavailable browser environment, not the native IndexedDB environment.',
});
export const CACHE_NATIVE_DRAINED = Object.freeze({
  schema: 'florr.client-browser-cache-capability/1', indexedDB: 'native-drained',
  source: 'Native IndexedDB requests and transactions are observed without replacing results or callbacks. The controller holds logical input/frame boundaries until native work settles.',
  domain: 'Fresh native emscripten_filesystem version1 FILES cache; open, readonly get and their native upgrade/request/transaction events only.',
});
export function discoveryDerivedFixture(port, serverInput = 'none') {
  assert(Number.isSafeInteger(port) && port >= 1024 && port <= 65535, 'Invalid loopback fixture port');
  assert(['none', 'initialize-derived', 'profile-initialize-derived'].includes(serverInput), 'Unknown derived server input');
  const endpoint = `127.0.0.1:${port}/`;
  const body = JSON.stringify({ servers: { us: { id: 'recovery', ipv4: endpoint } } });
  return Object.freeze({
    schema: 'florr.client-discovery-derived/1',
    url: DISCOVERY_FAILURE.url, method: 'GET', responseStatus: 200,
    responseBytes: Buffer.byteLength(body), body, delayUs: 16000,
    source: 'Synthetic external input derived from this build f3453 JSON parser contract; not a production recording or project-server output.',
    sourceWasmSha256: ORIGINAL_SHA,
    sourceWatSha256: '0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5',
    sourceContract: 'f3453: object root, object servers, object region, string id, string ipv4, optional string ipv6.',
    domain: 'One ASCII us-region record; ipv4 is deliberately an endpoint-string parser-domain fixture, not a production IPv4 sample. No assumption about later profile acceptance.',
    socketUrl: `ws://${endpoint}:443`,
    socketSource: 'Original appends :443 to the supplied endpoint string without driver URL rewriting.',
    socketTransport: 'Native Chromium WebSocket to an exclusively owned dynamically assigned loopback fixture port.',
    serverInput,
    serverMessages: Object.freeze(serverInput !== 'none' ? [Object.freeze({
      commandHex: '015a00', logicalHex: '050068d9ba', wireHex: '450406fc2f',
      source: 'Synthetic sequence1 command90 empty blob, derived from original f2418 command90 to f969/f1281 default-object path. Encoded with existing tools/recording/protocol.py Codec for interoperability only.',
      domain: 'Original parser minimal empty initialization blob acceptance; not a production session fixture.',
    }), ...(serverInput === 'profile-initialize-derived' ? [Object.freeze({
      commandHex: '0248020c00', logicalHex: '05006bcbb8c30d', wireHex: '45f85e81433b38',
      source: 'Synthetic sequence2 command72 version12 NUL-name blob, derived from original f2418 command72 to f2545; isolated original f2545 consumes 0c00 and sets accountData. Encoded with existing tools/recording/protocol.py Codec for interoperability only.',
      domain: 'Original parser minimal version12 profile acceptance; all absent fields use native fallback paths, not a production profile.',
    })] : [])] : []),
  });
}
export const ORIGINAL_HOST_HTML = `<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><link rel="icon" href="data:,">
<style>
@font-face{font-family:Game;src:url('/Ubuntu-B.ttf');font-weight:700}
html,body{margin:0;width:100%;height:100%;overflow:hidden}
canvas{position:fixed;inset:0;width:100%;height:100%}
#canvas[data-fake-landscape="true"],#textInputContainer[data-fake-landscape="true"]{width:100dvh;height:100dvw;transform:translate(100dvw,0) rotate(90deg);transform-origin:left top}
#textInputContainer{position:fixed;inset:0;pointer-events:none}
.textInput{pointer-events:auto;background:transparent;border:0;outline:0}
#loading,#unsupported,#errorDialog{display:none}
</style></head><body><canvas id="canvas" width="1280" height="720"></canvas>
<div id="textInputContainer"></div><div id="loading"></div><div id="unsupported"></div><div id="errorDialog"></div>
<script>
window.Module={canvas:document.getElementById('canvas'),onRuntimeInitialized(){window.__recovery.runtimeInitialized=true;}};
document.fonts.load('700 16px Game').then(()=>{const script=document.createElement('script');script.src='/client.js';document.body.appendChild(script);});
</script></body></html>`;

export function instrumentedHostHtml() {
  // Keep instrumentation in the host document for a BrowserSkill fallback.
  return ORIGINAL_HOST_HTML.replace(
    '<script>\nwindow.Module=',
    `<script>(${installBrowserFixture.toString()})();\nwindow.Module=`,
  );
}

export function installBrowserFixture({ network = 'blocked', failure = null, responseFixture = failure,
  cache = 'native' } = {}) {
  const NativeWebSocket = window.WebSocket;
  const state = window.__recovery = {
    frame: 0, nowUs: 0, runtimeInitialized: false, events: [], commands: [], labels: [],
    errors: [], sockets: [], entropyReads: [], input: [], canvasSurfaces: 0,
    pendingTimers: 0, pendingRaf: 0, overflow: false, hostReferences: [], storage: [],
    network: [], pendingNetwork: 0, pendingNetworkDeliveries: 0, pendingSocketOpen: 0, pendingSocketMessages: 0,
    indexedDB: [], pendingIndexedDB: 0, pendingIDBTransactions: 0,
  };
  let ordinal = 0;
  let handle = 0;
  let random = 0x52618cae;
  const raf = new Map();
  const timers = new Map();
  const networkEvents = [];
  const references = new Map();
  const record = (kind, value) => {
    if (state.events.length >= 200000) { state.overflow = true; throw new Error('Browser observation overflow'); }
    state.events.push({ ordinal: ++ordinal, frame: state.frame, timeUs: state.nowUs, kind, value });
  };
  const typed = (value) => {
    if (typeof value === 'bigint') return { i64: value.toString() };
    if (typeof value === 'number') {
      const bytes = new Uint8Array(8);
      new DataView(bytes.buffer).setFloat64(0, value, true);
      return { f64le: Array.from(bytes, (byte) => byte.toString(16).padStart(2, '0')).join('') };
    }
    if (value === undefined) return { void: true };
    if (value !== null && ['function', 'object', 'symbol'].includes(typeof value)) {
      if (!references.has(value)) {
        const identity = { id: references.size + 1, type: typeof value };
        references.set(value, identity);
        state.hostReferences.push(identity);
      }
      return { hostReference: references.get(value).id };
    }
    return value;
  };
  if (cache === 'unavailable') {
    for (const name of ['indexedDB', 'mozIndexedDB', 'webkitIndexedDB', 'msIndexedDB']) {
      Object.defineProperty(window, name, { configurable: true, get() {
        record('host-capability-read', { name, available: false });
        return undefined;
      } });
    }
    record('host-capability-fixture', { indexedDB: 'unavailable' });
  }
  if (cache === 'native-drained') {
    const transactions = new WeakMap();
    const requests = new WeakSet();
    const nativeOpen = IDBFactory.prototype.open;
    const nativeTransaction = IDBDatabase.prototype.transaction;
    const nativeGet = IDBObjectStore.prototype.get;
    const unsupported = (message) => {
      state.errors.push(message);
      throw new Error(message);
    };
    const transaction = (value, origin) => {
      if (!value || transactions.has(value)) return transactions.get(value);
      const entry = { id: state.indexedDB.filter((item) => item.kind === 'transaction').length + 1,
        kind: 'transaction', origin, mode: value.mode, stores: Array.from(value.objectStoreNames), settled: false };
      if (!['readonly', 'versionchange'].includes(entry.mode) ||
          entry.stores.some((name) => name !== 'FILES')) {
        unsupported('Unsupported native IndexedDB transaction contract');
      }
      transactions.set(value, entry);
      state.indexedDB.push(entry);
      ++state.pendingIDBTransactions;
      record('indexeddb-transaction', { ...entry });
      for (const type of ['complete', 'abort', 'error']) {
        value.addEventListener(type, (event) => {
          if (event.target !== value) return;
          record('indexeddb-transaction-event', { id: entry.id, type, trusted: event.isTrusted,
            error: value.error?.name ?? null });
          if (type !== 'error' && !entry.settled) {
            entry.settled = true;
            --state.pendingIDBTransactions;
          }
        });
      }
      return entry;
    };
    const request = (value, operation, args) => {
      if (requests.has(value)) unsupported('Duplicate native IndexedDB request');
      requests.add(value);
      const entry = { id: state.indexedDB.filter((item) => item.kind === 'request').length + 1,
        kind: 'request', operation, args, settled: false };
      state.indexedDB.push(entry);
      ++state.pendingIndexedDB;
      record('indexeddb-request', { ...entry });
      for (const type of ['upgradeneeded', 'blocked', 'success', 'error']) {
        value.addEventListener(type, (event) => {
          if (type === 'upgradeneeded') transaction(value.transaction, 'open-upgrade');
          const result = type === 'success' ? operation === 'open' ?
            { database: value.result.name, version: value.result.version,
              stores: Array.from(value.result.objectStoreNames) } :
            value.result === undefined ? { void: true } :
              { unsupportedType: Object.prototype.toString.call(value.result) } : null;
          record('indexeddb-request-event', { id: entry.id, operation, type, trusted: event.isTrusted,
            result, error: type === 'error' ? value.error?.name ?? null : null,
            oldVersion: event.oldVersion ?? null, newVersion: event.newVersion ?? null });
          if (type === 'blocked' || (operation === 'get' && type === 'success' && value.result !== undefined)) {
            state.errors.push('Native IndexedDB fixture escaped the fresh empty-cache contract');
          }
          if ((type === 'success' || type === 'error') && !entry.settled) {
            entry.settled = true;
            --state.pendingIndexedDB;
          }
        });
      }
      return value;
    };
    IDBFactory.prototype.open = function (name, version) {
      if (String(name) !== 'emscripten_filesystem' || version !== 1) {
        unsupported('Unsupported native IndexedDB database contract');
      }
      return request(nativeOpen.call(this, name, version), 'open', { name, version });
    };
    IDBDatabase.prototype.transaction = function (stores, mode, options) {
      const value = options === undefined ? nativeTransaction.call(this, stores, mode) :
        nativeTransaction.call(this, stores, mode, options);
      transaction(value, 'database.transaction');
      return value;
    };
    IDBObjectStore.prototype.get = function (key) {
      if (this.name !== 'FILES' || typeof key !== 'string') {
        unsupported('Unsupported native IndexedDB read contract');
      }
      transaction(this.transaction, 'objectStore.get');
      return request(nativeGet.call(this, key), 'get', { store: this.name, key });
    };
    for (const name of ['add', 'put', 'delete', 'clear', 'getAll', 'getAllKeys', 'getKey',
      'count', 'openCursor', 'openKeyCursor']) {
      if (typeof IDBObjectStore.prototype[name] !== 'function') continue;
      IDBObjectStore.prototype[name] = function () {
        unsupported(`Unsupported native IndexedDB operation ${name}`);
      };
    }
    record('host-capability-fixture', { indexedDB: 'native-drained' });
  }
  const nativeStorage = window.localStorage;
  const storageValue = (key, value) => value === null || value === undefined ? null :
    /oauth|token|credential|password|cached_account|player.?id/i.test(String(key)) ?
      { redacted: true, length: String(value).length } : String(value);
  const storage = new Proxy(nativeStorage, {
    get(target, property) {
      if (property === 'getItem') return (key) => {
        const value = target.getItem(key);
        state.storage.push({ frame: state.frame, operation: 'get', key: String(key), value: storageValue(key, value) });
        return value;
      };
      if (property === 'setItem') return (key, value) => {
        state.storage.push({ frame: state.frame, operation: 'set', key: String(key), value: storageValue(key, value) });
        return target.setItem(key, value);
      };
      if (property === 'removeItem') return (key) => {
        state.storage.push({ frame: state.frame, operation: 'remove', key: String(key) });
        return target.removeItem(key);
      };
      if (property === 'clear') return () => {
        state.storage.push({ frame: state.frame, operation: 'clear' });
        return target.clear();
      };
      const value = Reflect.get(target, property, target);
      if (typeof property === 'string' && typeof value !== 'function') {
        state.storage.push({ frame: state.frame, operation: 'get', key: property, value: storageValue(property, value) });
      }
      return typeof value === 'function' ? value.bind(target) : value;
    },
    set(target, property, value) {
      state.storage.push({ frame: state.frame, operation: 'set', key: String(property), value: storageValue(property, value) });
      return Reflect.set(target, property, value, target);
    },
    deleteProperty(target, property) {
      state.storage.push({ frame: state.frame, operation: 'remove', key: String(property) });
      return Reflect.deleteProperty(target, property);
    },
  });
  Object.defineProperty(window, 'localStorage', { configurable: true, get: () => storage });
  const wallOrigin = Date.UTC(2026, 11, 26, 0, 0, 0);
  const NativeDate = Date;
  const FixtureDate = new Proxy(NativeDate, {
    construct(Target, args) { return new Target(...(args.length ? args : [wallOrigin + state.nowUs / 1000])); },
    apply() { return new NativeDate(wallOrigin + state.nowUs / 1000).toString(); },
  });
  FixtureDate.now = () => wallOrigin + state.nowUs / 1000;
  window.Date = FixtureDate;
  Object.defineProperty(performance, 'now', { value: () => state.nowUs / 1000 });
  Object.defineProperty(Event.prototype, 'timeStamp', { configurable: true, get: () => state.nowUs / 1000 });
  if (['controlled-failure', 'derived-discovery'].includes(network)) {
    const NativeXHR = window.XMLHttpRequest;
    const getters = Object.fromEntries(['readyState', 'status', 'statusText', 'response', 'responseURL']
      .map((name) => [name, Object.getOwnPropertyDescriptor(NativeXHR.prototype, name).get]));
    window.XMLHttpRequest = class ControlledXHR extends NativeXHR {
      constructor() {
        super();
        const xhr = this;
        let declared = false;
        let sent = false;
        let delivery = null;
        let entry = null;
        const handlers = new Map();
        for (const [name, getter] of Object.entries(getters)) {
          Object.defineProperty(xhr, name, { get: () => delivery ? delivery[name] : getter.call(xhr) });
        }
        for (const type of ['readystatechange', 'loadstart', 'progress', 'load', 'error', 'abort', 'timeout', 'loadend']) {
          Object.defineProperty(xhr, `on${type}`, {
            configurable: true, get: () => handlers.get(type) ?? null,
            set: (callback) => handlers.set(type, callback),
          });
          xhr.addEventListener(type, (event) => {
            if (!declared) return;
            const snapshot = Object.fromEntries(Object.entries(getters).map(([name, getter]) => [name, getter.call(xhr)]));
            const responseBytes = snapshot.response instanceof ArrayBuffer ? snapshot.response.byteLength :
              typeof snapshot.response === 'string' ? new TextEncoder().encode(snapshot.response).length : 0;
            const value = { type, readyState: snapshot.readyState, status: snapshot.status,
              statusText: snapshot.statusText, responseBytes, responseURL: snapshot.responseURL,
              loaded: event.loaded ?? 0, total: event.total ?? 0, lengthComputable: event.lengthComputable ?? false };
            record('xhr-native-event', value);
            const deliver = () => {
              delivery = snapshot;
              record('xhr-deliver', value);
              try {
                const callback = handlers.get(type);
                if (typeof callback === 'function') callback.call(xhr, event);
              } finally {
                delivery = null;
              }
            };
            if (!sent) deliver();
            else {
              networkEvents.push({ due: entry.dueUs, deliver });
              state.pendingNetworkDeliveries = networkEvents.length;
            }
            if (type === 'loadend' && sent) {
              entry.settled = true;
              entry.status = snapshot.status;
              entry.responseBytes = responseBytes;
              --state.pendingNetwork;
              if (snapshot.status !== responseFixture.responseStatus || responseBytes !== responseFixture.responseBytes) {
                state.errors.push('Declared discovery fixture returned unexpected native result');
              }
            }
          });
        }
        const open = xhr.open;
        xhr.open = function (method, url, async = true, ...rest) {
          declared = String(method) === responseFixture.method && String(url) === responseFixture.url && async === true;
          return open.call(xhr, method, url, async, ...rest);
        };
        const send = xhr.send;
        xhr.send = function (body = null) {
          if (declared) {
            if (body !== null) throw new Error('Declared discovery GET must have no request body');
            entry = { id: state.network.length + 1, frame: state.frame, timeUs: state.nowUs,
              url: responseFixture.url, method: responseFixture.method, body: null,
              dueUs: state.nowUs + responseFixture.delayUs,
              settled: false, status: null, responseBytes: null };
            state.network.push(entry);
            record('xhr-send', { ...entry });
            ++state.pendingNetwork;
            sent = true;
          }
          return send.call(xhr, body);
        };
      }
    };
  }
  const entropy = () => {
    random ^= random << 13;
    random ^= random >>> 17;
    random ^= random << 5;
    return random >>> 0;
  };
  Math.random = () => {
    const result = entropy() / 4294967296;
    state.entropyReads.push({ kind: 'Math.random', value: typed(result) });
    return result;
  };
  try {
    Object.defineProperty(crypto, 'getRandomValues', { configurable: true, value: (array) => {
      const bytes = new Uint8Array(array.buffer, array.byteOffset, array.byteLength);
      for (let index = 0; index < bytes.length; ++index) bytes[index] = entropy() & 255;
      state.entropyReads.push({ kind: 'crypto.getRandomValues', bytes: Array.from(bytes) });
      return array;
    } });
  } catch {
    record('uncontrolled-entropy-api', { api: 'crypto.getRandomValues' });
  }
  window.requestAnimationFrame = (callback) => {
    const id = ++handle;
    raf.set(id, callback);
    record('raf-register', { id });
    return id;
  };
  window.cancelAnimationFrame = (id) => {
    record('raf-cancel', { id, existed: raf.delete(id) });
  };
  const timer = (callback, delay, args, interval) => {
    if (typeof callback !== 'function') throw new Error('String timers are not supported by the fixture');
    const id = ++handle;
    const durationUs = Math.max(0, Number(delay) || 0) * 1000;
    timers.set(id, { callback, args, due: state.nowUs + durationUs, interval, durationUs });
    record('timer-register', { id, durationUs: typed(durationUs), interval });
    return id;
  };
  window.setTimeout = (callback, delay, ...args) => timer(callback, delay, args, false);
  window.setInterval = (callback, delay, ...args) => timer(callback, delay, args, true);
  window.clearTimeout = window.clearInterval = (id) => {
    record('timer-cancel', { id, existed: timers.delete(id) });
  };
  window.__recoveryStep = async (timeUs) => {
    if (!Number.isSafeInteger(timeUs) || timeUs < state.nowUs) throw new Error('Invalid fixture time');
    state.nowUs = timeUs;
    if (state.pendingNetwork || state.pendingSocketOpen || state.pendingSocketMessages ||
        state.pendingIndexedDB || state.pendingIDBTransactions) {
      throw new Error('Native network request has not settled before logical step');
    }
    for (;;) {
      const index = networkEvents.findIndex((entry) => entry.due <= timeUs);
      if (index < 0) break;
      networkEvents.splice(index, 1)[0].deliver();
      state.pendingNetworkDeliveries = networkEvents.length;
    }
    let callbacks = 0;
    for (;;) {
      const due = [...timers.entries()].filter(([, entry]) => entry.due <= timeUs)
        .sort((left, right) => left[1].due - right[1].due || left[0] - right[0])[0];
      if (!due) break;
      if (++callbacks > 10000) throw new Error('Timer starvation');
      const [id, entry] = due;
      if (entry.interval) entry.due += Math.max(entry.durationUs, 1);
      else timers.delete(id);
      record('timer-fire', { id });
      entry.callback(...entry.args);
      await Promise.resolve();
    }
    const current = [...raf.entries()];
    raf.clear();
    for (const [id, callback] of current) {
      record('raf-fire', { id });
      callback(timeUs / 1000);
      await Promise.resolve();
    }
    ++state.frame;
    state.pendingTimers = timers.size;
    state.pendingRaf = raf.size;
    return { frame: state.frame, runtimeInitialized: state.runtimeInitialized,
      events: state.events.length, commands: state.commands.length };
  };
  const RejectedSocket = class FixtureSocket extends EventTarget {
    static CONNECTING = 0;
    static OPEN = 1;
    static CLOSING = 2;
    static CLOSED = 3;
    constructor(url, protocols) {
      super();
      this.url = String(url);
      this.readyState = 0;
      this.protocol = '';
      this.extensions = '';
      this.bufferedAmount = 0;
      this.binaryType = 'blob';
      this.id = state.sockets.length + 1;
      state.sockets.push({ id: this.id, url: this.url, protocols: protocols ?? null });
      record('undeclared-socket', { id: this.id, url: this.url, protocols: protocols ?? null });
      throw new Error(`Undeclared WebSocket ${this.url}`);
    }
  };
  window.WebSocket = RejectedSocket;
  if (network === 'derived-discovery') {
    const NativeSocket = NativeWebSocket;
    if (!NativeSocket) throw new Error('Native WebSocket fixture implementation was not preserved');
    window.WebSocket = class ControlledSocket extends NativeSocket {
      constructor(url, protocols) {
        if (String(url) !== responseFixture.socketUrl || protocols !== undefined) {
          record('undeclared-socket', { url: String(url), protocols: protocols ?? null });
          throw new Error(`Undeclared WebSocket ${url}`);
        }
        super(url);
        const socket = this;
        const entry = { id: state.sockets.length + 1, url: String(url), protocols: null, declared: true,
          frame: state.frame, timeUs: state.nowUs, dueUs: state.nowUs + 16000,
          settled: false, opened: false };
        const handlers = new Map();
        let expectedMessages = 0;
        ++state.pendingSocketOpen;
        state.sockets.push(entry);
        record('websocket-create', { ...entry });
        for (const type of ['open', 'message', 'close', 'error']) {
          Object.defineProperty(socket, `on${type}`, { configurable: true,
            get: () => handlers.get(type) ?? null, set: (callback) => handlers.set(type, callback) });
          socket.addEventListener(type, (event) => {
            const value = { id: entry.id, type, trusted: event.isTrusted,
              hex: type === 'message' && event.data instanceof ArrayBuffer ?
                Array.from(new Uint8Array(event.data), (byte) => byte.toString(16).padStart(2, '0')).join('') : null,
              code: event.code ?? null, reason: event.reason ?? null };
            record('websocket-native-event', value);
            if (type === 'open') entry.opened = true;
            if ((type === 'open' || type === 'error' || type === 'close') && !entry.settled) {
              entry.settled = true;
              --state.pendingSocketOpen;
            }
            if (type === 'message' && expectedMessages) {
              --expectedMessages;
              --state.pendingSocketMessages;
            }
            networkEvents.push({ due: type === 'open' ? entry.dueUs : state.nowUs + 16000, deliver() {
              record('websocket-deliver', value);
              const callback = handlers.get(type);
              if (typeof callback === 'function') callback.call(socket, event);
            } });
            state.pendingNetworkDeliveries = networkEvents.length;
          });
        }
        const send = socket.send;
        socket.send = function (bytes) {
          if (bytes?.[0] === 48 && !entry.helloSent) {
            entry.helloSent = true;
            expectedMessages = responseFixture.serverMessages.length;
            state.pendingSocketMessages += expectedMessages;
          }
          return send.call(socket, bytes);
        };
      }
      send(bytes) {
        const input = bytes instanceof ArrayBuffer ? new Uint8Array(bytes) :
          ArrayBuffer.isView(bytes) ? new Uint8Array(bytes.buffer, bytes.byteOffset, bytes.byteLength) : null;
        if (!input) throw new Error('Declared fixture only accepts binary WebSocket messages');
        record('websocket-send', { id: state.sockets.find((entry) => new URL(entry.url).href === this.url)?.id ?? null,
          hex: Array.from(input, (byte) => byte.toString(16).padStart(2, '0')).join('') });
        return super.send(bytes);
      }
    };
  }
  for (const name of ['mousedown', 'mouseup', 'mousemove', 'keydown', 'keyup', 'wheel', 'focus', 'blur']) {
    window.addEventListener(name, (event) => {
      const value = { type: event.type, target: event.target?.id ?? null, trusted: event.isTrusted,
        x: event.clientX ?? null, y: event.clientY ?? null, key: event.key ?? null, code: event.code ?? null,
        button: event.button ?? null, buttons: event.buttons ?? null, timeStamp: typed(event.timeStamp) };
      state.input.push({ frame: state.frame, timeUs: state.nowUs, ...value });
      record('browser-input', value);
    }, true);
  }
  window.addEventListener('error', (event) => state.errors.push(event.message));
  window.addEventListener('unhandledrejection', (event) => state.errors.push(String(event.reason)));
  const nativeFillText = CanvasRenderingContext2D.prototype.fillText;
  CanvasRenderingContext2D.prototype.fillText = function (text, ...args) {
    state.labels.push({ frame: state.frame, text: String(text), args: args.map(typed) });
    return nativeFillText.call(this, text, ...args);
  };
  const nativeInstantiate = WebAssembly.instantiate;
  const nativeStreaming = WebAssembly.instantiateStreaming;
  const inspect = (imports) => {
    const wrapped = {};
    for (const [namespace, entries] of Object.entries(imports)) {
      wrapped[namespace] = {};
      for (const [name, implementation] of Object.entries(entries)) {
        wrapped[namespace][name] = typeof implementation !== 'function' ? implementation : function (...args) {
          const call = { namespace, name, args: args.map(typed) };
          record('import-call', call);
          if (['a', 'c', 'd'].includes(name) && args[0] === 4625431 && window.Module?.HEAPU8) {
            const pointer = Module.HEAP32[args[2] >> 2];
            const length = Module.HEAP32[(args[2] + 4) >> 2];
            if (length < 0 || pointer < 0 || pointer + length > Module.HEAPU8.length) {
              throw new Error('Invalid native command buffer');
            }
            state.commands.push({ frame: state.frame, timeUs: state.nowUs,
              hex: Array.from(Module.HEAPU8.slice(pointer, pointer + length),
                (byte) => byte.toString(16).padStart(2, '0')).join('') });
          }
          try {
            const returned = implementation(...args);
            record('import-return', { namespace, name, returned: typed(returned) });
            return returned;
          } catch (error) {
            record('import-throw', { namespace, name, error: String(error) });
            throw error;
          }
        };
      }
    }
    return wrapped;
  };
  WebAssembly.instantiate = (bytes, imports) => nativeInstantiate(bytes, inspect(imports));
  WebAssembly.instantiateStreaming = (response, imports) => nativeStreaming(response, inspect(imports));
}

export async function probeOriginalBrowser({ out, frames = 120, scenario = 'cold-start', network = 'blocked',
  serverInput = 'none', cache = 'native', device = 'desktop', executablePath =
  process.env.WORLD_BROWSER || '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome' }) {
  assert(Number.isSafeInteger(frames) && frames >= 1 && frames <= 600, 'Frame count must be 1..600');
  assert(Object.hasOwn(BROWSER_SCENARIOS, scenario), 'Unknown original browser scenario');
  assert(['blocked', 'controlled-failure', 'derived-discovery'].includes(network), 'Unknown original network fixture');
  assert(['none', 'initialize-derived', 'profile-initialize-derived'].includes(serverInput), 'Unknown derived server input');
  assert(serverInput === 'none' || network === 'derived-discovery', 'Server input requires derived-discovery network');
  assert(['native', 'unavailable', 'native-drained'].includes(cache), 'Unknown browser cache capability');
  assert(Object.hasOwn(ORIGINAL_BROWSER_DEVICES, device), 'Unknown original browser device');
  const contextDevice = ORIGINAL_BROWSER_DEVICES[device];
  let responseFixture = network === 'controlled-failure' ? DISCOVERY_FAILURE : null;
  const fixture = BROWSER_SCENARIOS[scenario];
  assert(fixture.actions.every((action) => action.frame < frames), 'Frame count does not consume the input fixture');
  assert(fixture.captures.every((frame) => frame < frames), 'Frame count does not consume the capture fixture');
  const driverSha256 = sha256(await fs.readFile(fileURLToPath(import.meta.url)));
  const output = await newOutput(out);
  const files = {};
  for (const [url, file, expected] of [
    ['/client.js', 'client.js', JS_SHA], ['/client.wasm', 'client.wasm', ORIGINAL_SHA],
    ['/Ubuntu-B.ttf', 'Ubuntu-B.ttf', '17ec2713124fd7195b30624749a9190556d3a255a28216de5b47eb93a8783af2'],
  ]) {
    const bytes = await fs.readFile(path.join(root, 'reference/52618cae', file));
    assert.equal(sha256(bytes), expected, `Original ${file} changed`);
    files[url] = bytes;
  }
  const requests = [];
  const undeclared = [];
  const errors = [];
  const socketMessages = [];
  const serverMessages = [];
  const socketUpgrades = [];
  const networkDiagnostics = [];
  let fixtureServer;
  let hostServer;
  let hostOrigin = 'http://localhost:52618';
  let browser;
  let context;
  try {
    if (network === 'derived-discovery') {
      hostServer = createServer((request, response) => {
        if (request.method === 'GET' && request.url === '/') {
          response.writeHead(200, { 'content-type': 'text/html' });
          response.end(ORIGINAL_HOST_HTML);
        } else {
          response.writeHead(404);
          response.end();
        }
      });
      await new Promise((resolve, reject) => {
        hostServer.once('error', reject);
        hostServer.listen(0, '127.0.0.1', resolve);
      });
      hostOrigin = `http://localhost:${hostServer.address().port}`;
      fixtureServer = new WebSocketServer({ host: '127.0.0.1', port: 0,
        verifyClient: ({ req }) => {
          const accepted = req.url === '/:443' && req.headers.host === `127.0.0.1:${fixtureServer.address().port}`;
          socketUpgrades.push({ accepted, url: req.url, method: req.method,
            headers: req.headers, remoteAddress: req.socket.remoteAddress,
            localAddress: req.socket.localAddress, localPort: req.socket.localPort });
          return accepted;
        } });
      await new Promise((resolve, reject) => {
        fixtureServer.once('listening', resolve);
        fixtureServer.once('error', reject);
      });
      responseFixture = discoveryDerivedFixture(fixtureServer.address().port, serverInput);
      fixtureServer.on('connection', (socket) => {
        let helloReceived = false;
        socket.on('error', (error) => errors.push(`Offline fixture socket: ${error.message}`));
        socket.on('message', (message, binary) => {
          socketMessages.push({ url: new URL(responseFixture.socketUrl).href,
            kind: binary ? 'binary' : 'text', hex: Buffer.from(message).toString('hex') });
          if (!helloReceived && binary && message[0] === 48) {
            helloReceived = true;
            for (const fixture of responseFixture.serverMessages) {
              serverMessages.push({ ...fixture, url: new URL(responseFixture.socketUrl).href });
              socket.send(Buffer.from(fixture.wireHex, 'hex'));
            }
          }
        });
      });
    }
    browser = await chromium.launch({
      executablePath, headless: true,
      args: ['--disable-gpu', '--use-angle=swiftshader', '--no-proxy-server',
        '--host-resolver-rules=MAP * ~NOTFOUND, EXCLUDE localhost, EXCLUDE 127.0.0.1'],
    });
    context = await browser.newContext({ ...contextDevice,
      locale: 'en-US', timezoneId: 'UTC', serviceWorkers: 'block',
      colorScheme: 'light', reducedMotion: 'no-preference' });
    await context.route('**/*', async (route) => {
      const request = route.request();
      const url = new URL(request.url());
      requests.push({ url: request.url(), method: request.method(), body: request.postData() });
      if (url.origin === hostOrigin && url.pathname === '/') {
        if (hostServer) return route.continue();
        return route.fulfill({ status: 200, contentType: 'text/html', body: ORIGINAL_HOST_HTML });
      }
      if (url.origin === hostOrigin && files[url.pathname]) {
        const contentType = url.pathname.endsWith('.js') ? 'text/javascript' :
          url.pathname.endsWith('.wasm') ? 'application/wasm' : 'font/ttf';
        return route.fulfill({ status: 200, contentType, body: files[url.pathname] });
      }
      if (url.protocol === 'blob:' || url.protocol === 'data:') return route.continue();
      if (responseFixture && request.url() === responseFixture.url &&
          request.method() === responseFixture.method && request.postData() === null) {
        if (network === 'controlled-failure') return route.abort('blockedbyclient');
        return route.fulfill({ status: responseFixture.responseStatus, contentType: 'application/json',
          headers: { 'access-control-allow-origin': '*' }, body: responseFixture.body });
      }
      undeclared.push(request.url());
      return route.abort('blockedbyclient');
    });
    await context.addInitScript(installBrowserFixture, { network, responseFixture, cache });
    const page = await context.newPage();
    const cdp = await context.newCDPSession(page);
    await cdp.send('Network.enable');
    cdp.on('Network.loadingFailed', (event) => networkDiagnostics.push({ event: 'loadingFailed',
      resourceType: event.type, errorText: event.errorText, canceled: event.canceled ?? false,
      blockedReason: event.blockedReason ?? null }));
    cdp.on('Network.webSocketFrameError', (event) => networkDiagnostics.push({
      event: 'webSocketFrameError', errorMessage: event.errorMessage }));
    page.on('console', (message) => {
      if (message.type() === 'error') networkDiagnostics.push({ event: 'console-error', text: message.text() });
    });
    page.on('pageerror', (error) => errors.push(error.message));
    await page.goto(`${hostOrigin}/`, { waitUntil: 'load', timeout: 20000 });
    let startupStep = 0;
    for (; startupStep < 200; ++startupStep) {
      const ready = await page.evaluate(() => ({
        ready: window.__recovery?.runtimeInitialized,
        failed: window.__recovery?.errors.length,
        nowUs: window.__recovery?.nowUs ?? 0,
      }));
      if (ready.ready || ready.failed) break;
      await new Promise((resolve) => setTimeout(resolve, 25));
    }
    const steps = [];
    const captures = [];
    const settleNative = async () => {
      for (let poll = 0; poll < 400; ++poll) {
        const settled = await page.evaluate(() => !(window.__recovery.pendingNetwork +
          window.__recovery.pendingSocketOpen + window.__recovery.pendingSocketMessages +
          window.__recovery.pendingIndexedDB + window.__recovery.pendingIDBTransactions));
        if (settled) return;
        await new Promise((resolve) => setTimeout(resolve, 25));
      }
      assert.fail('Native browser requests or transactions did not settle at the logical boundary');
    };
    const capture = async (tag) => {
      const canvas = await page.evaluate(() => {
        const canvas = document.getElementById('canvas');
        const rgba = canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height).data;
        const chunks = [];
        for (let start = 0; start < rgba.length; start += 12288)
          chunks.push(btoa(String.fromCharCode(...rgba.subarray(start, start + 12288))));
        const bytes = window.Module?.HEAPU8;
        return { frame: window.__recovery.frame, width: canvas.width, height: canvas.height, rgbaBase64: chunks.join(''),
          native: bytes ? {
            world: Module.HEAPU32[5440336 >> 2], accountData: bytes[5662544],
            mainPanel: Module.HEAPU32[4643876 >> 2],
            settingsAlphaBits: Module.HEAPU32[5693132 >> 2],
            profileInitialized: bytes[5662552], profileRequested: bytes[5662553], profileReady: bytes[5662554],
            settingsInitialized: bytes[6245084], settingsBytes: Array.from(bytes.slice(6245024, 6245085)),
            localSettingsBytes: Array.from(bytes.slice(6245088, 6245121)),
            fallbackSettingsBytes: Array.from(bytes.slice(6563100, 6563132)),
          } : null,
          controls: Array.from(document.querySelectorAll('select,input,textarea')).map((element) => ({
            tag: element.tagName, id: element.id, type: element.type, value: element.value,
            checked: element.checked ?? null, disabled: element.disabled, options:
              element.tagName === 'SELECT' ? Array.from(element.options).map((option) => ({
                value: option.value, text: option.text, selected: option.selected,
              })) : null,
          })),
        };
      });
      const rgba = Buffer.from(canvas.rgbaBase64, 'base64');
      delete canvas.rgbaBase64;
      const image = `${tag}.png`;
      const pixels = `${tag}.rgba`;
      await page.screenshot({ path: path.join(output, image) });
      await fs.writeFile(path.join(output, pixels), rgba, { flag: 'wx' });
      captures.push({ tag, ...canvas, image, pixels, rgbaSha256: sha256(rgba) });
    };
    for (let frame = 0; frame < frames; ++frame) {
      if (cache === 'native-drained') await settleNative();
      for (const action of fixture.actions.filter((action) => action.frame === frame)) {
        if (action.kind === 'move') await page.mouse.move(action.x, action.y);
        if (action.kind === 'down') await page.mouse.down({ button: action.button });
        if (action.kind === 'up') await page.mouse.up({ button: action.button });
        if (action.kind === 'key-down') await page.keyboard.down(action.key);
        if (action.kind === 'key-up') await page.keyboard.up(action.key);
        if (cache === 'native-drained') await settleNative();
      }
      let step;
      if (responseFixture) {
        for (let poll = 0; poll < 400; ++poll) {
          step = await page.evaluate(() => {
            if (window.__recovery.pendingNetwork + window.__recovery.pendingSocketOpen +
                window.__recovery.pendingSocketMessages + window.__recovery.pendingIndexedDB +
                window.__recovery.pendingIDBTransactions) return null;
            return window.__recoveryStep(window.__recovery.nowUs + 16000);
          });
          if (step) break;
          await new Promise((resolve) => setTimeout(resolve, 25));
        }
        assert(step, 'Native discovery requests did not settle before the logical step');
      } else {
        step = await page.evaluate(() => window.__recoveryStep(window.__recovery.nowUs + 16000));
      }
      if (cache === 'native-drained') await settleNative();
      steps.push(step);
      if (fixture.captures.includes(frame)) await capture(`frame-${frame}`);
    }
    await page.screenshot({ path: path.join(output, 'page.png') });
    const observation = await page.evaluate(() => {
      const canvas = document.getElementById('canvas');
      const rgba = canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height).data;
      const chunks = [];
      for (let start = 0; start < rgba.length; start += 12288)
        chunks.push(btoa(String.fromCharCode(...rgba.subarray(start, start + 12288))));
      return {
        runtime: { initialized: !!Module.calledRun, memoryBytes: Module.HEAPU8?.length ?? null,
          exports: Object.keys(Module.asm ?? {}).sort() },
        canvas: { width: canvas.width, height: canvas.height, rgbaBase64: chunks.join('') },
        state: window.__recovery,
      };
    });
    const rgba = Buffer.from(observation.canvas.rgbaBase64, 'base64');
    delete observation.canvas.rgbaBase64;
    await fs.writeFile(path.join(output, 'canvas.rgba'), rgba, { flag: 'wx' });
    await writeJson(path.join(output, 'observation.json'), observation);
    const nonblank = rgba.some((value, index) => index % 4 !== 3 && value !== 0);
    const report = {
      schema: 'florr.client-original-browser-probe/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA, role: 'original',
      browserVersion: browser.version(), browserExecutableSha256: sha256(await fs.readFile(executablePath)),
      hostSha256: sha256(ORIGINAL_HOST_HTML),
      instrumentationSha256: sha256(installBrowserFixture.toString()),
      driverSha256,
      environment: { device, viewport: contextDevice.viewport, dpr: contextDevice.deviceScaleFactor,
        isMobile: contextDevice.isMobile ?? false, hasTouch: contextDevice.hasTouch ?? false,
        userAgent: contextDevice.userAgent ?? null, locale: 'en-US',
        timezone: 'UTC', backend: 'headless-chromium-disable-gpu-angle-swiftshader',
        hostOrigin, hostTransport: hostServer ? 'owned-loopback-http' : 'isolated-browser-route' },
      frames, scenario, fixture, fixtureSha256: sha256(canonical(fixture)),
      networkFixture: responseFixture, cacheFixture: cache === 'unavailable' ? CACHE_UNAVAILABLE :
        cache === 'native-drained' ? CACHE_NATIVE_DRAINED : null,
      startupStep, steps, captures,
      requests, socketUpgrades, socketMessages, serverMessages, networkDiagnostics, undeclared, errors,
      canvas: { ...observation.canvas, rgbaSha256: sha256(rgba), nonblank },
      observationSha256: sha256(canonical(observation)),
      status: !observation.state.runtimeInitialized || errors.length || observation.state.errors.length || undeclared.length ||
        !observation.state.events.length || !observation.state.commands.length || !nonblank ||
        observation.state.sockets.some((socket) => !socket.declared || !socket.opened) || observation.state.pendingNetwork ||
        observation.state.pendingSocketOpen || observation.state.pendingSocketMessages ||
        observation.state.pendingNetworkDeliveries ||
        observation.state.pendingIndexedDB || observation.state.pendingIDBTransactions ||
        observation.state.overflow ? 'blocked' : 'observed',
      limitations: ['Minimal audited host, not archived original entry HTML.',
        'No production login/map session response fixture has been supplied; derived server messages cover only their explicitly stated parser domain.',
        'Opaque JavaScript return identities are recorded but not interpreted or accepted as equivalent.',
        'Real browser input uses the fixed logical Event.timeStamp getter; native isTrusted is preserved.',
        'Controlled network modes gate actual native XHR callbacks; derived discovery is synthetic external input with a disclosed static contract.',
        'Derived discovery WebSocket connects only to the exclusively owned loopback fixture server, never production or the project server.',
        'Cache-unavailable and native-drained are separate explicit cache domains; uninstrumented native IndexedDB scheduling is uncontrolled.',
        'Image completion, audio fingerprint and task-microtask scheduling are not fully controlled.',
        'Single original probe; no original-original stability or candidate equivalence claim.'],
    };
    await writeJson(path.join(output, 'report.json'), report);
    return { output, report };
  } finally {
    try { await context?.close(); }
    finally {
      try { await browser?.close(); }
      finally {
        if (fixtureServer) {
          for (const socket of fixtureServer.clients) socket.terminate();
          await new Promise((resolve) => fixtureServer.close(resolve));
        }
        if (hostServer) await new Promise((resolve) => hostServer.close(resolve));
      }
    }
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    const args = options({
      out: { type: 'string' }, frames: { type: 'string', default: '120' },
      scenario: { type: 'string', default: 'cold-start' },
      network: { type: 'string', default: 'blocked' },
      'server-input': { type: 'string', default: 'none' },
      cache: { type: 'string', default: 'native' },
      device: { type: 'string', default: 'desktop' },
    }, 'Usage: node tools/client/recovery/browser-original.mjs --out <new-dir> [--frames 120] [--scenario cold-start|login-guest|settings-adjacent|settings-adjacent-reopen|settings-graphics|settings-local] [--network blocked|controlled-failure|derived-discovery] [--server-input none|initialize-derived|profile-initialize-derived] [--cache native|unavailable|native-drained] [--device desktop|desktop-dpr2|phone]\nOriginal-only browser investigation; unknown requests fail and remain blocked.');
    if (args) {
      const { output, report } = await probeOriginalBrowser({
        out: args.out, frames: Number(args.frames), scenario: args.scenario, network: args.network,
        serverInput: args['server-input'],
        cache: args.cache,
        device: args.device,
      });
      console.log(JSON.stringify({ output, status: report.status, errors: report.errors,
        undeclared: report.undeclared, canvas: report.canvas }));
      if (process.env.RECOVERY_ACTIVE_RESOURCES) {
        console.error(JSON.stringify({ activeResources: process.getActiveResourcesInfo() }));
      }
      if (report.status === 'blocked') process.exitCode = 1;
    }
  } catch (error) { fail(error); }
}
