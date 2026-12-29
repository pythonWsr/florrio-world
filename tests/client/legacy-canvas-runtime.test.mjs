import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import test from 'node:test';
import {
  assertLegacyBrowserTarget,
  legacyBrowserTarget,
} from './legacy-browser-target.mjs';

const hash = bytes => createHash('sha256').update(bytes).digest('hex');

for (const configuration of ['diagnostic', 'release']) {
  const { directory, options } = legacyBrowserTarget(configuration);
  test(`legacy ${configuration} heap commands use the original canvas consumer`, options, async () => {
    await assertLegacyBrowserTarget(directory, configuration);
    const saved = new Map(['document', 'window', 'Image'].map(name =>
      [name, Object.getOwnPropertyDescriptor(globalThis, name)]));
    const originalError = console.error;
    try {
      const manifest = JSON.parse(await fs.readFile(path.join(directory, 'manifest.json'), 'utf8'));
      const moduleBytes = await fs.readFile(path.join(directory, 'canvas-host.mjs'));
      const bridgeBytes = await fs.readFile(path.join(directory, 'canvas-runtime.mjs'));
      assert.equal(manifest.canvasHost.module.sha256, hash(moduleBytes));
      assert.equal(manifest.canvasHost.bridge.sha256, hash(bridgeBytes));
      const { default: createRuntime } = await import(pathToFileURL(path.join(directory, 'client.mjs')));
      const { bindCanvasRuntime, originalCanvasIdentity } = await import(
        pathToFileURL(path.join(directory, 'canvas-host.mjs')));
      assert.equal(originalCanvasIdentity.jsSha256, manifest.canvasHost.jsSha256);
      const runtime = await createRuntime({
        wasmBinary: await fs.readFile(path.join(directory, 'client.wasm')),
      });
      runtime._client_runtime_reset();
      const events = [];
      const canvases = new Map();
      const canvas = id => {
        const value = { width: 160, height: 90 };
        const context = {
          canvas: value,
          fillRect(...args) { events.push(['rect', id, this.fillStyle, ...args]); },
          fillText(...args) { events.push(['text', id, ...args]); },
        };
        value.getContext = (kind, options) => {
          events.push(['context', id, kind, options]);
          return context;
        };
        canvases.set(id, value);
        return value;
      };
      const root = canvas('root');
      canvas('other');
      const images = [];
      const blobs = [];
      const revoked = [];
      const errors = [];
      console.error = (...args) => errors.push(args);
      globalThis.document = { getElementById: id => canvases.get(id) };
      globalThis.window = { URL: {
        createObjectURL(blob) {
          blobs.push(blob);
          return `blob:canvas-fixture-${blobs.length}`;
        },
        revokeObjectURL(url) { revoked.push(url); },
      } };
      globalThis.Image = class {
        constructor() {
          this.width = 13;
          this.height = 17;
          images.push(this);
        }
      };
      let consumer;
      const callbacks = {
        flushPending() {
          events.push(['flush-pending']);
          consumer.flushCommands();
        },
        contextLost(id) { events.push(['lost', id]); },
        contextRestored(id) { events.push(['restored', id]); },
        imageLoaded(...args) { events.push(['loaded', ...args]); },
      };
      assert.throws(() => bindCanvasRuntime(runtime, {}), /flushPending/);
      consumer = bindCanvasRuntime(runtime, callbacks);
      const withBytes = (bytes, use) => {
        const pointer = runtime._malloc(bytes.length || 1);
        assert(pointer);
        try {
          runtime.HEAPU8.set(bytes, pointer);
          return use(pointer, bytes.length);
        } finally {
          runtime._free(pointer);
        }
      };
      const withText = (text, use) => withBytes(Buffer.from(text), use);
      const allocateCanvas = id => withText(id, (pointer, length) =>
        runtime._canvas_create_surface_from_element(pointer, length, 1));
      const loadImage = (source, embedded = Buffer.alloc(0)) =>
        withText(source, (pointer, length) =>
          withBytes(embedded, (data, size) =>
            runtime._canvas_load_image(pointer, length, data, size)));

      const contextId = allocateCanvas('root');
      runtime._canvas_set_fill_color(contextId, 23, 127, 251);
      runtime._canvas_fill_rect(contextId, 1.25, 2.5, 30.75, 40.125);
      withText('Ready', (pointer, length) =>
        runtime._canvas_fill_text(contextId, pointer, length, 8.25, 9.5));
      assert(runtime._canvas_command_data() > 0, 'The command span is not heap-relative zero');
      const length = runtime._canvas_command_size();
      assert.equal(consumer.flushCommands(), length);
      assert.equal(runtime._canvas_command_size(), 0);
      assert.deepEqual(events, [
        ['context', 'root', '2d', { alpha: true, willReadFrequently: false }],
        ['rect', 'root', '#177FFB', 1.25, 2.5, 30.75, 40.125],
        ['text', 'root', 'Ready', 8.25, 9.5],
      ]);
      assert.equal(root.oncontextlost, undefined, 'Opcode53 does not install loss callbacks');
      assert.equal(root.oncontextrestored, undefined);
      const second = allocateCanvas('other');
      assert.notEqual(second, contextId, 'Flushing preserves resource allocation state');
      consumer.flushCommands();
      runtime._canvas_release_surface(contextId);
      consumer.flushCommands();
      assert.equal(root.width, 0);
      assert.equal(root.height, 0);
      assert.equal(allocateCanvas('root'), contextId, 'A released surface id is reused');
      consumer.flushCommands();

      const svg = Buffer.from('<svg xmlns="http://www.w3.org/2000/svg" width="13" height="17"/>');
      const imageId = loadImage('static/fixture.svg', svg);
      consumer.flushCommands();
      assert.equal(blobs.length, 1);
      assert.equal(blobs[0].type, 'image/svg+xml');
      assert.deepEqual(Buffer.from(await blobs[0].arrayBuffer()), svg);
      assert.equal(images[0].src, 'blob:canvas-fixture-1');
      const staleLoad = images[0].onload;
      events.length = 0;
      runtime._canvas_fill_rect(second, 3, 4, 5, 6);
      images[0].onload();
      assert.deepEqual(events, [
        ['flush-pending'],
        ['rect', 'other', undefined, 3, 4, 5, 6],
        ['loaded', imageId, 13, 17],
      ]);
      runtime._canvas_release_image(imageId);
      consumer.flushCommands();
      assert.deepEqual(revoked, ['blob:canvas-fixture-1']);
      assert.equal(images[0].onload, null);
      assert.equal(images[0].onerror, null);
      events.length = 0;
      staleLoad();
      assert.deepEqual(events, [['flush-pending']], 'A stale image must not notify a new owner');

      assert.equal(loadImage('fixture.png'), imageId);
      consumer.flushCommands();
      assert.equal(images[1].src, 'fixture.png');
      assert.equal(blobs.length, 1, 'Nonstatic sources are not converted to blob URLs');
      events.length = 0;
      staleLoad();
      assert.deepEqual(events, [['flush-pending']], 'Image id reuse rejects the old load');
      images[1].onerror();
      assert.deepEqual(errors, [['Failed to load image fixture.png']]);
      assert(!events.some(value => value[0] === 'loaded'), 'Errors do not report successful loads');
      images[1].onload();
      assert.deepEqual(events.at(-1), ['loaded', imageId, 13, 17]);
      runtime._canvas_release_image(imageId);
      consumer.flushCommands();
      assert.deepEqual(revoked, ['blob:canvas-fixture-1']);
      const binary = Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]);
      loadImage('static/fixture.png', binary);
      consumer.flushCommands();
      assert.equal(blobs[1].type, 'application/octet-binary');
      assert.deepEqual(Buffer.from(await blobs[1].arrayBuffer()), binary);

      const batchStart = images.length;
      const firstBatchId = loadImage('first.png');
      const secondBatchId = loadImage('second.png');
      consumer.flushCommands();
      events.length = 0;
      images[batchStart].onload();
      assert.deepEqual(events, [['flush-pending']],
        'Original Hd shares its function-scoped image variable within one batch');
      images[batchStart + 1].onload();
      assert.deepEqual(events.at(-1), ['loaded', secondBatchId, 13, 17]);
      assert.notEqual(firstBatchId, secondBatchId);
      runtime._canvas_release_image(firstBatchId);
      runtime._canvas_release_image(secondBatchId);
      consumer.flushCommands();

      for (const [pointer, count] of [[-1, 0], [0, -1], [0.5, 1],
        [runtime.HEAPU8.length, 1], [0, NaN]]) {
        assert.throws(() => consumer.flush(pointer, count), /outside Emscripten memory/);
      }
      const slicedHeap = bindCanvasRuntime({
        ...runtime, HEAPU8: runtime.HEAPU8.subarray(1),
      }, callbacks);
      assert.throws(() => slicedHeap.flush(0, 0), /complete Emscripten heap/);
      allocateCanvas('missing');
      const pending = runtime._canvas_command_size();
      assert.throws(() => consumer.flushCommands(), /CanvasAllocFromElement: bad id missing/);
      assert.equal(runtime._canvas_command_size(), pending,
        'A failed consumer does not discard its unconsumed stream');
      runtime._canvas_clear();
    } finally {
      console.error = originalError;
      for (const [name, descriptor] of saved) {
        if (descriptor) Object.defineProperty(globalThis, name, descriptor);
        else delete globalThis[name];
      }
    }
  });
}
