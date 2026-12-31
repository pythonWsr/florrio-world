import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { once } from 'node:events';
import fs from 'node:fs/promises';
import net from 'node:net';
import os from 'node:os';
import path from 'node:path';
import test from 'node:test';
import WebSocket from 'ws';

import { startHomeServer } from '../../tools/client/recovery/home-server.mjs';

async function fixture(t) {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-home-preview-test-'));
  t.after(() => fs.rm(directory, { recursive: true, force: true }));
  const values = new Map([
    ['client.wasm', Buffer.from([0, 97, 115, 109, 1, 0, 0, 0])],
    ['client.mjs', Buffer.from('export default {};')],
    ['index.html', Buffer.from('<!doctype html><title>Candidate fixture</title>')],
    ['asset.txt', Buffer.from('candidate-listed-asset')],
  ]);
  const entries = [];
  for (const [name, bytes] of values) {
    await fs.writeFile(path.join(directory, name), bytes);
    entries.push({ path: name, bytes: bytes.length,
      sha256: createHash('sha256').update(bytes).digest('hex') });
  }
  await fs.writeFile(path.join(directory, 'manifest.json'), JSON.stringify({
    schema: 'florr.client-browser-candidate/2', originalWasmRequired: false,
    wasm: entries[0], js: entries[1], assets: entries.slice(2),
  }));
  await fs.writeFile(path.join(directory, 'unlisted.txt'), 'not public');
  return { directory, values };
}

test('homepage preview checks every listed asset before spawning a native host', async t => {
  const { directory, values } = await fixture(t);
  for (const [name, bytes] of values) {
    await fs.writeFile(path.join(directory, name), Buffer.alloc(bytes.length));
    await assert.rejects(startHomeServer({ candidate: directory, nativeBinary: '/missing-native' }),
      /Changed candidate asset/);
    await fs.writeFile(path.join(directory, name), bytes);
  }
});

test('native startup deadlines are validated before opening a preview', async t => {
  const { directory } = await fixture(t);
  for (const startupTimeoutMs of [0, -1, NaN, Infinity, 0.5, 300001])
    await assert.rejects(startHomeServer({ candidate: directory,
      nativeBinary: '/missing-native', startupTimeoutMs }), /Invalid native startup timeout/);
});

test('preview waits for its configured native deadline and cleans up a timeout', async t => {
  const { directory } = await fixture(t);
  const nativeBinary = path.join(directory, 'delayed-native');
  await fs.writeFile(nativeBinary, '#!/usr/bin/env node\n' +
    'setTimeout(() => console.log(JSON.stringify({event:"listening",port:1})), 100);\n' +
    'setInterval(() => {}, 1000);\n', { mode: 0o755 });
  await assert.rejects(startHomeServer({
    candidate: directory, nativeBinary, startupTimeoutMs: 10,
  }), /Native host startup timeout/);
  const server = await startHomeServer({
    candidate: directory, nativeBinary, startupTimeoutMs: 5000,
  });
  t.after(() => server.close());
  assert.equal((await fetch(server.url)).status, 200);
  assert.match(server.nativeLog, /"event":"listening"/);
  await server.close();
  await assert.rejects(fetch(server.url));
});

test('candidate-only preview proxies a real native host without reference imports', { timeout: 150000 }, async t => {
  const { directory, values } = await fixture(t);
  const server = await startHomeServer({ candidate: directory, startupTimeoutMs: 120000 });
  t.after(() => server.close());
  const policyResponse = await fetch(new URL('/world/accounts/policy', server.url));
  assert.equal(policyResponse.status, 200);
  assert.equal(typeof (await policyResponse.json()).allowGuests, 'boolean');
  assert.deepEqual(await (await fetch(new URL('/world/discovery/server/world-map-0', server.url))).json(),
    { id: 'world-map-0', ipv4: '127.0.0.1', ipv6: '::1' });
  const endpoint = new URL(
    '/world/discovery/endpoint/florrio-map-0-green/findEach/', server.url);
  assert.deepEqual(await (await fetch(endpoint)).json(), {
    servers: { 'local-preview': {
      id: 'world-map-0', ipv4: '127.0.0.1', ipv6: '::1',
    } },
  });
  assert.equal((await fetch(endpoint, { method: 'POST' })).status, 405);
  const head = await fetch(endpoint, { method: 'HEAD' });
  assert.equal(head.status, 200);
  assert.equal(await head.text(), '');
  const state = await fetch(new URL('/world/test/state', server.url));
  assert.equal(state.status, 200);
  assert(Array.isArray((await state.json()).connections));
  for (const [name, bytes] of values) {
    const response = await fetch(new URL(name, server.url));
    assert.equal(response.status, 200);
    assert.deepEqual(Buffer.from(await response.arrayBuffer()), bytes);
  }
  for (const name of ['unlisted.txt', 'manifest.json', 'reference/client.wasm', 'cmake/client.wasm'])
    assert.equal((await fetch(new URL(name, server.url))).status, 404);
  const source = await fs.readFile(new URL('../../tools/client/recovery/home-server.mjs', import.meta.url), 'utf8');
  for (const [, dependency] of source.matchAll(/from '([^']+)'/g)) assert(dependency.startsWith('node:'));
  assert.match(server.nativeLog, /"event":"listening"/);

  const url = new URL('/world/socket/world-map-0', server.url);
  url.protocol = 'ws:';
  const socket = new WebSocket(url, { origin: new URL(server.url).origin });
  t.after(() => socket.terminate());
  await once(socket, 'open');
  const pong = once(socket, 'pong');
  socket.ping(Buffer.from('unaltered-payload'));
  assert.deepEqual((await pong)[0], Buffer.from('unaltered-payload'));
  const broken = net.connect({ host: '127.0.0.1', port: Number(url.port) });
  broken.on('error', () => {});
  await once(broken, 'connect');
  const brokenClosed = once(broken, 'close');
  broken.write(`GET /world/socket/world-map-0 HTTP/1.1\r\nHost: ${url.host}\r\n` +
    `Origin: ${new URL(server.url).origin}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n` +
    'Sec-WebSocket-Version: 13\r\nSec-WebSocket-Key: Zm9vYmFyZm9vYmFyZm9vYg==\r\n\r\n');
  const [handshake] = await once(broken, 'data');
  assert.match(handshake.toString(), /^HTTP\/1\.1 101 /);
  broken.resetAndDestroy();
  await brokenClosed;
  assert.equal((await fetch(new URL('/world/accounts/policy', server.url))).status, 200);
  for (const [pathname, origin, expected] of [
    ['/world/socket/world-map-0', 'http://other.invalid', 403],
    ['/world/socket/world-latency', new URL(server.url).origin, 404],
  ]) {
    url.pathname = pathname;
    const rejected = new WebSocket(url, { origin });
    rejected.on('error', () => {});
    const [, response] = await once(rejected, 'unexpected-response');
    assert.equal(response.statusCode, expected);
    response.resume();
    rejected.terminate();
  }
  await server.close();
  await server.close();
  await assert.rejects(fetch(server.url));
});
