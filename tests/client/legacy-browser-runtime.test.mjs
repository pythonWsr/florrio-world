import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import test from 'node:test';
import { pathToFileURL } from 'node:url';

import {
  assertLegacyBrowserTarget,
  legacyBrowserTarget,
} from './legacy-browser-target.mjs';

for (const config of ['diagnostic', 'release']) {
  const { directory, options } = legacyBrowserTarget(config);
  await test(`legacy ${config} Emscripten heap bridge owns initialization and text metrics`, options, async () => {
      await assertLegacyBrowserTarget(directory, config);
      const createClient = (await import(pathToFileURL(path.join(directory, 'client.mjs')).href)).default;
      const calls = [];
      const runtime = await createClient({
        wasmBinary: await fs.readFile(path.join(directory, 'client.wasm')),
        clientFontBoundsAvailable: true,
        clientMeasureText(text, size) {
          calls.push({ text, size });
          return {
            width: text.length * size + 0.123456789,
            fontBoundingBoxAscent: size + calls.length,
            fontBoundingBoxDescent: calls.length,
          };
        },
      });
      const setText = (text, size) => {
        const bytes = new TextEncoder().encode(text);
        const pointer = runtime._malloc(bytes.length || 1);
        try {
          runtime.HEAPU8.set(bytes, pointer);
          runtime._client_text_set(pointer, bytes.length, size);
        } finally {
          runtime._free(pointer);
        }
      };
      runtime._client_runtime_reset();
      assert.equal(runtime._home_toolbar_count(), 12);
      assert.equal(runtime._home_toolbar_page(0), 5);
      assert.equal(runtime._home_toolbar_group(0), 1);
      assert.equal(runtime._home_toolbar_category(4), 2);
      assert.equal(runtime._home_toolbar_shortcut_enabled(0), 1);
      assert.equal(runtime._home_toolbar_dynamic_title(0), 1);
      assert.equal(runtime._home_toolbar_title_size(3), 'UI/Settings/Title'.length);
      const toolbarText = runtime._malloc(64);
      try {
        assert.equal(runtime._home_toolbar_title_copy(3, toolbarText, 64),
          'UI/Settings/Title'.length);
        assert.equal(
          new TextDecoder().decode(runtime.HEAPU8.subarray(
            toolbarText, toolbarText + 'UI/Settings/Title'.length)),
          'UI/Settings/Title');
        assert.equal(runtime._home_toolbar_action_url_size(10),
          'https://discord.com/invite/TRMtDSE'.length);
        assert.equal(runtime._home_toolbar_activate(0, 7, 8, 0, 1), 1);
        assert.equal(runtime._home_toolbar_current_page(), 5);
        assert.equal(runtime._home_toolbar_activate(3, 7, 7, 0, 1), 0);
        runtime._home_toolbar_reset();
        assert.equal(runtime._home_toolbar_shortcut_activate(6), 1);
        assert.equal(runtime._home_toolbar_current_page(), 5);
        assert.equal(runtime._home_toolbar_shortcut_activate(6), 1);
        assert.equal(runtime._home_toolbar_current_page(), 0);
        assert.equal(runtime._home_toolbar_shortcut_activate(41), 1);
        assert.equal(runtime._home_toolbar_current_page(), 1);
        const alpha = runtime._home_toolbar_alpha_step(3, 16, 1, 1, 1, 0, 0);
        assert.equal(alpha, 0.19282744824886322);
      } finally {
        runtime._free(toolbarText);
      }
      setText('Ready', 24.123456789);
      const expectedSize = Math.fround(24.123456789);
      const expectedWidth = Math.fround(5 * expectedSize + 0.123456789);
      assert.equal(runtime._client_text_width(), expectedWidth);
      assert.deepEqual(calls.at(-1), { text: 'Ready', size: expectedSize });
      assert.equal(runtime._client_text_width(), expectedWidth);
      assert.equal(calls.length, 2, 'Current host does not cache descriptor widths');
      setText('a\0b\u4e2d', 18);
      assert.equal(runtime._client_text_width(), Math.fround(4 * 18 + 0.123456789));
      assert.equal(calls.at(-1).text, 'a\0b\u4e2d');

      const output = runtime._malloc(8);
      try {
        const before = calls.length;
        runtime._client_font_measure(20, output, output + 4);
        assert.equal(calls.length, before + 1, 'Font bounds share one host measurement');
        assert.deepEqual(calls.at(-1), { text: '0aA-_', size: 20 });
        const top = runtime.HEAPF32[output / 4];
        const bottom = runtime.HEAPF32[output / 4 + 1];
        assert.equal(top, -20 - calls.length);
        assert.equal(bottom, calls.length);
        assert.equal(runtime._client_font_cache_count(), 0);
        runtime._client_font_measure(20, output, output + 4);
        assert.equal(calls.length, before + 2, 'Current host does not cache font bounds');
        assert.equal(runtime._client_font_cache_count(), 0);

        runtime._client_runtime_reset();
        assert.equal(runtime._client_font_cache_count(), 0);
        assert.equal(runtime._client_text_width(), Math.fround(0.123456789));
        assert.equal(calls.at(-1).text, '');
        assert.equal(runtime.HEAPU8.byteLength, 268435456);
      } finally {
        runtime._free(output);
      }

      let fallbackCalls = 0;
      const fallback = await createClient({
        wasmBinary: await fs.readFile(path.join(directory, 'client.wasm')),
        clientFontBoundsAvailable: false,
        clientMeasureText() { ++fallbackCalls; return { width: 0 }; },
      });
      fallback._client_runtime_reset();
      assert.equal(fallback._client_font_top(20), -18);
      assert.equal(fallback._client_font_bottom(20), 4);
      assert.equal(fallbackCalls, 0, 'Fallback metrics do not call the host');

      let decodedText;
      const decoding = await createClient({
        wasmBinary: await fs.readFile(path.join(directory, 'client.wasm')),
        clientFontBoundsAvailable: false,
        clientMeasureText(text) {
          decodedText = text;
          return { width: text.length };
        },
      });
      const decoders = [];
      const NativeTextDecoder = globalThis.TextDecoder;
      const threshold = 10 * 1024 * 1024;
      const textPointer = decoding._malloc(threshold);
      globalThis.TextDecoder = class extends NativeTextDecoder {
        constructor(...args) {
          super(...args);
          this.lengths = [];
          decoders.push(this);
        }
        decode(bytes, ...args) {
          this.lengths.push(bytes.byteLength);
          return super.decode(bytes, ...args);
        }
      };
      try {
        decoding.HEAPU8.fill(97, textPointer, textPointer + threshold);
        const measure = length => {
          decoding._client_text_set(textPointer, length, 20);
          return decoding._client_text_width();
        };
        assert.equal(measure(threshold), threshold);
        assert.equal(measure(0), 0);
        assert.equal(decoders.length, 1, 'The exact byte threshold retains its decoder');
        assert.equal(measure(1), 1);
        assert.equal(decoders.length, 2, 'Only exceeding the threshold replaces the decoder');
        assert.deepEqual(decoders[0].lengths, [threshold, 0]);
        assert.deepEqual(decoders[1].lengths, [1]);
        assert.equal(measure(threshold), threshold);
        assert.equal(decoders.length, 2, 'Renewal resets the cumulative byte count');
        decoding._client_runtime_reset();
        assert.equal(measure(0), 0);
        assert.equal(decoders.length, 2, 'Semantic reset does not recreate the JS host');
        assert.equal(measure(1), 1);
        assert.equal(decoders.length, 3);
        decoding.HEAPU8.set([0xef, 0xbb, 0xbf, 97, 0, 0xe4, 0xb8, 0xad, 0xff],
          textPointer);
        assert.equal(measure(9), 4);
        assert.equal(decodedText, 'a\0\u4e2d\ufffd',
          'The standard decoder preserves NUL, BOM handling, and invalid-byte replacement');
      } finally {
        globalThis.TextDecoder = NativeTextDecoder;
        decoding._free(textPointer);
      }

      const savedGlobals = Object.fromEntries(
        ['OffscreenCanvas', 'document', 'TextMetrics'].map(name =>
          [name, Object.getOwnPropertyDescriptor(globalThis, name)]));
      const contexts = [];
      const htmlCanvas = {
        width: 300,
        height: 150,
        getContext(kind) {
          assert.equal(kind, '2d');
          return contextFor(this);
        },
      };
      const contextFor = canvas => {
        const context = {
          canvas,
          font: '',
          measureText(text) { return { width: text.length + 0.25 }; },
        };
        contexts.push(context);
        return context;
      };
      try {
        for (const surface of ['offscreen', 'html']) {
          let createdElements = 0;
          globalThis.OffscreenCanvas = surface === 'offscreen' ? class {
            constructor(width, height) {
              assert.equal(width, 1);
              assert.equal(height, 1);
            }
            getContext(kind) {
              assert.equal(kind, '2d');
              return contextFor(this);
            }
          } : undefined;
          globalThis.document = {
            createElement(name) {
              ++createdElements;
              assert.equal(name, 'canvas');
              return htmlCanvas;
            },
          };
          globalThis.TextMetrics = undefined;
          const hosted = await createClient({
            wasmBinary: await fs.readFile(path.join(directory, 'client.wasm')),
          });
          const pointer = hosted._malloc(1);
          try {
            hosted.HEAPU8[pointer] = 65;
            hosted._client_text_set(pointer, 1, 20.1251);
            assert.equal(hosted._client_text_width(), 1.25);
            assert.equal(contexts.at(-1).font,
              '700 20.125px Game, Microsoft YaHei, sans-serif');
            assert.equal(createdElements, surface === 'html' ? 1 : 0);
            assert.equal(htmlCanvas.width, 300);
            assert.equal(htmlCanvas.height, 150);
            assert.equal(hosted._client_font_top(20), -18);
          } finally {
            hosted._free(pointer);
          }
        }
      } finally {
        for (const [name, descriptor] of Object.entries(savedGlobals)) {
          if (descriptor) Object.defineProperty(globalThis, name, descriptor);
          else delete globalThis[name];
        }
      }
  });
}
