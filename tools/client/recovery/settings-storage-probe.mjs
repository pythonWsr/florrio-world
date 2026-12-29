import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { appendSettingsDropdownFixture } from './settings-dropdown-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const wrappers = { realm: 5736736, quality: 5739576, language: 5742400 };
const ignoredSelectors = new Set([4614215, 4614309, 4614591, 4626668,
  4626717, 4626764, 4626812, 4633018]);

export async function openSettingsStorageOriginal({
  storage: initialStorage = {}, unavailable = false, fault = null,
  initializeQuality = true, construct = true,
} = {}) {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = appendSettingsDropdownFixture(wasm);
  const module = await WebAssembly.compile(patched.bytes);
  const storage = new Map(Object.entries(initialStorage)), events = [], calls = [];
  const pendingTimers = new Set();
  let e, nextTimer = 0;
  const view = () => new DataView(e.Nf.buffer);
  const bytes = () => new Uint8Array(e.Nf.buffer);
  const get = at => view().getUint32(at, true);
  const put = (at, value) => view().setUint32(at, value, true);
  const cstring = at => {
    const heap = bytes();
    let end = at;
    while (heap[end]) ++end;
    return Buffer.from(heap.subarray(at, end)).toString('utf8');
  };
  const allocateString = text => {
    const source = Buffer.from(`${text}\0`);
    const at = e.Qf(source.length);
    assert(at > 0);
    bytes().set(source, at);
    return at;
  };
  const string = at => {
    const heap = bytes(), allocated = heap[at + 11] & 128;
    const begin = allocated ? get(at) : at;
    const length = allocated ? get(at + 4) : heap[at + 11];
    return Buffer.from(heap.subarray(begin, begin + length)).toString('utf8');
  };
  const storageEvent = (operation, key, value) => {
    const event = { operation, key, ...(value === undefined ? {} : { value }) };
    events.push(event);
    if (fault?.operation === operation && fault?.key === key)
      throw new Error(`Declared storage fault: ${operation} ${key}`);
  };
  const imports = {};
  for (const item of WebAssembly.Module.imports(module)) {
    assert.equal(item.kind, 'function');
    imports[item.module] ??= {};
    imports[item.module][item.name] = (...args) => {
      calls.push({ name: `${item.module}.${item.name}`, args });
      if (item.module === 'a' && item.name === 'Ka') {
        bytes().copyWithin(args[0], args[1], args[1] + args[2]);
        return 0;
      }
      if (item.module === 'a' && item.name === 'Ga' && args[1] === 4) {
        put(args[0], 1337);
        return 0;
      }
      if (item.module === 'a' && item.name === 'La') {
        const [fd, vector, count, written] = args, chunks = [];
        let length = 0;
        for (let index = 0; index < count; ++index) {
          const at = get(vector + index * 8), size = get(vector + index * 8 + 4);
          chunks.push(Buffer.from(bytes().subarray(at, at + size)));
          length += size;
        }
        events.push({ operation: 'diagnostic', fd,
          text: Buffer.concat(chunks).toString('utf8') });
        put(written, length);
        return 0;
      }
      if (item.module !== 'a') throw new Error(`Undeclared import ${item.module}.${item.name}`);
      if (item.name === 'a') {
        const [selector, , descriptor] = args;
        if (selector === 4632952) return allocateString('en-US');
        if (selector === 4632807) {
          events.push({ operation: 'availability', unavailable });
          return Number(unavailable);
        }
        if (selector === 4625006) {
          const key = cstring(get(descriptor)), value = storage.get(key) || null;
          storageEvent('get', key, value);
          return value === null ? 0 : allocateString(value);
        }
        if (selector === 4624894) {
          const key = cstring(get(descriptor)), value = cstring(get(descriptor + 4));
          storageEvent('set', key, value);
          storage.set(key, value);
          return 0;
        }
        if (selector === 4624956) {
          const key = cstring(get(descriptor));
          storageEvent('delete', key);
          storage.delete(key);
          return 0;
        }
        if (selector === 4624324) {
          const id = nextTimer++, delay = view().getInt32(descriptor, true);
          events.push({ operation: 'schedule', id, delay });
          pendingTimers.add(id);
          return id;
        }
        if (selector === 4632879) {
          events.push({ operation: 'language', value: cstring(get(descriptor)) });
          return 0;
        }
      }
      if (['a', 'c'].includes(item.name) && ignoredSelectors.has(args[0])) return 0;
      if (item.name === 'c' && args[0] === 4614462) {
        const at = args[2], size = view().getFloat64(at, true);
        const text = Buffer.from(bytes().subarray(get(at + 8),
          get(at + 8) + get(at + 12))).toString('utf8');
        return [...text].length * size * 0.5;
      }
      throw new Error(`Undeclared import a.${item.name} ${JSON.stringify(args)}`);
    };
  }
  ({ exports: e } = await WebAssembly.instantiate(module, imports));
  const number = (at, value) => view().setFloat32(at, value, true);
  const assign = (at, text) => {
    const source = allocateString(text);
    e.observe_assignString(at, source, Buffer.byteLength(text));
    e.Pf(source);
  };
  const snapshot = () => ({
    selected: Object.fromEntries(Object.entries(wrappers)
      .map(([key, at]) => [key, get(at + 640)])),
    localQuality: bytes()[6245088], qualityDirty: Boolean(bytes()[6245120]),
    qualityScale: view().getFloat32(6245092, true),
    realmPrevious: get(5736732), realm: string(5455656),
    realmOverride: string(5455680), realmNonempty: Boolean(bytes()[5455694]),
    discoveryRequested: Boolean(bytes()[5442248]),
    connectionDeferred: Boolean(bytes()[5455693]),
    connection: { override: string(5440260), automatic: string(5440272),
      realm: string(5440284) },
    language: string(5989556),
    pendingTimers: [...pendingTimers],
    storage: Object.fromEntries(storage),
  });
  let initializationError = null;
  try {
    if (initializeQuality) e.observe_qualityStartup();
    if (construct) {
      for (const at of [4649505, 4649482, 6244104, 5775561, 6245124, 5650640])
        bytes()[at] = 1;
      bytes().fill(0, 6243872, 6244112);
      for (const offset of [0, 12, 104, 116]) number(6243872 + offset, 1);
      bytes()[6243920] = 1;
      view().setFloat64(6244040, 1, true);
      put(6244100, 9);
      e.observe_settingsConstruct(0, 0, 0, 0, 0);
    }
  } catch (failure) {
    initializationError = { name: failure.name, message: failure.message };
  }
  const react = (key, selected) => {
    assert(Object.hasOwn(wrappers, key));
    put(wrappers[key] + 640, selected);
    const first = events.length;
    let error = null;
    try {
      e[`observe_${key}Change`](0, 0, 0, 0, 0);
    } catch (failure) {
      error = { name: failure.name, message: failure.message };
    }
    return { key, selected, error, events: events.slice(first), after: snapshot() };
  };
  const fireTimer = id => {
    assert(pendingTimers.has(id), 'Unknown pending timer');
    pendingTimers.delete(id);
    const first = events.length;
    let error = null;
    try {
      e.rg(id);
    } catch (failure) {
      error = { name: failure.name, message: failure.message };
    }
    return { id, error, events: events.slice(first), after: snapshot() };
  };
  return { e, get, put, view, bytes, assign, snapshot, react, fireTimer, events, calls,
    storage, initializationError, transformation: patched.transformation };
}

const qualityRecord = quality =>
  Buffer.from([quality, 0, 0, 128, 63, 1, 0]).toString('base64');

export async function probeSettingsStorage() {
  const startup = [];
  for (const storage of [
    {},
    { florrio_realm: 'vultr-miami', florrio_lang: 'zh_CN',
      florrio_settings: qualityRecord(0) },
    { florrio_realm: 'vultr-frankfurt', florrio_lang: 'ja_JP',
      florrio_settings: qualityRecord(1) },
    { florrio_realm: 'unknown', florrio_lang: 'unknown',
      florrio_settings: 'not-base64' },
    { florrio_realm: '', florrio_lang: '', florrio_settings: '' },
  ]) {
    const original = await openSettingsStorageOriginal({ storage });
    startup.push({ storage, events: original.events,
      error: original.initializationError, after: original.snapshot() });
  }
  const realm = await openSettingsStorageOriginal();
  const realmChanges = [1, 1, 3, 0].map(selected => realm.react('realm', selected));
  const matchingRealm = await openSettingsStorageOriginal();
  matchingRealm.assign(5455656, 'vultr-miami');
  matchingRealm.assign(5455680, 'forced-server');
  const matchingRealmChange = matchingRealm.react('realm', 1);
  const clearingOverride = await openSettingsStorageOriginal();
  clearingOverride.assign(5455680, 'forced-server');
  const clearingOverrideChange = clearingOverride.react('realm', 1);
  const quality = await openSettingsStorageOriginal();
  const qualityChanges = [2, 0, 1].map(selected => quality.react('quality', selected));
  const qualitySaved = quality.fireTimer(0);
  const qualityAfterSave = quality.react('quality', 2);
  const qualitySavedAgain = quality.fireTimer(1);
  const qualityReload = await openSettingsStorageOriginal({
    storage: Object.fromEntries(quality.storage),
  });
  const language = await openSettingsStorageOriginal();
  const languageChanges = [1, 1, 2, 0, 0].map(selected => language.react('language', selected));
  const unavailable = await openSettingsStorageOriginal({ unavailable: true });
  const unavailableChanges = [
    unavailable.react('realm', 1), unavailable.react('language', 2),
    unavailable.react('quality', 0), unavailable.fireTimer(0),
  ];
  const faults = [];
  for (const [key, operation, storageKey, selected] of [
    ['realm', 'set', 'florrio_realm', 1],
    ['language', 'set', 'florrio_lang', 2],
    ['quality', 'set', 'florrio_settings', 0],
  ]) {
    const original = await openSettingsStorageOriginal({
      fault: { operation, key: storageKey },
    });
    const changed = original.react(key, selected);
    faults.push({ key, changed, saved: key === 'quality' ? original.fireTimer(0) : null });
  }
  const deleteFault = await openSettingsStorageOriginal({
    storage: { florrio_lang: 'zh_CN' },
    fault: { operation: 'delete', key: 'florrio_lang' },
  });
  faults.push({ key: 'language-delete', changed: deleteFault.react('language', 0), saved: null });
  const startupFaults = [];
  for (const key of ['florrio_settings', 'florrio_realm', 'florrio_lang']) {
    const original = await openSettingsStorageOriginal({ fault: { operation: 'get', key } });
    startupFaults.push({ key, error: original.initializationError,
      events: original.events, after: original.snapshot() });
  }
  return { schema: 'client.settings-storage-original/1',
    build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    transformation: realm.transformation,
    startup, realmChanges, matchingRealmChange, clearingOverrideChange,
    qualityChanges, qualitySaved, qualityAfterSave, qualitySavedAgain,
    qualityReload: { error: qualityReload.initializationError,
      events: qualityReload.events, after: qualityReload.snapshot() },
    languageChanges, unavailableChanges, faults, startupFaults,
    result: 'bounded-original-observed',
    limitations: [
      'Retained constructor and reaction regions execute outside the natural frame.',
      'Realm reconnect preparation uses an explicit offline capability fixture; no socket is created.',
      'Local storage and setTimeout are declared host fixtures; natural browser scheduling is not accepted.',
      'Storage faults are injected host exceptions; the original regions do not catch them.',
      'No Ready action, gameplay entry, credential operation or live server operation is invoked.',
    ] };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const report = await probeSettingsStorage(), output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Observed ${report.startup.length} original Settings storage startup cases.`);
}
