import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import test from 'node:test';

import {
  assertLegacyBrowserTarget,
  legacyBrowserTarget,
} from './legacy-browser-target.mjs';

for (const configuration of ['diagnostic', 'release']) {
  const { directory, options } = legacyBrowserTarget(configuration);
  test(`legacy Emscripten keyboard binding (${configuration})`, options, async () => {
    await assertLegacyBrowserTarget(directory, configuration);
    const originalWindow = Object.getOwnPropertyDescriptor(globalThis, 'window');
    const originalDocument = Object.getOwnPropertyDescriptor(globalThis, 'document');
    class MockEventTarget extends EventTarget {
      addEventListener(type, listener, options = false) {
        return super.addEventListener(type, listener,
          typeof options === 'number' ? Boolean(options) : options);
      }
      removeEventListener(type, listener, options = false) {
        return super.removeEventListener(type, listener,
          typeof options === 'number' ? Boolean(options) : options);
      }
    }
    const windowTarget = new MockEventTarget();
    const documentTarget = new MockEventTarget();
    documentTarget.hidden = false;
    documentTarget.visibilityState = 'visible';
    documentTarget.querySelector = () => null;
    const key = (type, keyCode, options = {}) => {
      const event = new Event(type, { cancelable: true });
      Object.assign(event, {
        keyCode, which: keyCode, charCode: 0, key: '', code: '',
        ctrlKey: false, shiftKey: false, altKey: false, metaKey: false,
        repeat: false, location: 0, ...options,
      });
      windowTarget.dispatchEvent(event);
      assert.equal(event.defaultPrevented, false);
    };
    Object.defineProperty(globalThis, 'window', {
      value: windowTarget, configurable: true,
    });
    Object.defineProperty(globalThis, 'document', {
      value: documentTarget, configurable: true,
    });
    let runtime;
    try {
      // Emscripten's browser event helpers resolve their global event targets
      // while the generated module is evaluated, so install the fixture
      // surfaces before importing the candidate runtime.
      const createRuntime = (await import(
        pathToFileURL(path.join(directory, 'client.mjs')).href)).default;
      runtime = await createRuntime({
        wasmBinary: await readFile(path.join(directory, 'client.wasm')),
      });
      assert.equal(runtime._client_keyboard_attached(), 0);
      runtime._client_keyboard_reset();
      assert.equal(runtime._client_keyboard_dispatch(6, 1), 1);
      assert.equal(runtime._client_keyboard_dispatch(6, 1), 0);
      assert.equal(runtime._client_keyboard_held(6), 1);
      assert.equal(runtime._client_keyboard_pressed(6), 1);
      runtime._client_keyboard_finish_frame();
      assert.equal(runtime._client_keyboard_pressed(6), 0);
      assert.equal(runtime._client_keyboard_held(6), 1);
      runtime._client_keyboard_release_all();
      assert.equal(runtime._client_keyboard_held(6), 0);
      assert.equal(runtime._client_keyboard_released(6), 1);
      assert.equal(runtime._client_keyboard_dispatch(0xffffffff, 1), 0);
      assert.equal(runtime._client_keyboard_held(0xffffffff), 0);
      runtime._client_keyboard_reset();
      assert.equal(runtime._client_keyboard_attach(), 0);
      assert.equal(runtime._client_keyboard_attach(), 0);
      assert.equal(runtime._client_keyboard_attached(), 1);
      for (const [dom, native] of [[67, 6], [88, 27], [90, 29], [27, 41]]) {
        key('keydown', dom);
        assert.equal(runtime._client_keyboard_held(native), 1);
        assert.equal(runtime._client_keyboard_pressed(native), 1);
        runtime._client_keyboard_finish_frame();
        key('keydown', dom, { repeat: true });
        assert.equal(runtime._client_keyboard_pressed(native), 0);
        key('keyup', dom);
        assert.equal(runtime._client_keyboard_held(native), 0);
        assert.equal(runtime._client_keyboard_released(native), 1);
      }
      runtime._client_keyboard_finish_frame();
      key('keydown', 16, { location: 2 });
      assert.equal(runtime._client_keyboard_held(225), 1);
      assert.equal(runtime._client_keyboard_held(229), 0);
      key('keydown', 18, { location: 2 });
      assert.equal(runtime._client_keyboard_alt_held(), 1);
      windowTarget.dispatchEvent(new Event('blur'));
      assert.equal(runtime._client_keyboard_held(225), 0);
      assert.equal(runtime._client_keyboard_released(225), 1);
      assert.equal(runtime._client_keyboard_alt_held(), 0);
      assert.equal(runtime._client_keyboard_released(230), 1);
      assert.equal(runtime._client_keyboard_pressed(230), 1);

      runtime._client_keyboard_finish_frame();
      key('keydown', 67);
      documentTarget.dispatchEvent(new Event('visibilitychange'));
      assert.equal(runtime._client_keyboard_held(6), 1);
      documentTarget.hidden = true;
      documentTarget.visibilityState = 'hidden';
      documentTarget.dispatchEvent(new Event('visibilitychange'));
      assert.equal(runtime._client_keyboard_held(6), 0);
      assert.equal(runtime._client_keyboard_released(6), 1);
      runtime._client_keyboard_finish_frame();
      key('keydown', 0, { key: 'SoftLeft' });
      assert.equal(runtime._client_keyboard_held(271), 1);
      runtime._client_keyboard_detach();
      assert.equal(runtime._client_keyboard_attached(), 0);
      assert.equal(runtime._client_keyboard_released(271), 1);
      runtime._client_keyboard_reset();
      key('keydown', 67);
      assert.equal(runtime._client_keyboard_held(6), 0);
      runtime._client_keyboard_detach();
    } finally {
      runtime?._client_keyboard_detach?.();
      if (originalWindow) Object.defineProperty(globalThis, 'window', originalWindow);
      else delete globalThis.window;
      if (originalDocument) Object.defineProperty(globalThis, 'document', originalDocument);
      else delete globalThis.document;
    }
  });
}
