import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import http from 'node:http';
import net from 'node:net';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const types = { '.html': 'text/html', '.mjs': 'text/javascript', '.js': 'text/javascript',
  '.wasm': 'application/wasm', '.ttf': 'font/ttf', '.txt': 'text/plain', '.png': 'image/png' };

async function candidateAssets(candidate) {
  assert(typeof candidate === 'string' && candidate, '--candidate is required');
  const directory = await fs.realpath(path.resolve(candidate));
  const manifest = JSON.parse(await fs.readFile(path.join(directory, 'manifest.json'), 'utf8'));
  assert.equal(manifest.schema, 'florr.client-browser-candidate/2', 'Wrong candidate schema');
  assert.equal(manifest.originalWasmRequired, false, 'Candidate requires an original Wasm');
  assert(Array.isArray(manifest.assets), 'Candidate asset list is missing');
  const assets = new Map();
  for (const entry of [manifest.wasm, manifest.js, ...manifest.assets]) {
    const name = entry?.path;
    assert(typeof name === 'string' && /^[A-Za-z0-9_./-]+$/.test(name) &&
      !path.posix.isAbsolute(name) && name.split('/').every(part => part && part !== '.' && part !== '..'),
    `Invalid candidate asset path: ${name}`);
    assert(!assets.has(`/${name}`), `Duplicate candidate asset: ${name}`);
    const file = path.join(directory, name);
    assert.equal(await fs.realpath(file), file, `Candidate asset is a symlink: ${name}`);
    assert((await fs.stat(file)).isFile(), `Candidate asset is not a file: ${name}`);
    const bytes = await fs.readFile(file);
    assert.equal(bytes.length, entry.bytes, `Changed candidate asset size: ${name}`);
    assert.equal(createHash('sha256').update(bytes).digest('hex'), entry.sha256,
      `Changed candidate asset: ${name}`);
    assets.set(`/${name}`, bytes);
  }
  assert(assets.has('/index.html'), 'Candidate has no index.html');
  return assets;
}

export async function startHomeServer({
  candidate, nativeBinary = path.join(root, 'build/world_host_dev'),
  database, host = '127.0.0.1', port = 0, startupTimeoutMs = 15000,
} = {}) {
  const assets = await candidateAssets(candidate);
  assert(Number.isInteger(port) && port >= 0 && port <= 65535, 'Invalid preview port');
  assert(Number.isInteger(startupTimeoutMs) && startupTimeoutMs > 0 &&
    startupTimeoutMs <= 300000, 'Invalid native startup timeout');
  const temporary = database === undefined ? await fs.mkdtemp(path.join(os.tmpdir(), 'florr-home-server-')) : null;
  database = database === undefined ? path.join(temporary, 'guests.sqlite') : path.resolve(database);
  const sockets = new Set(), upstreamSockets = new Set();
  const track = (set, socket) => {
    set.add(socket);
    socket.on('error', () => socket.destroy());
    socket.once('close', () => set.delete(socket));
    return socket;
  };
  let child, childExit, backendPort, nativeLog = '', closePromise;
  const server = http.createServer((request, response) => {
    request.on('error', () => response.destroy());
    response.on('error', () => response.destroy());
    let route;
    try { route = new URL(request.url, 'http://localhost').pathname; }
    catch { response.writeHead(400).end(); return; }
    const directDiscovery = /^\/world\/discovery\/server\/world-map-0\/?$/.test(route);
    const endpointDiscovery =
      route === '/world/discovery/endpoint/florrio-map-0-green/findEach/';
    if (directDiscovery || endpointDiscovery) {
      if (!['GET', 'HEAD'].includes(request.method)) { response.writeHead(405).end(); return; }
      // Explicit one-region interoperability fixture, independent of native routes.
      const server = { id: 'world-map-0', ipv4: '127.0.0.1', ipv6: '::1' };
      const body = JSON.stringify(directDiscovery ? server : {
        servers: { 'local-preview': server },
      });
      response.writeHead(200, { 'Content-Type': 'application/json', 'Cache-Control': 'no-store' })
        .end(request.method === 'HEAD' ? undefined : body);
      return;
    }
    if (route.startsWith('/world/')) {
      if (!backendPort) { response.writeHead(503).end(); return; }
      const upstream = http.request({ hostname: '127.0.0.1', port: backendPort,
        path: request.url, method: request.method, headers: request.headers }, incoming => {
        incoming.on('error', () => response.destroy());
        if (response.destroyed) { incoming.destroy(); return; }
        response.writeHead(incoming.statusCode, incoming.headers);
        incoming.pipe(response);
      });
      upstream.on('socket', socket => track(upstreamSockets, socket));
      upstream.on('error', () => {
        if (!response.destroyed && !response.writableEnded) {
          if (response.headersSent) response.destroy();
          else response.writeHead(502).end();
        }
      });
      response.on('close', () => upstream.destroy());
      request.pipe(upstream);
      return;
    }
    if (!['GET', 'HEAD'].includes(request.method)) { response.writeHead(405).end(); return; }
    const name = route === '/' ? '/index.html' : route, bytes = assets.get(name);
    response.writeHead(bytes ? 200 : 404, { 'Content-Type': types[path.extname(name)] ??
      'application/octet-stream', 'Cache-Control': 'no-store' })
      .end(request.method === 'HEAD' ? undefined : bytes);
  });
  server.on('connection', socket => track(sockets, socket));
  let origin, authority;
  server.on('upgrade', (request, socket, head) => {
    const fail = status => socket.end(`HTTP/1.1 ${status}\r\nConnection: close\r\nContent-Length: 0\r\n\r\n`);
    if (request.url !== '/world/socket/world-map-0') { fail('404 Not Found'); return; }
    if (request.headers.origin !== origin || request.headers.host !== authority) {
      fail('403 Forbidden'); return;
    }
    if (!backendPort) { fail('503 Service Unavailable'); return; }
    socket.pause();
    const upstream = track(upstreamSockets, net.connect(backendPort, '127.0.0.1', () => {
      if (socket.destroyed) { upstream.destroy(); return; }
      let handshake = `${request.method} ${request.url} HTTP/${request.httpVersion}\r\n`;
      for (let index = 0; index < request.rawHeaders.length; index += 2)
        handshake += `${request.rawHeaders[index]}: ${request.rawHeaders[index + 1]}\r\n`;
      upstream.write(handshake + '\r\n');
      if (head.length) upstream.write(head);
      socket.pipe(upstream).pipe(socket);
      socket.resume();
    }));
    upstream.on('error', () => upstream.destroy());
    upstream.on('close', () => socket.destroy());
    socket.on('error', () => upstream.destroy());
    socket.on('close', () => upstream.destroy());
  });
  function close() {
    return (closePromise ??= (async () => {
      backendPort = undefined;
      for (const socket of [...sockets, ...upstreamSockets]) socket.destroy();
      server.closeAllConnections();
      await new Promise(resolve => server.close(resolve));
      if (child?.pid && child.exitCode === null && child.signalCode === null) {
        child.kill('SIGTERM');
        const timer = setTimeout(() => child.kill('SIGKILL'), 2000);
        try { await childExit; } finally { clearTimeout(timer); }
      }
      if (temporary) await fs.rm(temporary, { recursive: true, force: true });
    })());
  }
  try {
    await new Promise((resolve, reject) => {
      server.once('error', reject);
      server.listen(port, host, resolve);
    });
    const hostname = ['127.0.0.1', '0.0.0.0', '::', 'localhost'].includes(host) ? 'localhost' : host;
    authority = `${net.isIP(hostname) === 6 ? `[${hostname}]` : hostname}:${server.address().port}`;
    origin = `http://${authority}`;
    child = spawn(path.resolve(nativeBinary), ['--port', '0', '--database', database,
      '--origin', origin], { cwd: root, stdio: ['ignore', 'pipe', 'pipe'] });
    childExit = new Promise(resolve => { child.once('exit', resolve); child.once('error', resolve); });
    await new Promise((resolve, reject) => {
      let started = false, pending = '';
      const timer = setTimeout(
        () => fail(new Error(`Native host startup timeout: ${nativeLog}`)), startupTimeoutMs);
      const fail = error => { clearTimeout(timer); reject(error); };
      const log = chunk => { nativeLog = (nativeLog + chunk).slice(-1024 * 1024); };
      child.once('error', fail);
      child.once('exit', code => {
        backendPort = undefined;
        if (!started) fail(new Error(`Native host exited ${code}: ${nativeLog}`));
        else void close();
      });
      for (const stream of [child.stdout, child.stderr]) stream.on('error', fail);
      child.stderr.on('data', log);
      child.stdout.on('data', chunk => {
        log(chunk);
        pending += chunk;
        const lines = pending.split('\n');
        pending = lines.pop();
        if (pending.length > 1024 * 1024) { fail(new Error('Native log line too long')); return; }
        for (const line of lines) {
          let item;
          try { item = JSON.parse(line); } catch { continue; }
          if (!started && item.event === 'listening' && Number.isInteger(item.port) &&
              item.port > 0 && item.port <= 65535) {
            backendPort = item.port;
            started = true;
            clearTimeout(timer);
            resolve();
          }
        }
      });
    });
    return { url: origin + '/', close, get nativeLog() { return nativeLog; } };
  } catch (error) {
    await close();
    throw error;
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    const { values } = parseArgs({ options: { candidate: { type: 'string' },
      native: { type: 'string' }, port: { type: 'string', default: '0' },
      'native-timeout-ms': { type: 'string', default: '15000' } } });
    const server = await startHomeServer({ candidate: values.candidate,
      nativeBinary: values.native, port: Number(values.port),
      startupTimeoutMs: Number(values['native-timeout-ms']) });
    console.log(`Candidate homepage preview: ${server.url}`);
    for (const signal of ['SIGINT', 'SIGTERM'])
      process.once(signal, () => { void server.close().catch(error => { console.error(error); process.exitCode = 1; }); });
  } catch (error) {
    console.error(error.message);
    process.exitCode = 1;
  }
}
