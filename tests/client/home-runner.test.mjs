import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { after, before, test } from 'node:test';
import { pathToFileURL } from 'node:url';

let startHome;
let directory;

before(async () => {
  directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-home-runner-'));
  const source = new URL('../../client/browser/home_runner.mjs', import.meta.url);
  await fs.copyFile(source, path.join(directory, 'home_runner.mjs'));
  await fs.writeFile(path.join(directory, 'client.mjs'), 'export default null;\n');
  await fs.writeFile(path.join(directory, 'home_canvas_runtime.mjs'),
    'export const createHomeCanvasRuntime = null;\n');
  await fs.writeFile(path.join(directory, 'home_text_runtime.mjs'),
    'export const createHomeTextRuntime = null;\n');
  await fs.copyFile(new URL('../../client/host/home_io_runtime.mjs', import.meta.url),
    path.join(directory, 'home_io_runtime.mjs'));
  await fs.copyFile(new URL('../../client/host/home_nickname_input_runtime.mjs', import.meta.url),
    path.join(directory, 'home_nickname_input_runtime.mjs'));
  await fs.copyFile(new URL('../../client/host/home_passkey_runtime.mjs', import.meta.url),
    path.join(directory, 'home_passkey_runtime.mjs'));
  await fs.copyFile(new URL('../../client/host/home_settings_preferences_runtime.mjs', import.meta.url),
    path.join(directory, 'home_settings_preferences_runtime.mjs'));
  ({ startHome } = await import(pathToFileURL(path.join(directory, 'home_runner.mjs'))));
});

after(async () => {
  if (directory) await fs.rm(directory, { recursive: true, force: true });
});

class Surface extends EventTarget {
  constructor() {
    super();
    this.dataset = {};
  }
  getBoundingClientRect() {
    return { left: 0, top: 0, width: this.environment?.innerWidth ?? 390,
      height: this.environment?.innerHeight ?? 844 };
  }
  focus() {}
}

function fixture() {
  const environment = new EventTarget();
  environment.document = new EventTarget();
  environment.navigator = { userAgent: 'iPhone Mobile' };
  environment.innerWidth = 390;
  environment.innerHeight = 844;
  environment.devicePixelRatio = 3;
  environment.performance = { now: () => 100 };
  environment.Date = { now: () => 100 };
  const pending = new Map();
  let next = 1;
  environment.requestAnimationFrame = callback => {
    const id = next++;
    pending.set(id, callback);
    return id;
  };
  environment.cancelAnimationFrame = id => pending.delete(id);
  const events = [];
  const canvas = new Surface();
  canvas.environment = environment;
  const inputContainer = { dataset: {} };
  environment.document.getElementById = () => inputContainer;
  const app = {
    setTextHost(width, bounds) {
      assert.equal(width('text', 18), 40);
      assert.equal(bounds(18), undefined);
      return true;
    },
    setClockHost(read, preferred) {
      assert.equal(typeof read, 'function');
      this.clock = read;
      this.preferredClockAvailable = preferred;
      return true;
    },
    setOpenUrlHost(open) {
      assert.equal(typeof open, 'function');
      return true;
    },
    setSettingsPreferencesHost(...callbacks) {
      assert.equal(callbacks.length, 5);
      return true;
    },
    settingsLocalSaveTimer() {},
    configureBrowser(...args) { events.push(['configure-browser', ...args]); },
    browserViewport(...args) { events.push(['browser-viewport', ...args]); },
    resize(...args) { events.push(['resize', ...args]); },
    start(...args) { events.push(['start', ...args]); return true; },
    frame(...args) { events.push(['frame', ...args]); return true; },
    pointer(...args) { events.push(['pointer', ...args]); },
    key(...args) { events.push(['key', ...args]); },
    blur() { events.push(['blur']); },
    snapshot() { return { frames: 1 }; },
    dispose() { events.push(['dispose']); },
    delete() { events.push(['delete']); },
  };
  const runtime = {
    createHomeApplication: () => app,
    UiDevice: { desktop: 0, phone: 1, tablet: 2 },
    KeyLocation: { standard: 0, left: 1, right: 2, keypad: 3 },
  };
  const renderer = {
    consume() {},
    async idle() { events.push(['idle']); },
    dispose() { events.push(['renderer-dispose']); },
  };
  const text = {
    async ready() { events.push(['font-ready']); },
    width() { return 40; },
    fontBounds() {},
  };
  return {
    events, pending, environment, canvas, inputContainer, app, text, runtime, renderer,
    options: { canvas, environment, runtimeFactory: async () => runtime,
      rendererFactory: () => renderer, textRuntimeFactory: () => text,
      nicknameInputRuntimeFactory: () => ({
        dispose() { events.push(['input-dispose']); },
      }),
      passkeyRuntimeFactory: () => ({ dispose() {} }),
      settingsPreferencesRuntimeFactory: () => ({ dispose() {} }) },
  };
}

function pointerEvent(type, fields) {
  const event = new Event(type);
  Object.assign(event, fields);
  return event;
}

test('runner draws its first frame before scheduling exactly one animation', async () => {
  const state = fixture();
  const home = await startHome(state.options);
  assert.equal(state.app.preferredClockAvailable, false);
  assert.deepEqual(state.events.slice(0, 6), [
    ['font-ready'],
    ['configure-browser', '', true, false, false],
    ['browser-viewport', 390, 844],
    ['resize', 2532, 1170, 1],
    ['pointer', -3, -3, false, false, false, false],
    ['start', 100, 100],
  ]);
  assert.equal(state.pending.size, 1);
  const [id, callback] = [...state.pending][0];
  state.pending.delete(id);
  callback(116);
  assert.equal(state.pending.size, 1);
  assert.deepEqual(state.events.at(-1), ['frame', 100]);
  home.dispose();
  home.dispose();
  assert.equal(state.pending.size, 0);
  assert.deepEqual(state.events.slice(-4), [
    ['dispose'], ['input-dispose'], ['delete'], ['renderer-dispose'],
  ]);
});

test('runner forwards typed DOM input and recomputes DPR on the next frame', async () => {
  const state = fixture();
  const home = await startHome(state.options);
  state.canvas.dispatchEvent(pointerEvent('pointerdown',
    { clientX: 20, clientY: 30, button: 0 }));
  state.environment.dispatchEvent(pointerEvent('pointerup',
    { clientX: 20, clientY: 30, button: 0 }));
  state.environment.devicePixelRatio = 2;
  const [id, callback] = [...state.pending][0];
  state.pending.delete(id);
  callback(116);
  assert(state.events.some(event => event[0] === 'resize' &&
    event[1] === 1688 && event[2] === 780));
  assert.deepEqual(state.events.at(-2), ['pointer', 60, 740, false, true, true, false]);
  state.environment.dispatchEvent(pointerEvent('keydown',
    { keyCode: 27, location: 0, key: 'Escape' }));
  assert.deepEqual(state.events.at(-1), ['key', 27, 0, 'Escape', true]);
  state.environment.dispatchEvent(new Event('blur'));
  assert.deepEqual(state.events.at(-1), ['blur']);
  home.dispose();
  const count = state.events.length;
  state.environment.dispatchEvent(new Event('blur'));
  assert.equal(state.events.length, count);
});

test('runner uses the original fake-landscape phone canvas and pointer transform', async () => {
  const state = fixture();
  const home = await startHome(state.options);
  assert.equal(state.canvas.dataset.fakeLandscape, 'true');
  assert.deepEqual(state.events.find(event => event[0] === 'resize'),
    ['resize', 2532, 1170, 1]);
  state.canvas.dispatchEvent(pointerEvent('pointerdown',
    { clientX: 20, clientY: 30, button: 0 }));
  const [id, callback] = [...state.pending][0];
  state.pending.delete(id);
  callback(116);
  const pointer = state.events.at(-2);
  assert.deepEqual(pointer, ['pointer', 90, 1110, true, true, false, false]);
  home.dispose();
});

test('runner changes both native-input and canvas orientation on the next frame', async () => {
  const state = fixture();
  const home = await startHome(state.options);
  assert.equal(state.inputContainer.dataset.fakeLandscape, 'true');
  state.environment.innerWidth = 844;
  state.environment.innerHeight = 390;
  let [id, callback] = [...state.pending][0];
  state.pending.delete(id);
  callback(116);
  assert.equal(state.canvas.dataset.fakeLandscape, 'false');
  assert.equal(state.inputContainer.dataset.fakeLandscape, 'false');
  assert(state.events.some(event =>
    event[0] === 'browser-viewport' && event[1] === 844 && event[2] === 390));
  state.canvas.dispatchEvent(pointerEvent('pointerdown',
    { clientX: 20, clientY: 30, button: 0 }));
  [id, callback] = [...state.pending][0];
  state.pending.delete(id);
  callback(132);
  assert.deepEqual(state.events.at(-2),
    ['pointer', 60, 90, true, true, false, false]);
  home.dispose();
});

test('font loading completes before runtime creation and any animation', async () => {
  const state = fixture();
  let resolve;
  const readiness = new Promise(ready => { resolve = ready; });
  state.text.ready = () => readiness;
  const create = state.options.runtimeFactory;
  let runtimeCreated = false;
  state.options.runtimeFactory = async options => {
    runtimeCreated = true;
    return create(options);
  };
  const starting = startHome(state.options);
  await Promise.resolve();
  assert.equal(runtimeCreated, false);
  assert.equal(state.pending.size, 0);
  resolve();
  const home = await starting;
  assert.equal(runtimeCreated, true);
  assert.equal(state.pending.size, 1);
  home.dispose();
});

test('font errors reject startup without a runtime or animation', async () => {
  const state = fixture();
  state.text.ready = async () => { throw new Error('font unavailable'); };
  state.options.runtimeFactory = async () => {
    assert.fail('runtime created before the font was ready');
  };
  await assert.rejects(startHome(state.options), /font unavailable/);
  assert.equal(state.pending.size, 0);
});

test('a rejected text host releases the candidate and renderer', async () => {
  const state = fixture();
  state.app.setTextHost = () => false;
  await assert.rejects(startHome(state.options), /text host rejected/);
  assert.deepEqual(state.events.slice(-3), [
    ['dispose'], ['delete'], ['renderer-dispose'],
  ]);
  assert.equal(state.pending.size, 0);
});

test('a rejected clock host releases the application before input or scheduling', async () => {
  const state = fixture();
  state.app.setClockHost = () => false;
  await assert.rejects(startHome(state.options), /clock host rejected/);
  assert.deepEqual(state.events.slice(-3), [
    ['dispose'], ['delete'], ['renderer-dispose'],
  ]);
  assert.equal(state.pending.size, 0);
});

test('frame entry and native render clock are distinct from the animation timestamp', async () => {
  const state = fixture();
  const samples = [100, 101, 200, 201];
  state.environment.Date.now = () => {
    assert(samples.length > 0);
    return samples.shift();
  };
  state.app.frame = function(entry) {
    state.events.push(['frame', entry]);
    state.events.push(['render-clock', this.clock()]);
    return true;
  };
  const home = await startHome(state.options);
  assert.deepEqual(state.events.find(event => event[0] === 'start'), ['start', 100, 101]);
  const [id, callback] = [...state.pending][0];
  state.pending.delete(id);
  callback(12345);
  assert.deepEqual(state.events.slice(-2), [['frame', 200], ['render-clock', 201]]);
  assert.equal(samples.length, 0);
  home.dispose();
});

test('the browser clock source is selected once and retains the native Date fallback', async () => {
  const state = fixture();
  state.environment.performance = undefined;
  state.environment.Date = { now: () => 456 };
  const home = await startHome(state.options);
  assert.equal(state.app.preferredClockAvailable, false);
  assert.deepEqual(state.events.find(event => event[0] === 'start'), ['start', 456, 456]);
  state.environment.performance = { now: () => assert.fail('Clock source changed') };
  assert.equal(state.app.clock(), 456);
  const [id, callback] = [...state.pending][0];
  state.pending.delete(id);
  callback(789);
  assert.deepEqual(state.events.at(-1), ['frame', 456]);
  home.dispose();
});

test('the integer-valued browser probe does not replace function coercion with truthiness', async () => {
  const state = fixture();
  state.environment.performance.now = () => assert.fail('Unexpected preferred clock');
  state.environment.Date.now = () => 678;
  const home = await startHome(state.options);
  assert.equal(state.app.preferredClockAvailable, false);
  assert.deepEqual(state.events.find(event => event[0] === 'start'), ['start', 678, 678]);
  home.dispose();
});

test('a nonzero integer probe still uses the preferred browser source', async () => {
  const state = fixture();
  state.environment.performance.now = () => 321;
  state.environment.performance.now.valueOf = () => 1;
  state.environment.Date.now = () => assert.fail('Unexpected fallback clock');
  const home = await startHome(state.options);
  assert.equal(state.app.preferredClockAvailable, true);
  assert.deepEqual(state.events.find(event => event[0] === 'start'), ['start', 321, 321]);
  home.dispose();
});

function assertDetached(state) {
  const count = state.events.length;
  state.canvas.dispatchEvent(pointerEvent('pointerdown',
    { clientX: 20, clientY: 30, button: 0 }));
  state.environment.dispatchEvent(pointerEvent('pointerup',
    { clientX: 20, clientY: 30, button: 0 }));
  state.environment.dispatchEvent(pointerEvent('keydown',
    { keyCode: 27, location: 0, key: 'Escape' }));
  state.environment.dispatchEvent(new Event('blur'));
  state.environment.document.hidden = true;
  state.environment.document.dispatchEvent(new Event('visibilitychange'));
  assert.equal(state.events.length, count);
  assert.equal(state.pending.size, 0);
}

test('application construction failure releases the renderer', async () => {
  const state = fixture();
  state.runtime.createHomeApplication = () => { throw new Error('constructor failed'); };
  await assert.rejects(startHome(state.options), /constructor failed/);
  assert.deepEqual(state.events, [['font-ready'], ['renderer-dispose']]);
  assertDetached(state);
});

test('input binding failure releases the application without starting a loop', async () => {
  const state = fixture();
  state.options.nicknameInputRuntimeFactory = () => {
    throw new Error('input unavailable');
  };
  await assert.rejects(startHome(state.options), /input unavailable/);
  assert.deepEqual(state.events.slice(-3),
    [['dispose'], ['delete'], ['renderer-dispose']]);
  assertDetached(state);
});

test('startup rejection and missing surface detach listeners and release native input', async () => {
  for (const missingSurface of [false, true]) {
    const state = fixture();
    if (missingSurface) {
      state.canvas.getBoundingClientRect = () => ({ width: 0, height: 0 });
    } else state.app.start = () => false;
    await assert.rejects(startHome(state.options),
      missingSurface ? /canvas has no extent/ : /startup rejected/);
    assert.deepEqual(state.events.slice(-4),
      [['dispose'], ['input-dispose'], ['delete'], ['renderer-dispose']]);
    assertDetached(state);
  }
});

test('I/O startup exceptions cancel the scheduled loop and dispose every acquired owner', async () => {
  for (const throwsOnStart of [false, true]) {
    const state = fixture();
    state.options.ioRuntimeFactory = () => {
      if (!throwsOnStart) throw new Error('I/O construction failed');
      return {
        start() { throw new Error('I/O startup failed'); },
        dispose() { state.events.push(['io-dispose']); },
      };
    };
    await assert.rejects(startHome(state.options), /I\/O .* failed/);
    assert.deepEqual(state.events.slice(throwsOnStart ? -5 : -4), [
      ...(throwsOnStart ? [['io-dispose']] : []),
      ['dispose'], ['input-dispose'], ['delete'], ['renderer-dispose'],
    ]);
    assertDetached(state);
  }
});

test('a rejected later frame releases owners without scheduling another callback', async () => {
  const state = fixture();
  const home = await startHome(state.options);
  state.app.frame = () => false;
  const [id, callback] = [...state.pending][0];
  state.pending.delete(id);
  assert.throws(() => callback(116), /frame rejected/);
  assert.deepEqual(state.events.slice(-4),
    [['dispose'], ['input-dispose'], ['delete'], ['renderer-dispose']]);
  home.dispose();
  assertDetached(state);
});

test('a failing disposer cannot prevent input, Embind and renderer cleanup', async () => {
  const state = fixture();
  const home = await startHome(state.options);
  state.app.dispose = () => { throw new Error('native disposal failed'); };
  assert.throws(() => home.dispose(), error => {
    assert(error instanceof AggregateError);
    assert.match(error.errors[0].message, /native disposal failed/);
    return true;
  });
  assert.deepEqual(state.events.slice(-3),
    [['input-dispose'], ['delete'], ['renderer-dispose']]);
  home.dispose();
  assertDetached(state);
});

test('Passkey host binds before startup and is disposed before deleting its native owner', async () => {
  const state = fixture();
  state.options.passkeyRuntimeFactory = options => {
    assert.equal(options.app, state.app);
    assert.equal(options.environment, state.environment);
    assert.equal(state.events.some(event => event[0] === 'start'), false);
    state.events.push(['passkey-bind']);
    return { dispose() { state.events.push(['passkey-dispose']); } };
  };
  const home = await startHome(state.options);
  home.dispose();
  const labels = state.events.map(event => event[0]);
  assert(labels.indexOf('passkey-bind') < labels.indexOf('start'));
  assert(labels.indexOf('passkey-dispose') < labels.indexOf('dispose'));
  assert(labels.indexOf('dispose') < labels.indexOf('delete'));
  assertDetached(state);
});

test('Passkey binding failure releases acquired input and renderer owners', async () => {
  const state = fixture();
  state.options.passkeyRuntimeFactory = () => {
    throw new Error('Passkey host rejected');
  };
  await assert.rejects(startHome(state.options), /Passkey host rejected/);
  assert.deepEqual(state.events.slice(-4),
    [['dispose'], ['input-dispose'], ['delete'], ['renderer-dispose']]);
  assertDetached(state);
});

test('runner pumps deferred native owner changes only after a successful frame', async () => {
  const state = fixture();
  state.options.ioRuntimeFactory = () => ({
    start() {},
    pump() { state.events.push(['io-pump']); },
    dispose() {},
  });
  const home = await startHome(state.options);
  assert.equal(state.events.some(event => event[0] === 'io-pump'), false);
  let [id, callback] = [...state.pending][0];
  state.pending.delete(id);
  callback(116);
  assert.deepEqual(state.events.slice(-2), [['frame', 100], ['io-pump']]);
  state.app.frame = () => false;
  [id, callback] = [...state.pending][0];
  state.pending.delete(id);
  assert.throws(() => callback(132), /frame rejected/);
  assert.equal(state.events.filter(event => event[0] === 'io-pump').length, 1);
  home.dispose();
  assertDetached(state);
});
