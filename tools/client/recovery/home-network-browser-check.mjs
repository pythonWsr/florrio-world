import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { parseArgs } from 'node:util';
import { fileURLToPath } from 'node:url';
import { launchBrowser } from '../browser.mjs';
import { startHomeServer } from './home-server.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../..');
const { values } = parseArgs({ options: {
  candidate: { type: 'string' },
  native: { type: 'string' },
  out: { type: 'string', default: 'reports/client/home-network' },
  'native-timeout-ms': { type: 'string', default: '15000' },
} });
assert(values.candidate, '--candidate is required');
const output = path.resolve(root, values.out);
await fs.mkdir(output, { recursive: true });
const manifest = JSON.parse(await fs.readFile(
  path.resolve(root, values.candidate, 'manifest.json'), 'utf8'));
const results = [];
const authorizationChecks = [];
let browser;
let host;
let failure;

async function until(read, predicate, description) {
  const deadline = Date.now() + 15000;
  let value;
  do {
    value = await read();
    if (predicate(value)) return value;
    await new Promise(resolve => setTimeout(resolve, 40));
  } while (Date.now() < deadline);
  throw new Error(`${description}: ${JSON.stringify(value)}`);
}

function observe() {
  globalThis.homeLabels = {};
  globalThis.homeSockets = [];
  const fillText = CanvasRenderingContext2D.prototype.fillText;
  CanvasRenderingContext2D.prototype.fillText = function(text, x, y, ...rest) {
    if (this.canvas.id === 'canvas') {
      const metrics = this.measureText(text);
      const point = this.getTransform().transformPoint({
        x: x + (this.textAlign === 'left' ? metrics.width / 2 : 0),
        y: y + (metrics.actualBoundingBoxDescent - metrics.actualBoundingBoxAscent) / 2,
      });
      globalThis.homeLabels[text] = { x: point.x / devicePixelRatio,
        y: point.y / devicePixelRatio, alpha: this.globalAlpha };
    }
    return fillText.call(this, text, x, y, ...rest);
  };
  const NativeSocket = WebSocket;
  globalThis.WebSocket = class ObservedSocket extends NativeSocket {
    constructor(...args) {
      super(...args);
      this.observation = { sent: 0, received: 0, firstLength: 0,
        firstOpcode: null, opened: false, closed: false };
      globalThis.homeSockets.push(this.observation);
      this.addEventListener('open', () => { this.observation.opened = true; });
      this.addEventListener('close', () => { this.observation.closed = true; });
      this.addEventListener('message', () => { ++this.observation.received; });
    }
    send(data) {
      if (this.observation.sent++ === 0) {
        const bytes = new Uint8Array(data.buffer, data.byteOffset, data.byteLength);
        this.observation.firstOpcode = bytes[0];
        this.observation.firstLength = bytes.length;
      }
      return super.send(data);
    }
  };
}

async function readClient(page) {
  return page.evaluate(() => {
    if (globalThis.homeClientError) throw new Error(globalThis.homeClientError);
    return globalThis.homeClient?.snapshot() ?? null;
  });
}

async function readSessions() {
  const response = await fetch(new URL('/world/test/state', host.url));
  assert.equal(response.status, 200);
  const state = await response.json();
  return state.connections.filter(connection => connection.kind === 'game');
}

async function clickGuest(page) {
  await page.waitForFunction(() => globalThis.homeLabels?.['Play as guest']);
  const point = await page.evaluate(() => {
    const label = globalThis.homeLabels['Play as guest'];
    const canvas = document.getElementById('canvas');
    const bounds = canvas.getBoundingClientRect();
    return canvas.dataset.fakeLandscape === 'true'
      ? { x: bounds.left + bounds.width - label.y, y: bounds.top + label.x }
      : { x: label.x, y: label.y };
  });
  await page.mouse.move(point.x, point.y);
  await page.mouse.down();
  await page.waitForTimeout(50);
  await page.mouse.up();
}

async function readPixels(page) {
  const pixels = await page.evaluate(() => {
    const canvas = document.getElementById('canvas');
    const data = canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height).data;
    let opaque = 0, nonwhite = 0;
    for (let i = 0; i < data.length; i += 4) {
      if (data[i + 3]) ++opaque;
      if (data[i] !== 255 || data[i + 1] !== 255 || data[i + 2] !== 255) ++nonwhite;
    }
    return { opaque, nonwhite, total: canvas.width * canvas.height };
  });
  assert.equal(pixels.opaque, pixels.total);
  assert(pixels.nonwhite > pixels.total / 2);
  return pixels;
}

function assertHomeWorld(state) {
  assert.equal(state.snapshotComplete, true);
  assert.equal(state.snapshotStatus, 0);
  assert.equal(state.firstViewPresent, true);
  assert.equal(state.homeWorldViews, 1);
  assert(state.homeWorldEntities >= 2);
  assert.equal(state.homeWorldEpoch, state.nativeEpoch);
  assert.equal(state.homeWorldTick, state.nativeTick);
  assert.equal(state.firstViewFlags & 4, 4);
}

async function checkAuthorizationBoundaries() {
  const context = await browser.newContext({
    viewport: { width: 1280, height: 720 }, locale: 'en-US', serviceWorkers: 'block',
    storageState: { cookies: [], origins: [{
      origin: new URL(host.url).origin,
      localStorage: [{ name: 'cp6_player_id', value: '0'.repeat(64) }],
    }] },
  });
  const result = { name: 'authorization-boundaries', pageErrors: [], external: [],
    responses: [], expectedNetworkErrors: [] };
  authorizationChecks.push(result);
  await context.addInitScript(observe);
  await context.route('**/*', async route => {
    const url = new URL(route.request().url());
    if (url.origin === new URL(host.url).origin) await route.continue();
    else {
      result.external.push(url.origin);
      await route.abort('blockedbyclient');
    }
  });
  const page = await context.newPage();
  page.on('pageerror', error => result.pageErrors.push(String(error)));
  page.on('response', response => {
    const pathname = new URL(response.url()).pathname;
    if (pathname.startsWith('/world/')) {
      result.responses.push({ path: pathname, status: response.status() });
    }
  });
  page.on('console', message => {
    if (message.type() !== 'error') return;
    const pathname = new URL(message.location().url || host.url).pathname;
    if (pathname === '/world/accounts/verify' ||
        pathname.startsWith('/world/discovery/endpoint/')) {
      result.expectedNetworkErrors.push({ path: pathname, text: message.text() });
    } else result.pageErrors.push(message.text());
  });
  try {
    const priorIds = new Set((await readSessions()).map(connection => connection.id));
    await page.goto(host.url, { waitUntil: 'domcontentloaded' });
    result.rejected = await until(() => readClient(page),
      state => state?.network?.authorization.phase === 8,
      'Real server rejection of an unregistered credential');
    assert(result.responses.some(response =>
      response.path === '/world/accounts/verify' && response.status === 401));
    assert.equal(result.rejected.network.authorization.error, 4);
    assert.equal(result.rejected.network.authorization.bearerVerified, false);
    assert.equal(result.rejected.network.authorization.canStartSession, false);
    assert.equal(result.rejected.profileReady, false);
    assert.equal(result.rejected.hasAccountData, false);
    assert.equal(await page.evaluate(() => homeSockets.length), 0);
    assert(!result.responses.some(response =>
      response.path.startsWith('/world/discovery/')));
    assert((await readSessions()).every(connection => priorIds.has(connection.id)));
    result.rejectedPixels = await readPixels(page);
    await page.screenshot({ path: path.join(output, 'authorization-rejected.png') });

    await page.evaluate(() => localStorage.removeItem('cp6_player_id'));
    await page.reload({ waitUntil: 'domcontentloaded' });
    await until(() => readClient(page),
      state => state?.network?.authorization.phase === 6 && state.hasConnectionToken,
      'Recovery after removal of the rejected credential');
    await clickGuest(page);
    result.recovered = await until(() => readClient(page),
      state => state?.guestSelected && state.profileReady && state.requestAck === 1,
      'Guest recovery after authorization rejection');
    const recoveredIds = new Set((await readSessions()).map(connection => connection.id));
    const responseStart = result.responses.length;
    await page.route('**/world/discovery/endpoint/**', route => route.fulfill({
      status: 503, contentType: 'application/json', body: '{}',
    }));
    await page.reload({ waitUntil: 'domcontentloaded' });
    result.nativeUnavailable = await until(() => readClient(page),
      state => state?.network?.authorization.bearerVerified && state.network.discoveryFailed,
      'HTTP verification does not authorize a native profile');
    const unavailableResponses = result.responses.slice(responseStart);
    assert(unavailableResponses.some(response =>
      response.path === '/world/accounts/verify' && response.status === 204));
    assert(unavailableResponses.some(response =>
      response.path.startsWith('/world/discovery/endpoint/') && response.status === 503));
    assert.equal(result.nativeUnavailable.network.authorization.phase, 7);
    assert.equal(result.nativeUnavailable.profileReady, false);
    assert.equal(result.nativeUnavailable.hasAccountData, false);
    assert.equal(await page.evaluate(() => homeSockets.length), 0);
    assert((await readSessions()).every(connection => recoveredIds.has(connection.id)));
    result.nativeUnavailablePixels = await readPixels(page);
    result.nativeUnavailableFault = 'Injected discovery HTTP 503 after real verification HTTP 204';
    await page.screenshot({ path: path.join(output, 'authorization-native-unavailable.png') });
    await page.evaluate(() => homeClient.dispose());
    assert.deepEqual(result.pageErrors, []);
    assert.deepEqual(result.external, []);
  } catch (error) {
    await page.screenshot({ path: path.join(output, 'authorization-failure.png') }).catch(() => {});
    result.lastClient = await readClient(page).catch(() => null);
    throw error;
  } finally {
    await context.close();
  }
}

try {
  host = await startHomeServer({ candidate: path.resolve(root, values.candidate),
    ...(values.native ? { nativeBinary: path.resolve(root, values.native) } : {}),
    startupTimeoutMs: Number(values['native-timeout-ms']) });
  browser = await launchBrowser();
  for (const device of [
    { name: 'desktop', viewport: { width: 1280, height: 720 }, deviceScaleFactor: 1 },
    { name: 'desktop-dpr2', viewport: { width: 1280, height: 720 }, deviceScaleFactor: 2 },
    { name: 'phone', viewport: { width: 390, height: 844 }, deviceScaleFactor: 3,
      isMobile: true, hasTouch: true,
      userAgent: 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) Mobile' },
  ]) {
    const { name, ...options } = device;
    const context = await browser.newContext({ ...options, locale: 'en-US',
      serviceWorkers: 'block' });
    const errors = [];
    const external = [];
    const requests = [];
    const result = { device, errors, external, requests };
    results.push(result);
    await context.route('**/*', async route => {
      const url = new URL(route.request().url());
      if (url.origin === new URL(host.url).origin) {
        requests.push({ path: url.pathname, method: route.request().method() });
        await route.continue();
      } else {
        external.push(url.origin);
        await route.abort('blockedbyclient');
      }
    });
    await context.addInitScript(observe);
    const page = await context.newPage();
    page.on('pageerror', error => errors.push(String(error)));
    page.on('console', message => {
      if (message.type() === 'error') errors.push(message.text());
    });
    try {
      await page.goto(host.url, { waitUntil: 'domcontentloaded' });
      result.initial = await until(() => readClient(page),
        state => state?.hasConnectionToken && state.snapshotReceived && state.nativeTick > 0,
        'Native Hello acceptance');
      assert.equal(result.initial.network.authorization.bearerVerified, false);
      assertHomeWorld(result.initial);
      assert.equal(result.initial.titleStage, 0);
      await clickGuest(page);
      result.selected = await until(() => readClient(page),
        state => state?.guestSelected && state.hasAccountData && state.profileReady &&
          state.initializeReceived && state.requestAck > 0,
        'Guest initialization and native profile');
      assertHomeWorld(result.selected);
      assert.equal(result.selected.titleStage, 7);
      assert.equal(result.selected.settingsInitialized, true);
      result.ready = await until(() => readClient(page),
        state => state?.readyRendered && state.readyLayoutProgress > 0.9999 &&
          state.readyVisualProgress > 0.9999,
        'Complete Ready row reveal');
      assert(result.ready.readyWidth > 0 && result.ready.readyHeight >= 130);
      assert.equal(result.ready.readyChecked, false);
      result.readyLabels = await page.evaluate(() => ({
        ready: homeLabels.Ready,
        guest: homeLabels.Guest,
      }));
      for (const label of Object.values(result.readyLabels)) {
        assert(label, 'Ready row required label');
        assert(Number.isFinite(label.x) && Number.isFinite(label.y));
        assert.equal(label.alpha, 1);
        assert(label.x > 0 && label.y > 0);
        const width = device.isMobile ? device.viewport.height : device.viewport.width;
        const height = device.isMobile ? device.viewport.width : device.viewport.height;
        assert(label.x < width && label.y < height);
      }
      result.server = await until(readSessions,
        sessions => sessions.some(connection => connection.session.identified &&
          connection.session.acceptedRequests > 0 && connection.session.requestAck > 0),
        'Server accepted native initialization');
      for (const connection of result.server) {
        assert.equal(connection.session.playing, false);
        assert.equal(connection.session.unsupportedTypes, 0);
      }
      const owner = result.server.find(connection =>
        connection.session.currentController && connection.session.identified);
      assert(owner, 'Initialized session has a current controller');
      result.storage = await page.evaluate(() => ({
        hasAccountToken: Boolean(localStorage.getItem('cp6_player_id')),
      }));
      assert.equal(result.storage.hasAccountToken, true);
      result.sockets = await page.evaluate(() => globalThis.homeSockets);
      assert.equal(result.sockets[0].firstOpcode, 48);
      result.pixels = await readPixels(page);
      await page.screenshot({ path: path.join(output, `${name}-profile.png`) });
      result.reconnectStarted = await page.evaluate(() => {
        const started = homeClient.reconnect();
        return { started, snapshot: homeClient.snapshot() };
      });
      assert.equal(result.reconnectStarted.started, true);
      assert.equal(result.reconnectStarted.snapshot.profileReady, true);
      assert.equal(result.reconnectStarted.snapshot.firstViewHandle,
        result.selected.firstViewHandle);
      assert.equal(result.reconnectStarted.snapshot.titleStage, result.selected.titleStage);
      result.resumed = await until(() => readClient(page),
        state => state?.socketPhase === 2 && state.snapshotReceived && state.nativeTick >
          result.selected.nativeTick,
        'Resumed native snapshot');
      assertHomeWorld(result.resumed);
      assert.equal(result.resumed.profileReady, true);
      assert.equal(result.resumed.hasAccountData, true);
      assert.equal(result.resumed.titleStage, result.selected.titleStage);
      assert.equal(result.resumed.readyRendered, true);
      assert.equal(result.resumed.firstViewHandle, result.selected.firstViewHandle);
      assert.equal(result.resumed.settingsInitialized, true);
      assert.equal(result.resumed.settingsEquipDrops, result.selected.settingsEquipDrops);
      assert.equal(result.resumed.settingsScreenShake, result.selected.settingsScreenShake);
      result.resumedServer = await until(readSessions,
        sessions => sessions.some(connection => connection.id !== owner.id &&
          connection.session.group === owner.session.group &&
          connection.session.currentController && connection.session.identified &&
          connection.session.receipts > owner.session.receipts),
        'Server resumed logical owner');
      const resumedOwner = result.resumedServer.find(connection =>
        connection.session.group === owner.session.group &&
        connection.session.currentController);
      assert.equal(resumedOwner.session.worldInstance, owner.session.worldInstance);
      assert.equal(resumedOwner.session.acceptedRequests, owner.session.acceptedRequests);
      assert.equal(resumedOwner.session.requestAck, owner.session.requestAck);
      assert.equal(resumedOwner.session.unsupportedTypes, 0);
      assert.equal(resumedOwner.session.playing, false);
      assert.equal(result.resumed.nativeEpoch, result.selected.nativeEpoch);
      assert.equal(result.resumed.requestAck, result.selected.requestAck);
      result.resumedSockets = await page.evaluate(() => globalThis.homeSockets);
      assert.equal(result.resumedSockets.length, 2);
      assert.equal(result.resumedSockets[1].firstOpcode, 95);
      assert(result.resumedSockets[1].sent > 0 && result.resumedSockets[1].received > 0);
      result.logicalResumeVerified = true;
      await page.reload({ waitUntil: 'domcontentloaded' });
      result.storedAuthorization = await until(() => readClient(page),
        state => state?.network?.authorization.bearerVerified &&
          state.hasConnectionToken && state.snapshotReceived,
        'Stored token HTTP verification and native Hello');
      assert(requests.some(request => request.path === '/world/accounts/verify' &&
        request.method === 'POST'));
      await page.evaluate(() => homeClient.dispose());
      assert.deepEqual(errors, []);
      assert.deepEqual(external, []);
    } catch (error) {
      await page.screenshot({ path: path.join(output, `${name}-failure.png`) }).catch(() => {});
      throw error;
    } finally {
      result.lastClient = await readClient(page).catch(() => null);
      await context.close();
    }
  }
  await checkAuthorizationBoundaries();
} catch (error) {
  failure = String(error);
  throw error;
} finally {
  await browser?.close();
  await host?.close();
  await fs.writeFile(path.join(output, 'report.json'), `${JSON.stringify({
    schema: 'florr.client-home-network-browser-check/1',
    homepageComplete: false,
    readyStageDecoded: results.length === 3 &&
      results.every(result => result.selected?.titleStage === 7),
    readySceneDrawn: results.length === 3 &&
      results.every(result => result.ready?.readyRendered),
    readySceneVerified: false,
    wasmSha256: manifest.wasm.sha256,
    jsSha256: manifest.js.sha256,
    failure,
    results,
    authorizationChecks,
  }, null, 2)}\n`);
}
console.log(`Verified real native homepage I/O: ${results.length} viewports.`);
console.log(`Verified authorization rejection and HTTP/native isolation.`);
console.log(`Report: ${path.join(output, 'report.json')}`);
