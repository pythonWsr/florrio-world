import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import test from 'node:test';

import { bindSocketRuntime } from '../../client/host/socket_runtime.mjs';
import {
  assertLegacyBrowserTarget,
  legacyBrowserTarget,
} from './legacy-browser-target.mjs';

class FakeSocket {
  static instances = [];

  constructor(address) {
    this.requestedUrl = String(address);
    this.url = this.requestedUrl.includes('mismatch')
      ? 'wss://other.example/socket'
      : this.requestedUrl;
    this.readyState = 0;
    this.binaryType = '';
    this.sent = [];
    this.closeCount = 0;
    this.throwOnSend = false;
    FakeSocket.instances.push(this);
  }

  open() {
    this.readyState = 1;
    this.onopen?.();
  }

  error() {
    this.onerror?.();
  }

  closeEvent() {
    this.readyState = 3;
    this.onclose?.();
  }

  close() {
    ++this.closeCount;
    this.readyState = 3;
  }

  message(bytes) {
    const owned = bytes instanceof Uint8Array ? bytes.slice() : new Uint8Array(bytes);
    this.onmessage?.({ data: owned.buffer });
  }

  send(bytes) {
    if (this.throwOnSend) throw new Error('fake send failure');
    this.sent.push(new Uint8Array(bytes).slice());
  }
}

for (const configuration of ['diagnostic', 'release']) {
  const { directory, options } = legacyBrowserTarget(configuration);
  await test(`legacy Emscripten socket binding (${configuration})`, options, async () => {
    await assertLegacyBrowserTarget(directory, configuration);
    const createRuntime = (await import(pathToFileURL(
      path.join(directory, 'client.mjs')).href)).default;
    const runtime = await createRuntime({
      wasmBinary: await readFile(path.join(directory, 'client.wasm')),
    });
    assert.throws(() => bindSocketRuntime(runtime), /Missing socket wake callback/);
    assert.throws(() => bindSocketRuntime(runtime, { wake() {} }),
      /Missing socket hostname mismatch callback/);
    assert.throws(() => bindSocketRuntime(runtime, {
      wake() {}, hostnameMismatch() {}, WebSocketConstructor: {},
    }), /Invalid WebSocket constructor/);
    assert.throws(() => runtime._client_socket_open(0, 0),
      /Missing socket wake callback/);
    const originalMalloc = runtime._malloc;
    const originalFree = runtime._free;
    const allocations = [];
    const frees = [];
    const live = new Map();
    runtime._malloc = length => {
      const pointer = originalMalloc(length);
      allocations.push({ pointer, length });
      if (pointer) {
        assert.equal(live.has(pointer), false, 'allocation is not already owned');
        live.set(pointer, length);
      }
      return pointer;
    };
    runtime._free = pointer => {
      frees.push(pointer);
      if (pointer) {
        assert.equal(live.delete(pointer), true, 'each allocation is freed once');
      }
      return originalFree(pointer);
    };
    const previous = {
      wake() {},
      mismatch() {},
      constructor: class PreviousSocket {},
    };
    runtime.clientSocketWake = previous.wake;
    runtime.clientSocketHostnameMismatch = previous.mismatch;
    runtime.clientSocketWebSocketConstructor = previous.constructor;
    const start = FakeSocket.instances.length;
    const handles = new Set();
    const wakeQueues = [];
    const mismatches = [];
    const api = bindSocketRuntime(runtime, {
      wake: () => wakeQueues.push(FakeSocket.instances.slice(start)
        .filter(socket => Array.isArray(socket.zh))
        .map(socket => socket.zh.map(event => event.slice()))),
      hostnameMismatch: (...values) => mismatches.push(values),
      WebSocketConstructor: FakeSocket,
    });
    const open = address => {
      const handle = api.open(address);
      handles.add(handle);
      return handle;
    };
    const dispose = handle => {
      api.dispose(handle);
      handles.delete(handle);
    };
    try {
      assert.equal(Object.isFrozen(api), true);
      assert.equal(Object.isFrozen(api.events), true);
      assert.throws(
        () => runtime._client_socket_open(runtime.HEAPU8.length + 1, 0),
        /outside Emscripten memory/,
      );
      assert.throws(() => api.open(new URL('wss://example.test/world')),
        /Socket URL must be a string/);
      assert.throws(() => api.send(0, 'bytes'), /ArrayBuffer or byte view/);

      const handle = open('wss://example.test/world');
      assert.equal(handle, 0);
      const socket = FakeSocket.instances.at(-1);
      assert.equal(socket.binaryType, 'arraybuffer');
      assert.equal(api.isOpen(handle), false);
      assert.deepEqual(api.poll(handle), null);
      const message = Uint8Array.from([0, 1, 127, 128, 255]);
      assert.equal(api.send(handle, message), false);
      assert.deepEqual(socket.sent, []);
      assert.throws(() => runtime._client_socket_send(
        handle, runtime.HEAPU8.length + 1, 0), /outside Emscripten memory/);

      socket.open();
      assert.deepEqual(wakeQueues.at(-1), [[[api.events.open, 0, 0]]],
        'the open event is visible when wake runs');
      assert.equal(api.isOpen(handle), true);
      const output = runtime._malloc(8);
      try {
        assert.throws(() => runtime._client_socket_poll(handle, output + 1, output + 4),
          /outside Emscripten memory/);
        assert.throws(() => runtime._client_socket_poll(
          handle, output, runtime.HEAPU8.length), /outside Emscripten memory/);
        assert.equal(socket.zh.length, 1, 'invalid outputs do not dequeue');
      } finally {
        runtime._free(output);
      }
      assert.deepEqual(api.poll(handle), {
        type: api.events.open, bytes: new Uint8Array(0),
      });
      const emptyOutput = runtime._malloc(8);
      try {
        const words = new DataView(runtime.HEAPU8.buffer);
        words.setUint32(emptyOutput, 0x12345678, true);
        words.setUint32(emptyOutput + 4, 0x90abcdef, true);
        assert.equal(runtime._client_socket_poll(handle, emptyOutput, emptyOutput + 4), 0);
        assert.equal(words.getUint32(emptyOutput, true), 0x12345678);
        assert.equal(words.getUint32(emptyOutput + 4, true), 0x90abcdef);
      } finally {
        runtime._free(emptyOutput);
      }

      const allocationsBeforeReceipt = allocations.length;
      socket.message(message);
      assert.equal(allocations.length, allocationsBeforeReceipt + 1,
        'receipt allocates before poll');
      const receipt = allocations.at(-1);
      assert.equal(receipt.length, message.length);
      assert.deepEqual(wakeQueues.at(-1), [[[
        api.events.message, receipt.pointer, message.length,
      ]]], 'the payload is queued before wake');
      assert.deepEqual(runtime.HEAPU8.slice(
        receipt.pointer, receipt.pointer + receipt.length), message);
      const received = api.poll(handle);
      assert.equal(Object.isFrozen(received), true);
      assert.equal(received.type, api.events.message);
      assert.deepEqual(received.bytes, message);
      assert.equal(live.has(receipt.pointer), false);
      assert.notEqual(received.bytes.buffer, runtime.HEAPU8.buffer,
        'poll returns an independent byte copy');
      assert.deepEqual(api.poll(handle), null);

      const allocationsBeforeEmpty = allocations.length;
      socket.message(new Uint8Array(0));
      assert.equal(allocations.length, allocationsBeforeEmpty + 1);
      assert.equal(allocations.at(-1).length, 0,
        'empty receipt keeps the original malloc(0) call');
      const emptyReceipt = allocations.at(-1).pointer;
      assert.deepEqual(api.poll(handle), {
        type: api.events.message, bytes: new Uint8Array(0),
      });
      if (emptyReceipt) assert.equal(live.has(emptyReceipt), false);

      assert.equal(api.send(handle, message), true);
      const backing = Uint8Array.from([91, ...message, 92]);
      assert.equal(api.send(handle, backing.subarray(1, backing.length - 1)), true);
      assert.equal(api.send(handle, new DataView(
        backing.buffer, 1, message.length)), true);
      assert.equal(api.send(handle, message.buffer), true);
      assert.equal(api.send(handle, new Uint8Array(0)), true);
      assert.deepEqual(socket.sent, [
        message, message, message, message, new Uint8Array(0),
      ]);
      socket.throwOnSend = true;
      assert.equal(api.send(handle, message), false);
      assert.equal(api.send(handle, message.buffer), false);
      socket.throwOnSend = false;

      socket.error();
      socket.closeEvent();
      assert.deepEqual(api.poll(handle), {
        type: api.events.error, bytes: new Uint8Array(0),
      });
      assert.deepEqual(api.poll(handle), {
        type: api.events.close, bytes: new Uint8Array(0),
      });
      assert.equal(api.isOpen(handle), false);
      assert.equal(wakeQueues.length, 5);

      const mismatchHandle = open('wss://mismatch.example/world');
      assert.equal(mismatchHandle, 1);
      assert.deepEqual(mismatches, [[
        'wss://mismatch.example/world',
        'wss://other.example/socket',
      ]]);
      dispose(mismatchHandle);
      assert.equal(FakeSocket.instances.at(-1).closeCount, 1);

      const queued = open('wss://example.test/queued');
      assert.equal(queued, mismatchHandle);
      const queuedSocket = FakeSocket.instances.at(-1);
      queuedSocket.open();
      queuedSocket.message(Uint8Array.from([9, 8, 7]));
      queuedSocket.message(new Uint8Array(0));
      queuedSocket.error();
      queuedSocket.closeEvent();
      const queuedPointers = queuedSocket.zh.map(event => event[1]);
      const freesBeforeDispose = frees.length;
      const wakesBeforeDispose = wakeQueues.length;
      dispose(queued);
      assert.equal(queuedSocket.closeCount, 1);
      assert.deepEqual(frees.slice(freesBeforeDispose), queuedPointers,
        'dispose frees each queued payload, including lifecycle zero pointers');
      assert.equal(queuedSocket.zh, null);
      queuedSocket.open();
      queuedSocket.message(message);
      queuedSocket.error();
      queuedSocket.closeEvent();
      assert.equal(wakeQueues.length, wakesBeforeDispose,
        'disposed handlers cannot enqueue or wake');
      assert.equal(api.poll(queued), null);

      const reused = open('wss://example.test/reused');
      assert.equal(reused, queued);
      dispose(reused);
      dispose(handle);
      assert.equal(live.size, 0, 'no transferred or queued payload remains owned');
      api.unbind();
      assert.equal(runtime.clientSocketWake, previous.wake);
      assert.equal(runtime.clientSocketHostnameMismatch, previous.mismatch);
      assert.equal(runtime.clientSocketWebSocketConstructor, previous.constructor);
    } finally {
      for (const handle of handles) api.dispose(handle);
      api.unbind();
      runtime._malloc = originalMalloc;
      runtime._free = originalFree;
    }
  });
}
