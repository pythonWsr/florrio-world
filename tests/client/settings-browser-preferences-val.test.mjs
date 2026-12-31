import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { pathToFileURL } from 'node:url';
import { after, before, test } from 'node:test';
import {
  bindHomeSettingsPreferencesRuntime,
} from '../../client/host/home_settings_preferences_runtime.mjs';

const root = path.resolve(import.meta.dirname, '../..');
let temporary;
let runtime;

before(async () => {
  temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-val-'));
  const output = path.join(temporary, 'settings.mjs');
  const sdk = process.env.EMXX ?? '/opt/homebrew/bin/em++';
  const result = spawnSync(sdk, [
    '-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
    '-fno-exceptions', '-fno-rtti', '-fno-fast-math', '-ffp-contract=off',
    '-DEMSCRIPTEN_HAS_UNBOUND_TYPE_NAMES=0',
    '-Iclient', '--bind', '--no-entry',
    'tests/client/settings-browser-preferences-val-driver.cpp',
    'client/browser/settings_preferences_host.cpp',
    'client/browser/local_storage_host.cpp',
    'client/ui/settings_browser_preferences.cpp',
    'client/ui/settings_preferences.cpp',
    'client/core/local_storage.cpp',
    'client/ui/settings_local_record.cpp',
    'client/net/packet_reader.cpp', 'client/net/packet_writer.cpp',
    '-sMODULARIZE=1', '-sEXPORT_ES6=1', '-sENVIRONMENT=node',
    '-sFILESYSTEM=0', '-sDYNAMIC_EXECUTION=0',
    '-sINITIAL_MEMORY=67108864', '-sSTACK_SIZE=1048576',
    '-sSTACK_OVERFLOW_CHECK=2', '-sASSERTIONS=1',
    '-o', output,
  ], {
    cwd: root, encoding: 'utf8',
    env: {
      ...process.env,
      EM_CACHE: process.env.EM_CACHE ?? path.join(root, 'build/client/emscripten-cache'),
      EM_FROZEN_CACHE: '1',
    },
    timeout: 120000,
  });
  if (result.error) throw result.error;
  assert.equal(result.status, 0, `${result.stdout}\n${result.stderr}`);
  const { default: createRuntime } = await import(pathToFileURL(output).href);
  runtime = await createRuntime();
});

after(async () => {
  if (temporary) await fs.rm(temporary, { recursive: true, force: true });
});

function fixture({ saved, storageUnavailable = false } = {}) {
  const events = [];
  const timers = new Map();
  const values = Object.assign(Object.create(null),
    saved === undefined ? {} : { florrio_settings: saved });
  let nextTimer = 1;
  let readFailure;
  let writeFailure;
  let removeFailure;
  let timerFailure;
  const storage = new Proxy(values, {
    get(target, key) {
      events.push(['read', key]);
      if (readFailure) throw readFailure;
      return target[key];
    },
    set(target, key, value) {
      events.push(['write', key, value]);
      if (writeFailure) throw writeFailure;
      target[key] = value;
      return true;
    },
    deleteProperty(target, key) {
      events.push(['remove', key]);
      if (removeFailure) throw removeFailure;
      delete target[key];
      return true;
    },
  });
  const environment = {
    get localStorage() {
      events.push(['storage']);
      if (storageUnavailable) throw new Error('storage denied');
      return storage;
    },
    setTimeout(callback, delay) {
      events.push(['schedule', delay]);
      if (timerFailure) throw timerFailure;
      const id = nextTimer++;
      timers.set(id, callback);
      return id;
    },
    clearTimeout(id) { events.push(['cancel', id]); timers.delete(id); },
  };
  const app = new runtime.SettingsBrowserPreferencesDriver();
  const browser = bindHomeSettingsPreferencesRuntime({ app, environment });
  return {
    app, browser, events, values, timers,
    failRead: value => { readFailure = value; },
    failWrite: value => { writeFailure = value; },
    failRemove: value => { removeFailure = value; },
    failTimer: value => { timerFailure = value; },
    fire() {
      const [id, callback] = timers.entries().next().value;
      timers.delete(id);
      callback();
    },
    dispose() { browser.dispose(); app.delete(); },
  };
}

test('val host requires complete callbacks and rejects replacement', () => {
  const app = new runtime.SettingsBrowserPreferencesDriver();
  try {
    assert.equal(app.setSettingsPreferencesHost(
      () => true, () => null, () => {}, undefined, () => {}), false);
    assert.equal(app.setSettingsPreferencesHost(
      () => true, () => null, () => {}, () => {}, () => {}), true);
    assert.equal(app.setSettingsPreferencesHost(
      () => false, () => null, () => {}, () => {}, () => {}), false);
    assert.equal(app.initialize(), 0);
  } finally {
    app.delete();
  }
});

test('typed browser effects preserve the single C++ full-record lifetime', () => {
  const state = fixture({ saved: 'AgAAgD8FYQBiAGEAYwBhAA==' });
  try {
    assert.equal(state.app.initialize(), 1);
    assert.deepEqual(state.events, [['storage'], ['storage'], ['read', 'florrio_settings']]);
    const initial = state.app.snapshot();
    assert.deepEqual({ ...initial, favorites: initial.favorites.toSorted() }, {
      initialized: true, quality: 2, scale: 1, dirty: false,
      realm: '', previousSelection: 0, realmPreparations: 0,
      favorites: ['a', 'b', 'c'],
    });
    assert.equal(state.app.selectQuality(1), true);
    assert.equal(state.app.selectQuality(0), true);
    assert.equal(state.timers.size, 1);
    assert.equal(state.app.snapshot().dirty, true);
    state.values.florrio_settings = 'AAAAAAAA';
    assert.equal(state.app.initialize(), 1);
    assert.equal(state.app.snapshot().quality, 0);
    assert.equal(state.app.snapshot().dirty, true);
    state.fire();
    assert.equal(state.app.snapshot().dirty, false);
    assert.equal(state.app.snapshot().quality, 0);
    const saved = Buffer.from(state.values.florrio_settings, 'base64');
    assert.equal(saved[0], 0);
    assert.equal(saved.readFloatLE(1), 1);
    assert.equal(saved[5], 3);
    assert.deepEqual(saved.subarray(6).toString('utf8').split('\0')
      .slice(0, -1).toSorted(), ['a', 'b', 'c']);
    assert.equal(state.app.selectQuality(256), false);
    assert.equal(state.timers.size, 0);
  } finally {
    state.dispose();
  }
});

test('unavailable storage retains defaults while C++ still coalesces saves', () => {
  const state = fixture({ storageUnavailable: true });
  try {
    assert.equal(state.app.initialize(), 0);
    assert.equal(state.app.selectQuality(1), true);
    assert.equal(state.app.selectQuality(2), true);
    assert.equal(state.timers.size, 1);
    state.fire();
    assert.deepEqual(state.events, [['storage'], ['schedule', 0]]);
    assert.equal(state.app.snapshot().quality, 2);
    assert.equal(state.app.snapshot().dirty, false);
    assert.deepEqual(state.app.snapshot().favorites, ['']);
  } finally {
    state.dispose();
  }
});

test('a real event turn saves the latest C++ quality after the caller returns', async () => {
  const values = Object.create(null);
  let schedules = 0;
  const app = new runtime.SettingsBrowserPreferencesDriver();
  const browser = bindHomeSettingsPreferencesRuntime({
    app,
    environment: {
      localStorage: values,
      setTimeout(callback, delay) {
        ++schedules;
        return setTimeout(callback, delay);
      },
      clearTimeout,
    },
  });
  try {
    assert.equal(app.initialize(), 0);
    assert.equal(app.selectQuality(0), true);
    assert.equal(app.selectQuality(1), true);
    assert.equal(app.snapshot().dirty, true);
    assert.equal(schedules, 1);
    assert.equal(Object.hasOwn(values, 'florrio_settings'), false);
    await new Promise(resolve => setTimeout(resolve, 0));
    assert.equal(app.snapshot().dirty, false);
    assert.equal(values.florrio_settings, 'AQAAgD8BAA==');
  } finally {
    browser.dispose();
    app.delete();
  }
});

test('JS import failures preserve C++ initialization, cache and dirty ordering', () => {
  const state = fixture({ saved: 'AgAAgD8BYWJjAA==' });
  try {
    const readError = new Error('declared read failure');
    state.failRead(readError);
    assert.throws(() => state.app.initialize(), value => value === readError);
    assert.equal(state.app.snapshot().initialized, false);
    state.failRead(undefined);
    assert.equal(state.app.initialize(), 1);
    const timerError = new Error('declared scheduling failure');
    state.failTimer(timerError);
    assert.throws(() => state.app.selectQuality(1), value => value === timerError);
    assert.equal(state.app.snapshot().quality, 1);
    assert.equal(state.app.snapshot().dirty, true);
    assert.equal(state.timers.size, 0);
    state.failTimer(undefined);
    assert.equal(state.app.selectQuality(0), true);
    assert.equal(state.timers.size, 0);
    const writeError = new Error('declared save failure');
    state.failWrite(writeError);
    assert.throws(() => state.app.settingsLocalSaveTimer(), value => value === writeError);
    assert.equal(state.app.snapshot().dirty, false);
    assert.equal(state.values.florrio_settings, 'AgAAgD8BYWJjAA==');
    const writes = state.events.filter(event => event[0] === 'write').length;
    assert.equal(state.app.settingsLocalSaveTimer(), 0);
    assert.equal(state.events.filter(event => event[0] === 'write').length, writes);
  } finally {
    state.dispose();
  }
});

test('typed Realm and Language reactions do not cross into authorization', () => {
  const state = fixture();
  try {
    assert.equal(state.app.initialize(), 0);
    assert.equal(state.app.selectRealm(1, 'vultr-miami'), 2);
    assert.equal(state.app.snapshot().realmPreparations, 1);
    assert.equal(state.app.selectRealm(1, 'vultr-frankfurt'), 0);
    assert.equal(state.app.snapshot().realm, 'vultr-miami');
    assert.equal(state.app.selectLanguage('zh_CN'), true);
    assert.equal(state.app.selectLanguage('zh_CN'), false);
    const removeError = new Error('declared remove failure');
    state.failRemove(removeError);
    assert.throws(() => state.app.selectLanguage(''), value => value === removeError);
    assert.equal(state.values.florrio_lang, 'zh_CN');
    state.failRemove(undefined);
    assert.equal(state.app.selectLanguage(''), true);
    assert.equal(Object.hasOwn(state.values, 'florrio_lang'), false);
    assert.equal(state.events.some(event => event[0] === 'schedule'), false);
    assert.equal(state.app.snapshot().realmPreparations, 1);
  } finally {
    state.dispose();
  }
});

test('Settings and other native storage consumers share one cache and capability', () => {
  const state = fixture();
  try {
    state.app.writeStorage('cp6_oauth2_state', 'synthetic-state');
    state.values.cp6_oauth2_state = 'external-change';
    assert.equal(state.app.readStorage('cp6_oauth2_state'), 'synthetic-state');
    state.app.writeStorage('florrio_lang', 'zh_CN');
    state.values.florrio_lang = 'external-change';
    assert.equal(state.app.selectLanguage('zh_CN'), false);
    assert.equal(state.events.filter(event => event[0] === 'storage').length, 3);
    assert.equal(state.events.some(event => event[0] === 'read'), false);
    assert.equal(state.app.selectLanguage(''), true);
    assert.equal(state.app.readStorage('florrio_lang'), null);
    state.app.writeStorage('prefix\0ignored', 'value\0ignored');
    assert.equal(state.app.readStorage('prefix'), 'value');
    assert.equal(state.values.prefix, 'value');
    state.app.removeStorage('prefix\0ignored');
    assert.equal(state.app.readStorage('prefix'), null);
  } finally {
    state.dispose();
  }
});

test('the typed read boundary preserves original C-string prefixes and presence', () => {
  for (const [saved, expected] of [
    ['AgAAgD8BYWJjAA==', {
      load: 1, quality: 2, scale: 1, favorites: ['abc'],
    }],
    ['AgAAgD8BYWJjAA==\0ignored', {
      load: 1, quality: 2, scale: 1, favorites: ['abc'],
    }],
    ['\0AgAAgD8BYWJjAA==', {
      load: 1, quality: 0, scale: 0, favorites: [],
    }],
    ['', { load: 0, quality: 2, scale: 1, favorites: [''] }],
  ]) {
    const state = fixture({ saved });
    try {
      assert.equal(state.app.initialize(), expected.load);
      const snapshot = state.app.snapshot();
      assert.equal(snapshot.quality, expected.quality);
      assert.equal(snapshot.scale, expected.scale);
      assert.deepEqual(snapshot.favorites, expected.favorites);
    } finally {
      state.dispose();
    }
  }
  const state = fixture();
  try {
    state.values.florrio_lang = 'zh_CN\0ignored';
    assert.equal(state.app.selectLanguage('zh_CN'), false);
    assert.equal(state.events.some(event => event[0] === 'write'), false);
    state.values.florrio_lang = '\0zh_CN';
    assert.equal(state.app.selectLanguage(''), true);
    assert.equal(Object.hasOwn(state.values, 'florrio_lang'), false);
  } finally {
    state.dispose();
  }
  const leading = fixture();
  try {
    leading.values.florrio_lang = '\0zh_CN';
    assert.equal(leading.app.selectLanguage(''), true);
    assert.deepEqual(leading.events, [
      ['storage'], ['storage'], ['read', 'florrio_lang'],
      ['storage'], ['remove', 'florrio_lang'],
    ]);
  } finally {
    leading.dispose();
  }
});

test('disposing the browser effects prevents a save into a deleted C++ owner', () => {
  const state = fixture();
  assert.equal(state.app.initialize(), 0);
  assert.equal(state.app.selectQuality(0), true);
  const pending = [...state.timers.values()];
  state.dispose();
  assert.equal(state.timers.size, 0);
  for (const callback of pending) callback();
  assert.equal(Object.hasOwn(state.values, 'florrio_settings'), false);
});
