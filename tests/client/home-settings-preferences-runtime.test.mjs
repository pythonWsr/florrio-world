import assert from 'node:assert/strict';
import test from 'node:test';
import {
  bindHomeSettingsPreferencesRuntime,
} from '../../client/host/home_settings_preferences_runtime.mjs';

function fixture({ rejected = false } = {}) {
  const events = [];
  const values = new Map();
  const timers = new Map();
  const callbacks = [];
  let nextTimer = 1;
  let delivered = 0;
  let storageFailure;
  let readFailure;
  let writeFailure;
  let removeFailure;
  let timerFailure;
  const storage = new Proxy(Object.create(null), {
    get(_, key) {
      events.push(['read', key]);
      if (readFailure) throw readFailure;
      return values.get(key);
    },
    set(_, key, value) {
      events.push(['write', key, value]);
      if (writeFailure) throw writeFailure;
      values.set(key, value);
      return true;
    },
    deleteProperty(_, key) {
      events.push(['remove', key]);
      if (removeFailure) throw removeFailure;
      values.delete(key);
      return true;
    },
  });
  const environment = {
    get localStorage() {
      events.push(['storage']);
      if (storageFailure) throw storageFailure;
      return storage;
    },
    setTimeout(callback, delay) {
      assert.equal(this, environment);
      events.push(['schedule', delay]);
      if (timerFailure) throw timerFailure;
      const id = nextTimer++;
      callbacks.push(callback);
      timers.set(id, callback);
      return id;
    },
    clearTimeout(id) {
      assert.equal(this, environment);
      events.push(['cancel', id]);
      timers.delete(id);
    },
  };
  let effects;
  const app = {
    setSettingsPreferencesHost(...host) { effects = host; return !rejected; },
    settingsLocalSaveTimer() { ++delivered; events.push(['deliver']); },
  };
  const runtime = bindHomeSettingsPreferencesRuntime({ app, environment });
  const [available, read, write, remove, schedule] = effects;
  return {
    events, values, timers, callbacks, environment, app, runtime,
    available, read, write, remove, schedule,
    delivered: () => delivered,
    failStorage: value => { storageFailure = value; },
    failRead: value => { readFailure = value; },
    failWrite: value => { writeFailure = value; },
    failRemove: value => { removeFailure = value; },
    failTimer: value => { timerFailure = value; },
    fire(id) {
      const callback = timers.get(id);
      assert.equal(typeof callback, 'function');
      timers.delete(id);
      callback();
    },
  };
}

test('settings preference binding registers effects without touching storage', () => {
  const state = fixture();
  assert.deepEqual(state.events, []);
  assert.equal(state.timers.size, 0);
  assert.throws(() => bindHomeSettingsPreferencesRuntime(), TypeError);
  assert.throws(() => fixture({ rejected: true }), TypeError);
  assert.throws(() => bindHomeSettingsPreferencesRuntime({
    app: state.app, environment: {},
  }), TypeError);
});

test('capability checks only storage property access and catches that failure', () => {
  const state = fixture();
  assert.equal(state.available(), true);
  assert.deepEqual(state.events, [['storage']]);
  assert.equal(state.values.size, 0);
  state.failStorage(new Error('storage access'));
  assert.equal(state.available(), false);
  state.failStorage(undefined);
  const callbacks = [];
  bindHomeSettingsPreferencesRuntime({
    app: {
      setSettingsPreferencesHost(...host) { callbacks.push(...host); return true; },
      settingsLocalSaveTimer() {},
    },
    environment: { localStorage: undefined, setTimeout() {}, clearTimeout() {} },
  });
  assert.equal(callbacks[0](), true);
  assert.throws(() => callbacks[1]('florrio_lang'), TypeError);
});

test('storage effects use named properties and leave exceptions observable', () => {
  const state = fixture();
  assert.equal(state.read('florrio_lang'), null);
  state.values.set('florrio_lang', '');
  assert.equal(state.read('florrio_lang'), null);
  state.write('florrio_lang', 'zh_CN');
  assert.equal(state.read('florrio_lang'), 'zh_CN');
  state.remove('florrio_lang');
  assert.equal(state.values.has('florrio_lang'), false);
  assert.deepEqual(state.events, [
    ['storage'], ['read', 'florrio_lang'],
    ['storage'], ['read', 'florrio_lang'],
    ['storage'], ['write', 'florrio_lang', 'zh_CN'],
    ['storage'], ['read', 'florrio_lang'],
    ['storage'], ['remove', 'florrio_lang'],
  ]);
  for (const [fail, invoke] of [
    [state.failRead, () => state.read('florrio_lang')],
    [state.failWrite, () => state.write('florrio_realm', '')],
    [state.failRemove, () => state.remove('florrio_lang')],
  ]) {
    const error = new Error('declared storage failure');
    fail(error);
    assert.throws(invoke, value => value === error);
    fail(undefined);
  }
});

test('timer delivery is asynchronous and forwards every C++ schedule request', () => {
  const state = fixture();
  state.schedule(0);
  state.schedule(17);
  assert.equal(state.delivered(), 0);
  assert.equal(state.timers.size, 2);
  state.fire(1);
  state.fire(2);
  assert.equal(state.delivered(), 2);
  assert.equal(state.timers.size, 0);
  assert.deepEqual(state.events, [
    ['schedule', 0], ['schedule', 17], ['deliver'], ['deliver'],
  ]);
  const error = new Error('declared timer failure');
  state.failTimer(error);
  assert.throws(() => state.schedule(0), value => value === error);
  assert.equal(state.timers.size, 0);
});

test('disposal cancels outstanding saves and ignores captured stale callbacks', () => {
  const state = fixture();
  state.schedule(0);
  state.schedule(0);
  state.fire(1);
  state.runtime.dispose();
  state.runtime.dispose();
  assert.equal(state.timers.size, 0);
  assert.deepEqual(state.events, [
    ['schedule', 0], ['schedule', 0], ['deliver'], ['cancel', 2],
  ]);
  for (const callback of state.callbacks) callback();
  assert.equal(state.delivered(), 1);
  assert.equal(state.available(), false);
  assert.equal(state.read('florrio_settings'), null);
  state.write('florrio_settings', 'ignored');
  state.remove('florrio_lang');
  state.schedule(0);
  assert.equal(state.events.length, 4);
});
