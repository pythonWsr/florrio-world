import assert from 'node:assert/strict';
import test from 'node:test';
import { createHomeIoRuntime } from '../../client/host/home_io_runtime.mjs';

function fixture({ action = 1, fetch } = {}) {
  const calls = [];
  const sockets = [];
  const stores = { local: new Map(), session: new Map() };
  let state = { generation: 1, action, sessionStorage: false, canStartSession: false };
  let deleted = false;
  const access = () => assert.equal(deleted, false, 'Access after authorization deletion');
  class HomeAuthorization {
    begin(...args) { access(); calls.push(['begin', ...args]); return 1; }
    snapshot() { access(); return { ...state }; }
    policyResponse(...args) { access(); calls.push(['policy', ...args]); state.action = 2; }
    storageResponse(...args) {
      access();
      calls.push(['storage', ...args]);
      state = { ...state, action: 0, canStartSession: true };
    }
    verificationResponse(...args) {
      access();
      calls.push(['verify', ...args]);
      state = { ...state, action: 0, canStartSession: true };
    }
    credential() { access(); return ''; }
    cancel(...args) { access(); calls.push(['cancel', ...args]); }
    delete() { access(); deleted = true; calls.push(['delete']); }
  }
  // This suite exercises effects; the real native selector has its own tests.
  class HomeDiscovery {
    endpointResponse(value) {
      this.value = value?.servers?.fixture;
    }
    phase() { return 'complete'; }
    result() {
      return this.value
        ? { server: this.value, region: 'fixture', rows: [this.value] } : null;
    }
    delete() {}
  }
  class Socket extends EventTarget {
    constructor(url) {
      super();
      this.url = url;
      this.readyState = 0;
      this.sent = [];
      sockets.push(this);
    }
    send(bytes) { this.sent.push(bytes); }
    close() { this.readyState = 3; this.dispatchEvent(new Event('close')); }
    open() { this.readyState = 1; this.dispatchEvent(new Event('open')); }
    message(bytes) {
      const event = new Event('message');
      event.data = bytes.buffer;
      this.dispatchEvent(event);
    }
  }
  const storage = map => ({
    getItem: key => map.get(key) ?? null,
    setItem: (key, value) => map.set(key, value),
  });
  const environment = {
    AbortController,
    location: new URL('http://localhost:8080/?example=1'),
    WebSocket: Socket,
    localStorage: storage(stores.local),
    sessionStorage: storage(stores.session),
    async fetch(path, options) {
      calls.push(['fetch', path, options]);
      if (fetch) return fetch(path, options);
      return { status: 200, async json() {
        return path.endsWith('/policy')
          ? { allowGuests: true }
          : { servers: { fixture: { id: 'world-map-0', ipv4: '127.0.0.1' } } };
      } };
    },
  };
  const app = {
    setNetworkHost(send) { this.send = send; return true; },
    setNetworkSocketHost(present, ready) {
      this.socketPresent = present;
      this.socketReady = ready;
      return true;
    },
    acceptServer(server) { calls.push(['server', server]); return true; },
    nativeEndpoint: () => 'world-map-0',
    beginNativeSession(...args) { calls.push(['session', ...args]); },
    reconnectNativeSession() { calls.push(['reconnect']); },
    socketOpened() { calls.push(['open']); },
    socketClosed() { calls.push(['close']); },
    socketMessage(bytes) { calls.push(['message', [...bytes]]); return 1; },
    takeNativeRestart() { calls.push(['take-restart']); return false; },
  };
  const io = createHomeIoRuntime({
    runtime: { HomeAuthorization, HomeDiscovery }, app, environment,
  });
  return { io, app, calls, sockets, stores, environment,
    setState: patch => { Object.assign(state, patch); } };
}

test('home I/O forwards typed host results and owns browser socket buffers', async () => {
  const { io, app, calls, sockets, environment } = fixture();
  assert.equal(app.socketPresent(), false);
  assert.equal(await io.start(), true);
  assert.equal(app.socketPresent(), true);
  assert.equal(app.socketReady(), false);
  assert.deepEqual(calls.find(call => call[0] === 'policy'),
    ['policy', 1, 200, { allowGuests: true }]);
  assert.deepEqual(calls.find(call => call[0] === 'storage'), ['storage', 1, true, '']);
  assert.deepEqual(calls.find(call => call[0] === 'session'), ['session', '', '']);
  assert.equal(sockets[0].url, 'ws://localhost:8080/world/socket/world-map-0');
  assert.equal(sockets[0].binaryType, 'arraybuffer');
  assert.equal(app.send(new Uint8Array([1])), false);
  sockets[0].open();
  assert.equal(app.socketReady(), true);
  const bytes = new Uint8Array([2, 3]);
  assert.equal(app.send(bytes), true);
  bytes[0] = 9;
  assert.deepEqual([...sockets[0].sent[0]], [2, 3]);
  sockets[0].message(new Uint8Array([4, 5]));
  assert.deepEqual(calls.find(call => call[0] === 'message'), ['message', [4, 5]]);
  assert.equal(io.snapshot().receiveStatus, 1);
  sockets[0].send = () => { throw new Error('Socket closed'); };
  assert.equal(app.send(bytes), false);
  for (const call of calls.filter(call => call[0] === 'fetch')) {
    assert.equal(call[2].credentials, 'omit');
    assert.equal(call[2].signal.aborted, false);
  }
  io.dispose();
  assert.equal(app.socketPresent(), false);
  assert.equal(await io.start(), false);
  assert.equal(calls.filter(call => call[0] === 'delete').length, 1);
  assert.equal(environment.localStorage.getItem('cp6_player_id'), null);
});

test('home I/O leaves server identity persistence to the shared native owner', () => {
  const { io, app, stores } = fixture();
  assert.equal(Object.hasOwn(app, 'persist'), false);
  assert.equal(Object.hasOwn(io.snapshot(), 'persistenceFailed'), false);
  assert.equal(stores.local.size, 0);
  assert.equal(stores.session.size, 0);
  io.dispose();
});

test('home I/O ignores stale socket events after reconnect and disposal', async () => {
  const { io, calls, sockets, app } = fixture();
  await io.start();
  const previous = sockets[0];
  assert.equal(io.reconnect(), true);
  previous.open();
  previous.message(new Uint8Array([1]));
  assert.equal(calls.some(call => call[0] === 'message'), false);
  assert.equal(calls.some(call => call[0] === 'close'), false);
  sockets[1].open();
  assert.equal(calls.filter(call => call[0] === 'open').length, 1);
  sockets[1].close();
  assert.equal(calls.filter(call => call[0] === 'close').length, 1);
  io.dispose();
  io.dispose();
  sockets[1].open();
  assert.equal(calls.filter(call => call[0] === 'open').length, 1);
  assert.equal(app.send(new Uint8Array([1])), false);
  assert.equal(io.reconnect(), false);
  assert.equal(calls.filter(call => call[0] === 'delete').length, 1);
  assert.doesNotThrow(() => io.snapshot());
  assert.equal(app.socketPresent(), false);
});

test('home I/O startup is single-flight and does not replace a live socket', async () => {
  const { io, sockets, calls } = fixture();
  const first = io.start();
  assert.equal(io.start(), first);
  assert.equal(await first, true);
  assert.equal(io.start(), first);
  assert.equal(sockets.length, 1);
  assert.equal(calls.filter(call => call[0] === 'begin').length, 1);
  assert.equal(calls.filter(call => call[0] === 'server').length, 1);
  io.dispose();
});

for (const stage of ['policy', 'verification', 'discovery']) {
  test(`home I/O cancels a pending ${stage} effect without accessing deleted bindings`, async () => {
    let settle;
    let waiting;
    const paused = new Promise(resolve => { waiting = resolve; });
    const state = fixture({
      action: stage === 'verification' ? 3 : 1,
      fetch: async pathname => {
        const selected = stage === 'verification' ? pathname.endsWith('/verify')
          : stage === 'policy' ? pathname.endsWith('/policy')
            : pathname.includes('/discovery/');
        if (stage === 'verification' && selected) {
          waiting();
          await new Promise(resolve => { settle = resolve; });
        }
        return { status: 200, json: async () => {
          if (selected) {
            waiting();
            return new Promise(resolve => { settle = resolve; });
          }
          return { allowGuests: true };
        } };
      },
    });
    const pending = state.io.start();
    await paused;
    state.io.dispose();
    settle({ allowGuests: true, id: 'world-map-0', ipv4: '127.0.0.1' });
    assert.equal(await pending, false);
    assert.equal(state.sockets.length, 0);
    assert.equal(state.calls.filter(call => call[0] === 'delete').length, 1);
  });
}

test('home I/O reports discovery failure without starting a guessed server', async () => {
  const { io, sockets } = fixture({
    fetch: async pathname => ({ status: pathname.includes('/discovery/') ? 503 : 200,
      json: async () => ({ allowGuests: true }) }),
  });
  assert.equal(await io.start(), false);
  assert.equal(io.snapshot().discoveryFailed, true);
  assert.equal(sockets.length, 0);
  io.dispose();
  assert.equal(createHomeIoRuntime({ runtime: {}, environment: {} }), null);
});

test('home I/O consumes a deferred fresh-owner restart without reconnecting the logical session', async () => {
  const { io, calls, sockets, app } = fixture();
  let requested = true;
  app.takeNativeRestart = () => {
    calls.push(['take-restart']);
    const pending = requested;
    requested = false;
    return pending;
  };
  assert.equal(io.pump(), false);
  assert.equal(requested, true, 'No socket must not consume an owner change');
  assert.equal(await io.start(), true);
  sockets[0].open();
  assert.equal(io.pump(), true);
  assert.equal(sockets[0].readyState, 3);
  assert.equal(sockets.length, 2);
  assert.equal(calls.filter(call => call[0] === 'session').length, 1);
  assert.equal(calls.some(call => call[0] === 'reconnect'), false);
  assert.equal(calls.some(call => call[0] === 'close'), false);
  sockets[0].open();
  sockets[0].message(new Uint8Array([1]));
  assert.equal(calls.filter(call => call[0] === 'open').length, 1);
  assert.equal(calls.some(call => call[0] === 'message'), false);
  sockets[1].open();
  assert.equal(calls.filter(call => call[0] === 'open').length, 2);
  assert.equal(io.pump(), false);
  assert.equal(sockets.length, 2);
  io.dispose();
  requested = true;
  assert.equal(io.pump(), false);
  assert.equal(requested, true);
});
