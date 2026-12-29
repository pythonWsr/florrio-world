import assert from 'node:assert/strict';
import test from 'node:test';
import { createHomeTextRuntime } from '../../client/host/home_text_runtime.mjs';

function fixture(options = {}) {
  const measurements = [];
  const allocations = [];
  const fontLoads = [];
  let metrics = { width: 13.234567890123, fontBoundingBoxAscent: 9.75,
    fontBoundingBoxDescent: 2.125 };
  const context = {
    font: '',
    measureText(text) {
      measurements.push({ text, font: this.font });
      return metrics;
    },
  };
  const canvas = {
    width: 40,
    height: 20,
    getContext(...args) {
      allocations.push(['context', ...args]);
      return context;
    },
  };
  class TextMetrics {}
  TextMetrics.prototype.fontBoundingBoxDescent = 0;
  const document = {
    fonts: {
      load(request) {
        fontLoads.push(request);
        return Promise.resolve([{}]);
      },
    },
  };
  const runtime = createHomeTextRuntime({
    document,
    TextMetrics,
    OffscreenCanvas: null,
    createCanvas(settings) {
      allocations.push(['canvas', settings]);
      return canvas;
    },
    ...options,
  });
  return { runtime, canvas, context, measurements, allocations, fontLoads,
    setMetrics(value) { metrics = value; } };
}

test('width returns the native Number without narrowing, estimates, or caching', () => {
  const { runtime, measurements, setMetrics } = fixture();
  assert.equal(runtime.width('florr.io', 12), 13.234567890123);
  setMetrics({ width: 17.987654321987 });
  assert.equal(runtime.width('florr.io', 12), 17.987654321987);
  assert.deepEqual(measurements, [
    { text: 'florr.io', font: '700 12px Game, Microsoft YaHei, sans-serif' },
    { text: 'florr.io', font: '700 12px Game, Microsoft YaHei, sans-serif' },
  ]);
});

test('font sizes use original signed truncation and 1/2048 pixel quantization', () => {
  const { runtime, measurements } = fixture();
  for (const size of [12.75, 12.345678, -12.345678, 1048576, NaN, Infinity]) {
    runtime.width('x', size);
  }
  assert.deepEqual(measurements.map(value => value.font), [
    '700 12.75px Game, Microsoft YaHei, sans-serif',
    '700 12.34521484375px Game, Microsoft YaHei, sans-serif',
    '700 -12.34521484375px Game, Microsoft YaHei, sans-serif',
    '700 -1048576px Game, Microsoft YaHei, sans-serif',
    '700 0px Game, Microsoft YaHei, sans-serif',
    '700 0px Game, Microsoft YaHei, sans-serif',
  ]);
});

test('the adapter does not normalize, decode, or trim typed strings', () => {
  const { runtime, measurements } = fixture();
  const text = '\uFEFF\u6E38\u620F e\u0301 \u{1F33B}\n ';
  runtime.width(text, 20);
  assert.equal(measurements[0].text, text);
});

test('font bounds use the original sample and return native ascent and descent', () => {
  const { runtime, measurements, setMetrics } = fixture();
  assert.equal(runtime.nativeFontBounds, true);
  assert.deepEqual(runtime.fontBounds(20), { top: -9.75, bottom: 2.125 });
  setMetrics({ fontBoundingBoxAscent: 10.123456789, fontBoundingBoxDescent: 3.987654321 });
  assert.deepEqual(runtime.fontBounds(20), { top: -10.123456789, bottom: 3.987654321 });
  assert.deepEqual(measurements, [
    { text: '0aA-_', font: '700 20px Game, Microsoft YaHei, sans-serif' },
    { text: '0aA-_', font: '700 20px Game, Microsoft YaHei, sans-serif' },
  ]);
});

test('native bounds detection uses the prototype field without probing metrics', () => {
  function TextMetrics() {}
  Object.setPrototypeOf(TextMetrics.prototype, {
    get fontBoundingBoxDescent() { throw new Error('Do not read the prototype value'); },
  });
  const { runtime, measurements } = fixture({ TextMetrics });
  assert.equal(runtime.nativeFontBounds, true);
  assert.deepEqual(measurements, []);
  assert.deepEqual(runtime.fontBounds(10), { top: -9.75, bottom: 2.125 });
});

test('unsupported native bounds return undefined without measuring or JS fallback', () => {
  for (const TextMetrics of [null, {}, function TextMetrics() {}]) {
    const { runtime, measurements } = fixture({ TextMetrics });
    assert.equal(runtime.nativeFontBounds, false);
    assert.equal(runtime.fontBounds(20), undefined);
    assert.deepEqual(measurements, []);
    assert.equal(runtime.width('x', 20), 13.234567890123);
  }
});

test('a descent-only prototype preserves the original capability selector', () => {
  function TextMetrics() {}
  TextMetrics.prototype.fontBoundingBoxDescent = 0;
  const { runtime, setMetrics } = fixture({ TextMetrics });
  setMetrics({ fontBoundingBoxDescent: 2 });
  const bounds = runtime.fontBounds(10);
  assert.equal(Number.isNaN(bounds.top), true);
  assert.equal(bounds.bottom, 2);
});

test('measurement canvas is private, 1x1, and uses a plain 2D context', () => {
  const { canvas, allocations } = fixture();
  assert.equal(canvas.width, 1);
  assert.equal(canvas.height, 1);
  assert.deepEqual(allocations, [
    ['canvas', { width: 1, height: 1, offscreen: false }],
    ['context', '2d'],
  ]);
});

test('OffscreenCanvas is preferred when no canvas factory is supplied', () => {
  const allocations = [];
  class OffscreenCanvas {
    constructor(width, height) { allocations.push(['offscreen', width, height]); }
    getContext(kind) {
      allocations.push(['context', kind]);
      return { measureText: () => ({ width: 1 }) };
    }
  }
  const runtime = createHomeTextRuntime({
    OffscreenCanvas,
    document: { createElement() { throw new Error('Do not create a DOM canvas'); } },
  });
  assert.equal(runtime.width('x', 10), 1);
  assert.deepEqual(allocations, [['offscreen', 1, 1], ['context', '2d']]);
});

test('fallback creates an unattached HTML canvas when OffscreenCanvas is absent', () => {
  const allocations = [];
  const canvas = {
    width: 300,
    height: 150,
    getContext(kind) {
      allocations.push(['context', kind]);
      return { measureText: () => ({ width: 2 }) };
    },
  };
  const runtime = createHomeTextRuntime({
    OffscreenCanvas: null,
    document: {
      createElement(kind) {
        allocations.push(['element', kind]);
        return canvas;
      },
      body: { appendChild() { throw new Error('Do not attach the measurement canvas'); } },
    },
  });
  assert.equal(runtime.width('x', 10), 2);
  assert.equal(canvas.width, 1);
  assert.equal(canvas.height, 1);
  assert.deepEqual(allocations, [['element', 'canvas'], ['context', '2d']]);
});

test('a custom canvas factory receives offscreen availability', () => {
  const { allocations } = fixture({ OffscreenCanvas: class OffscreenCanvas {} });
  assert.deepEqual(allocations[0], ['canvas', { width: 1, height: 1, offscreen: true }]);
});

test('ready waits for the registered Game face once and is idempotent', async () => {
  let finish;
  const requests = [];
  const { runtime, measurements } = fixture({ document: { fonts: {
    load(request) {
      requests.push(request);
      return new Promise(resolve => { finish = resolve; });
    },
  } } });
  const first = runtime.ready();
  assert.equal(runtime.ready(), first);
  await Promise.resolve();
  assert.deepEqual(requests, ['700 48px Game']);
  let complete = false;
  first.then(() => { complete = true; });
  await Promise.resolve();
  assert.equal(complete, false);
  finish([{}]);
  assert.equal(await first, undefined);
  assert.equal(complete, true);
  assert.equal(runtime.ready(), first);
  assert.deepEqual(measurements, []);
});

test('ready preserves font load failures and does not silently retry', async () => {
  const failure = new Error('Font download failed');
  let count = 0;
  const { runtime } = fixture({ document: { fonts: {
    load() { count += 1; return Promise.reject(failure); },
  } } });
  const pending = runtime.ready();
  await assert.rejects(pending, error => error === failure);
  assert.equal(runtime.ready(), pending);
  await assert.rejects(runtime.ready(), error => error === failure);
  assert.equal(count, 1);
});

test('ready converts synchronous font load failure into a rejected Promise', async () => {
  const failure = new Error('Font API failed');
  const { runtime } = fixture({ document: { fonts: {
    load() { throw failure; },
  } } });
  await assert.rejects(runtime.ready(), error => error === failure);
});

test('ready rejects unavailable font loading and unregistered font faces', async () => {
  for (const document of [null, {}, { fonts: {} }]) {
    const { runtime } = fixture({ document });
    await assert.rejects(runtime.ready(), /Font loading is unavailable/);
  }
  const { runtime } = fixture({ document: { fonts: { load: async () => [] } } });
  await assert.rejects(runtime.ready(), /No registered font face matched 700 48px Game/);
});

test('custom font family and load request are passed to their respective browser APIs', async () => {
  const { runtime, measurements, fontLoads } = fixture({
    fontFamily: '"Custom Game", sans-serif',
    fontLoad: '700 48px "Custom Game"',
  });
  runtime.width('x', 15);
  await runtime.ready();
  assert.equal(measurements[0].font, '700 15px "Custom Game", sans-serif');
  assert.deepEqual(fontLoads, ['700 48px "Custom Game"']);
});

test('invalid canvas providers and missing measurement contexts fail explicitly', () => {
  assert.throws(() => createHomeTextRuntime({ createCanvas: false }), /createCanvas/);
  assert.throws(() => createHomeTextRuntime({ fontFamily: 7 }), /font family/);
  assert.throws(() => createHomeTextRuntime({ fontLoad: 7 }), /font load request/);
  assert.throws(() => createHomeTextRuntime({
    OffscreenCanvas: null, document: null,
  }), /measurement canvas is unavailable/);
  for (const canvas of [null, {}, { getContext: () => null },
    { getContext: () => ({}) }]) {
    assert.throws(() => createHomeTextRuntime({
      createCanvas: () => canvas,
    }), /unavailable/);
  }
});

test('typed text and size inputs are checked before calling Canvas', () => {
  const { runtime, measurements } = fixture();
  assert.throws(() => runtime.width(7, 12), /measurement text/);
  assert.throws(() => runtime.width('x', '12'), /font size/);
  assert.throws(() => runtime.fontBounds('12'), /font size/);
  assert.deepEqual(measurements, []);
});
