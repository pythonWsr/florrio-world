import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import { after, before, test } from 'node:test';
import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { discoverHomeServer } from '../../client/host/discovery_runtime.mjs';

const configurations = {};
let temporary;
before(async () => {
  temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-discovery-runtime-'));
  for (const config of ['diagnostic', 'release']) {
    const supplied = process.env[`CLIENT_BROWSER_${config.toUpperCase()}_DIRECTORY`];
    const directory = supplied ?? path.join(temporary, config);
    if (!supplied) await buildCandidate({ config, runtime: 'browser', out: directory });
    const create = (await import(pathToFileURL(path.join(directory, 'client.mjs')).href)).default;
    configurations[config] = await create({
      wasmBinary: await fs.readFile(path.join(directory, 'client.wasm')),
    });
  }
});
after(async () => {
  if (temporary) await fs.rm(temporary, { recursive: true, force: true });
});

const row = id => ({ id, ipv4: '127.0.0.1' });
const catalog = servers => ({ servers });
const maps = catalog({ west: row('map-west'), east: row('map-east') });
const latency = catalog({ east: row('ping-east'), west: row('ping-west'),
  unrelated: row('unused') });
const descriptor = (id, region) => ({ ...row(id), ipv6: '', region });

function effects(runtime, { responses = [maps, latency], constructFailure = false } = {}) {
  const requests = [];
  const sockets = [];
  const closed = [];
  class Socket extends EventTarget {
    constructor(url) {
      super();
      if (constructFailure && sockets.length === 1)
        throw new Error('Declared socket construction failure');
      this.url = url;
      this.readyState = 0;
      this.sent = [];
      this.closes = 0;
      this.index = sockets.length;
      sockets.push(this);
    }
    open() { this.readyState = 1; this.dispatchEvent(new Event('open')); }
    send(bytes) { this.sent.push([...bytes]); }
    message(bytes) {
      const event = new Event('message');
      event.data = Uint8Array.from(bytes).buffer;
      this.dispatchEvent(event);
    }
    close() {
      ++this.closes;
      closed.push(this.index);
      this.remoteClose();
    }
    remoteClose() {
      this.readyState = 3;
      this.dispatchEvent(new Event('close'));
    }
    error() { this.dispatchEvent(new Event('error')); }
  }
  const controller = new AbortController();
  const environment = {
    location: new URL('https://localhost:8080/'),
    WebSocket: Socket,
    worldRealm: 'west', worldServerId: 'ignored',
    cp6: { forceServerID: 'ignored' },
    localStorage: { getItem() { throw new Error('No JS Realm selection'); } },
    performance: { now() { throw new Error('No elapsed-time policy'); } },
    setTimeout() { throw new Error('No invented latency timeout'); },
  };
  const request = async pathname => {
    requests.push(pathname);
    return { status: 200, json: async () => responses[requests.length - 1] };
  };
  return { sockets, requests, closed, controller, environment,
    start: options => discoverHomeServer({ runtime, environment, request,
      signal: controller.signal, ...options }) };
}

async function started(state) {
  for (let attempt = 0; attempt < 20 && state.sockets.length === 0; ++attempt)
    await Promise.resolve();
  assert(state.sockets.length > 0);
}

for (const config of ['diagnostic', 'release']) {
  test(`${config} native discovery rejects noncatalogs and preserves field boundaries`, () => {
    const runtime = configurations[config];
    for (const value of [null, [], {}, { servers: [] }, { servers: null },
      { servers: { invalid: { id: 'missing-ipv4' } } }, row('not-an-endpoint')]) {
      const native = new runtime.HomeDiscovery();
      try {
        native.endpointResponse(value);
        assert.equal(native.phase(), 'complete');
        assert.equal(native.result(), null);
      } finally { native.delete(); }
    }
    const native = new runtime.HomeDiscovery();
    try {
      native.endpointResponse(catalog({
        'region\0discarded': { id: 'id\0discarded', ipv4: 'ip\0discarded', ipv6: 42 },
        malformed: { id: 42, ipv4: '127.0.0.1' },
      }));
      assert.equal(native.phase(), 'complete');
      assert.deepEqual(native.result(), {
        server: { id: 'id', ipv4: 'ip', ipv6: '', region: 'region' },
        region: 'region',
        rows: [{ id: 'id', ipv4: 'ip', ipv6: '', region: 'region' }],
      });
    } finally { native.delete(); }
  });

  test(`${config} native discovery owns payload gates, ten-response completion and copies`, () => {
    const native = new configurations[config].HomeDiscovery();
    try {
      native.endpointResponse(maps);
      assert.equal(native.phase(), 'latency');
      native.latencyResponse(latency);
      assert.equal(native.phase(), 'probing');
      assert.deepEqual(native.probes(), [
        descriptor('ping-west', 'west'), descriptor('ping-east', 'east'),
      ]);
      assert.deepEqual(native.probeOpened(0), [0]);
      assert.equal(native.probeOpened(9), null);
      assert.equal(native.probeMessage(0, new Uint8Array()), null);
      assert.equal(native.probeMessage(0, new Uint8Array([1, 0])), null);
      for (let count = 0; count < 9; ++count) {
        const payload = new Uint8Array([0, 7, count]);
        const echoed = native.probeMessage(1, payload);
        payload.fill(255);
        assert.deepEqual(echoed, [0, 7, count]);
        assert.equal(native.phase(), 'probing');
      }
      assert.equal(native.probeMessage(1, new Uint8Array([0, 99])), null);
      assert.equal(native.phase(), 'complete');
      const result = native.result();
      assert.equal(result.server.id, 'map-east');
      result.server.id = 'external mutation';
      assert.equal(native.result().server.id, 'map-east');
      assert.equal(native.probeMessage(0, new Uint8Array([0])), null);
      native.probeClosed(1);
      assert.equal(native.result().server.id, 'map-east');
    } finally { native.delete(); }
  });

  test(`${config} discovery effects run the native race and clean each socket once`, async () => {
    const state = effects(configurations[config]);
    const pending = state.start();
    await started(state);
    assert.deepEqual(state.requests, [
      '/world/discovery/endpoint/florrio-map-0-green/findEach/',
      '/world/discovery/endpoint/latency/findEach/',
    ]);
    assert.deepEqual(state.sockets.map(socket => socket.url), [
      'wss://localhost:8080/world/socket/ping-west',
      'wss://localhost:8080/world/socket/ping-east',
    ]);
    for (const socket of state.sockets) {
      assert.equal(socket.binaryType, 'arraybuffer');
      socket.open();
      assert.deepEqual(socket.sent, [[0]]);
    }
    state.sockets[1].error();
    state.sockets[1].message([1]);
    state.sockets[1].message([]);
    for (let count = 0; count < 9; ++count) {
      state.sockets[0].message([0, 55]);
      state.sockets[1].message([0, 44]);
    }
    assert.equal(state.sockets.every(socket => socket.closes === 0), true);
    state.sockets[1].message([0, 88]);
    const result = await pending;
    assert.equal(result.server.id, 'map-east');
    assert.equal(result.region, 'east');
    assert.deepEqual(state.sockets[1].sent, [[0],
      ...Array.from({ length: 9 }, () => [0, 44])]);
    assert.equal(state.sockets.every(socket => socket.closes === 1), true);
    assert.doesNotThrow(() => {
      state.sockets[0].open();
      state.sockets[0].message([0]);
      state.sockets[0].error();
    });
  });

  test(`${config} discovery closes and aborts keep terminal native owners unreachable`, async () => {
    for (const abort of [false, true]) {
      const state = effects(configurations[config]);
      const pending = state.start();
      await started(state);
      if (abort) state.controller.abort();
      else for (const socket of state.sockets) socket.remoteClose();
      assert.equal(await pending, null);
      assert.deepEqual(state.closed, [0, 1]);
      assert(state.sockets.every(socket => socket.closes === 1));
      assert.doesNotThrow(() => {
        for (const socket of state.sockets) {
          socket.open();
          socket.message([0]);
        }
      });
    }
    const failure = effects(configurations[config], { constructFailure: true });
    await assert.rejects(failure.start(), /Declared socket construction failure/);
    assert.equal(failure.sockets[0].closes, 1);
  });

  test(`${config} a closed discovery probe releases immediately before another probe wins`, async () => {
    const state = effects(configurations[config]);
    const pending = state.start();
    await started(state);
    state.sockets[0].remoteClose();
    assert.deepEqual(state.closed, [0]);
    assert.equal(state.sockets[0].closes, 1);
    assert.equal(state.sockets[1].closes, 0);
    assert.doesNotThrow(() => {
      state.sockets[0].open();
      state.sockets[0].message([0]);
      state.sockets[0].remoteClose();
    });
    state.sockets[1].open();
    for (let count = 0; count < 10; ++count) state.sockets[1].message([0]);
    assert.equal((await pending).server.id, 'map-east');
    assert.deepEqual(state.closed, [0, 1]);
    assert.equal(state.sockets[0].sent.length, 0);
  });

  test(`${config} direct discovery is explicit and endpoint fallback is absent`, async () => {
    const runtime = configurations[config];
    const invalid = effects(runtime, { responses: [row('direct-is-not-catalog')] });
    assert.equal(await invalid.start(), null);
    assert.equal(invalid.sockets.length, 0);
    const forced = effects(runtime, { responses: [row('explicit-server')] });
    const result = await forced.start({ serverId: 'server/with space' });
    assert.equal(result.server.id, 'explicit-server');
    assert.deepEqual(forced.requests, [
      '/world/discovery/server/server%2Fwith%20space',
    ]);
    assert.equal(forced.sockets.length, 0);
  });
}
