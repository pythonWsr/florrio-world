import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import path from 'node:path';
import test from 'node:test';
import { pathToFileURL } from 'node:url';

import {
  assertLegacyBrowserTarget,
  legacyBrowserTarget,
} from './legacy-browser-target.mjs';

const build = '52618caec8c835bda88ce34c17aa6214ef3f7f84';
const accountToken = 'a'.repeat(64);
const bytes = text => new TextEncoder().encode(text);

class Socket {
  constructor(url) {
    this.url = url;
    this.readyState = 0;
    this.sent = [];
  }
  send(value) { this.sent.push(value.slice()); }
  close() { this.readyState = 3; }
}

for (const configuration of ['diagnostic', 'release']) {
  const { directory, options } = legacyBrowserTarget(configuration);
  test(`legacy Emscripten home-session packets (${configuration})`, options, async () => {
    await assertLegacyBrowserTarget(directory, configuration);
    let transport;
    let handle;
    try {
      const [{ default: createRuntime }, { createHomeSessionPackets },
        { bindSocketRuntime }, { createAccountAuthorization }] = await Promise.all([
        import(pathToFileURL(path.join(directory, 'client.mjs')).href),
        import(pathToFileURL(path.join(directory, 'home-session.mjs')).href),
        import(pathToFileURL(path.join(directory, 'socket-runtime.mjs')).href),
        import(pathToFileURL(path.join(directory, 'account-authorization.mjs')).href),
      ]);
      const runtime = await createRuntime({
        wasmBinary: await readFile(path.join(directory, 'client.wasm')),
      });
      const packets = createHomeSessionPackets(runtime);
      assert.deepEqual(packets.encodeHello(), bytes(`0${build}\0\0${build}\0`));
      assert.deepEqual(packets.encodeHello({ accountToken: 'account\0ignored' }),
        bytes(`0${build}\0account\0${build}\0`));
      assert.deepEqual(packets.encodeHello({
        connectionToken: 'connection', accountToken: 'ignored',
      }), bytes('1connection\0'));
      assert.deepEqual(packets.encodeHello({
        connectionToken: Uint8Array.of(0, 1), accountToken: 'ignored',
      }), Uint8Array.of(49, 0));
      const binaryToken = Uint8Array.of(0xff, 0x80, 0, 9);
      assert.deepEqual(packets.encodeHello({ connectionToken: binaryToken }),
        Uint8Array.of(49, 0xff, 0x80, 0));

      assert.equal(packets.readConnectionToken(Uint8Array.of(2, 3)), null);
      assert.equal(packets.readConnectionToken(new Uint8Array(0)), null);
      assert.deepEqual(packets.readConnectionToken(Uint8Array.of(3)), new Uint8Array(0));
      assert.deepEqual(packets.readConnectionToken(Uint8Array.of(3, 1, 2)), Uint8Array.of(1, 2));
      assert.deepEqual(packets.readConnectionToken(Uint8Array.of(3, 1, 0, 2)), Uint8Array.of(1));
      assert.deepEqual(packets.readConnectionToken(Uint8Array.of(3, 0xff, 0x80)),
        Uint8Array.of(0xff, 0x80));

      const input = runtime._malloc(8);
      const output = runtime._malloc(128);
      try {
        runtime.HEAPU8.set(bytes('resume'), input);
        runtime.HEAPU8.fill(0xa5, output, output + 128);
        assert.equal(runtime._home_hello_write(input, 6, 0, 0, output, 7), 0);
        assert(runtime.HEAPU8.subarray(output, output + 128).every(value => value === 0xa5));
        assert.throws(
          () => runtime._home_hello_size(runtime.HEAPU8.length + 1, 0, 0, 0),
          /unreachable|out of bounds/,
        );
      } finally {
        runtime._free(input);
        runtime._free(output);
      }

      const storage = new Map([['cp6_player_id', accountToken]]);
      const requests = [];
      const authorization = createAccountAuthorization(runtime, {
        getUrl: () => 'https://localhost/',
        getStorage: () => ({ getItem: key => storage.get(key) ?? null }),
        fetch: async (url, options) => {
          requests.push({ url, options });
          return url.endsWith('/policy')
            ? { status: 200, json: async () => ({ allowGuests: true }) }
            : { status: 204 };
        },
      });
      const authorized = await authorization.start();
      assert.equal(authorized.authorizationReady, true);
      assert.equal(authorized.profileReady, false);
      assert.equal(requests.length, 2);
      assert.equal(JSON.parse(requests[1].options.body).token, accountToken);

      let socket;
      transport = bindSocketRuntime(runtime, {
        wake() {},
        hostnameMismatch() { assert.fail('No hostname mismatch expected'); },
        WebSocketConstructor: class extends Socket {
          constructor(url) { super(url); socket = this; }
        },
      });
      handle = transport.open('ws://127.0.0.1:52619/:443');
      const hello = packets.encodeHello({ accountToken: authorization.sessionCredential() });
      assert.equal(transport.send(handle, hello), false);
      socket.readyState = 1;
      socket.onopen();
      assert.equal(transport.poll(handle).type, transport.events.open);
      assert.equal(transport.send(handle, hello), true);
      assert.deepEqual(socket.sent, [bytes(`0${build}\0${accountToken}\0${build}\0`)]);
      socket.onmessage({ data: Uint8Array.of(3, 0xff, 0x80).buffer });
      const received = transport.poll(handle);
      assert.equal(received.type, transport.events.message);
      const connectionToken = packets.readConnectionToken(received.bytes);
      assert(transport.send(handle, packets.encodeHello({ connectionToken })));
      assert.deepEqual(socket.sent[1], Uint8Array.of(49, 0xff, 0x80, 0));
      assert.equal(authorization.state().profileReady, false);
    } finally {
      if (transport) {
        if (handle !== undefined) transport.dispose(handle);
        transport.unbind();
      }
    }
  });
}
