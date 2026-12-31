import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import http from 'node:http';
import path from 'node:path';
import { parseArgs } from 'node:util';
import { fileURLToPath } from 'node:url';
import { launchBrowser } from '../browser.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../..');
const { values } = parseArgs({ options: {
  candidate: { type: 'string' },
  out: { type: 'string', default: 'reports/client/home-browser' },
  touch: { type: 'boolean', default: false },
} });
assert(values.candidate, '--candidate is required');
const candidate = path.resolve(root, values.candidate);
const output = path.resolve(root, values.out);
await fs.mkdir(output, { recursive: true });
const manifest = JSON.parse(await fs.readFile(path.join(candidate, 'manifest.json'), 'utf8'));
assert.equal(manifest.schema, 'florr.client-browser-candidate/2');
const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const assets = new Map();
for (const entry of [manifest.wasm, manifest.js, ...manifest.assets]) {
  const bytes = await fs.readFile(path.join(candidate, entry.path));
  assert.equal(hash(bytes), entry.sha256, `Changed candidate asset: ${entry.path}`);
  assets.set(`/${entry.path}`, bytes);
}
const types = { '.html': 'text/html', '.mjs': 'text/javascript',
  '.wasm': 'application/wasm', '.ttf': 'font/ttf', '.txt': 'text/plain',
  '.png': 'image/png' };
const requests = [];
const server = http.createServer((request, response) => {
  const url = new URL(request.url, 'http://localhost');
  const pathname = url.pathname === '/' ? '/index.html' : url.pathname;
  requests.push(pathname);
  const bytes = assets.get(pathname);
  response.writeHead(bytes ? 200 : 404, {
    'Content-Type': types[path.extname(pathname)] ?? 'application/octet-stream',
    'Cache-Control': 'no-store',
  }).end(bytes);
});
await new Promise((resolve, reject) => {
  server.once('error', reject);
  server.listen(0, '127.0.0.1', resolve);
});
const origin = `http://127.0.0.1:${server.address().port}/`;
const reports = [];
let browser;

async function checkTouchInput(page, context, output, name) {
  const client = await context.newCDPSession(page);
  const state = () => page.evaluate(() => globalThis.homeClient.snapshot());
  const point = text => page.evaluate(text => {
    const label = globalThis.homeLabels[text];
    if (!label) throw new Error(`Missing rendered label ${text}`);
    const canvas = document.getElementById('canvas');
    const bounds = canvas.getBoundingClientRect();
    return canvas.dataset.fakeLandscape === 'true'
      ? { x: bounds.left + bounds.width - label.y, y: bounds.top + label.x }
      : { x: bounds.left + label.x, y: bounds.top + label.y };
  }, text);
  const nextFrame = async () => {
    const previous = (await state()).frames;
    await page.waitForFunction(previous =>
      globalThis.homeClient.snapshot().frames >= previous + 2, previous);
    return state();
  };
  const send = async (type, contacts) => {
    await client.send('Input.dispatchTouchEvent', { type,
      touchPoints: contacts.map(([id, point]) => ({ id, ...point })) });
    return nextFrame();
  };
  await page.evaluate(() => {
    globalThis.homeTouchEvents = [];
    for (const type of ['touchstart', 'touchmove', 'touchend', 'touchcancel',
      'mousedown', 'mouseup']) {
      document.addEventListener(type, event => globalThis.homeTouchEvents.push({
        type, trusted: event.isTrusted, prevented: event.defaultPrevented,
        cancelable: event.cancelable,
        changed: [...(event.changedTouches ?? [])].map(touch => touch.identifier),
      }));
    }
  });
  const snapshots = [];
  let guest = await point('Play as guest');
  const discord = await point('Sign in with Discord');
  let sample = await send('touchStart', [[1, guest]]);
  assert.equal(sample.activeTouchContacts, 1);
  assert.equal(sample.guestSelected, false);
  assert.equal(sample.touchDeviceRegistered, true);
  assert.equal(sample.touchObserved, true);
  snapshots.push({ action: 'press-only', state: sample });
  await page.screenshot({ path: path.join(output, `${name}-touch-pressed.png`) });
  await send('touchMove', [[1, discord]]);
  sample = await send('touchEnd', []);
  assert.equal(sample.loginAction, 0, 'Cross-target release activated a login');
  assert.equal(sample.activeTouchContacts, 0);
  snapshots.push({ action: 'cross-target-end', state: sample });

  guest = await point('Play as guest');
  await send('touchStart', [[2, guest]]);
  await send('touchMove', [[2, { x: 4, y: 4 }]]);
  sample = await send('touchEnd', []);
  assert.equal(sample.loginAction, 0, 'Outside release activated a login');
  snapshots.push({ action: 'outside-end', state: sample });

  await send('touchStart', [[3, guest]]);
  await send('touchMove', [[3, { x: 4, y: 4 }]]);
  sample = await send('touchCancel', []);
  assert.equal(sample.loginAction, 0, 'Outside cancellation activated a login');
  assert.equal(sample.activeTouchContacts, 0);
  snapshots.push({ action: 'outside-cancel', state: sample });

  const nearby = { x: guest.x + 3, y: guest.y + 3 };
  await send('touchStart', [[4, guest]]);
  sample = await send('touchStart', [[4, guest], [5, nearby]]);
  assert.equal(sample.activeTouchContacts, 2);
  await send('touchMove', [[4, { x: 4, y: 4 }], [5, nearby]]);
  sample = await send('touchEnd', [[4, { x: 4, y: 4 }]]);
  assert.equal(sample.activeTouchContacts, 1);
  assert.equal(sample.guestSelected, false);
  snapshots.push({ action: 'independent-first-end', state: sample });
  await send('touchMove', [[5, { x: 4, y: 4 }]]);
  await send('touchMove', [[5, guest]]);
  sample = await send('touchEnd', []);
  assert.equal(sample.guestSelected, true, 'Return/end did not activate original owner');
  assert.equal(sample.activeTouchContacts, 0);
  snapshots.push({ action: 'return-and-end', state: sample });
  const events = await page.evaluate(() => globalThis.homeTouchEvents);
  assert(events.length > 0 && events.every(event => event.trusted));
  assert(events.every(event => !['mousedown', 'mouseup'].includes(event.type)),
    'Touch generated compatibility mouse events');
  assert(events.filter(event => event.cancelable && event.changed.length &&
    event.type !== 'touchmove').every(event => event.prevented));
  assert(events.filter(event => event.type === 'touchmove')
    .every(event => !event.prevented));
  await page.screenshot({ path: path.join(output, `${name}-touch-selected.png`) });

  await page.reload({ waitUntil: 'networkidle' });
  await page.waitForFunction(() => globalThis.homeClient || globalThis.homeClientError);
  guest = await point('Play as guest');
  await send('touchStart', [[6, guest]]);
  sample = await send('touchCancel', []);
  assert.equal(sample.guestSelected, true, 'Inside cancellation must follow original end path');
  assert.equal(sample.activeTouchContacts, 0);
  snapshots.push({ action: 'inside-cancel-as-end', state: sample });
  await client.detach();
  return { snapshots, events, clicked: sample,
    boundary: 'trusted Chromium touch events; candidate button input only, not original browser equivalence' };
}

try {
  browser = await launchBrowser();
  for (const device of [
    { name: 'desktop', viewport: { width: 1280, height: 720 }, deviceScaleFactor: 1 },
    { name: 'desktop-dpr2', viewport: { width: 1280, height: 720 }, deviceScaleFactor: 2 },
    { name: 'phone', viewport: { width: 390, height: 844 }, deviceScaleFactor: 3,
      isMobile: true, hasTouch: true,
      userAgent: 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) Mobile' },
  ]) {
    const context = await browser.newContext({ ...device, name: undefined,
      ...(values.touch ? { hasTouch: true } : {}),
      locale: 'en-US', serviceWorkers: 'block' });
    const errors = [];
    const unavailableIo = [];
    const external = [];
    await context.route('**/*', async route => {
      if (new URL(route.request().url()).origin === new URL(origin).origin) {
        await route.continue();
      } else {
        external.push(route.request().url());
        await route.abort('blockedbyclient');
      }
    });
    await context.addInitScript(() => {
      const labels = globalThis.homeLabels = {};
      const fillText = CanvasRenderingContext2D.prototype.fillText;
      CanvasRenderingContext2D.prototype.fillText = function(text, x, y, ...rest) {
        if (this.canvas.id === 'canvas') {
          const metrics = this.measureText(text);
          const size = Number.parseFloat(this.font.slice(4));
          const centerX = x + (this.textAlign === 'left' ? metrics.width / 2 : 0);
          const centerY = y +
            (metrics.actualBoundingBoxDescent - metrics.actualBoundingBoxAscent) / 2;
          const point = this.getTransform().transformPoint({ x: centerX, y: centerY });
          labels[text] = { x: point.x / devicePixelRatio,
            y: point.y / devicePixelRatio, size, alpha: this.globalAlpha };
        }
        return fillText.call(this, text, x, y, ...rest);
      };
    });
    const page = await context.newPage();
    page.on('pageerror', error => errors.push(String(error)));
    page.on('console', message => {
      if (message.type() !== 'error') return;
      const url = message.location().url;
      if (url === `${origin}world/accounts/policy` &&
          message.text().includes('404')) {
        unavailableIo.push({ url, error: message.text() });
      } else {
        errors.push(message.text());
      }
    });
    try {
      await page.goto(origin, { waitUntil: 'networkidle' });
      await page.waitForFunction(() => globalThis.homeClient || globalThis.homeClientError);
      const snapshot = await page.evaluate(() => {
        if (globalThis.homeClientError) throw new Error(globalThis.homeClientError);
        return globalThis.homeClient.snapshot();
      });
      assert(snapshot.initialized);
      assert(snapshot.frames > 0);
      const fakeLandscape = device.isMobile &&
        device.viewport.width < device.viewport.height;
      const expectedPixelWidth = (fakeLandscape ? device.viewport.height
        : device.viewport.width) * device.deviceScaleFactor;
      const expectedPixelHeight = (fakeLandscape ? device.viewport.width
        : device.viewport.height) * device.deviceScaleFactor;
      assert.equal(snapshot.pixelWidth, expectedPixelWidth);
      assert.equal(snapshot.pixelHeight, expectedPixelHeight);
      assert.equal(snapshot.titleFontSize, device.isMobile ? 60 : 80);
      let embeddedAssets;
      if (manifest.runtime.resourceCarrier === 'client.mjs') {
        embeddedAssets = await page.evaluate(async () => ({
          fonts: [...document.fonts].map(font => ({
            family: font.family, weight: font.weight, style: font.style,
            status: font.status,
          })),
          icons: await Promise.all([...document.head.querySelectorAll('link')]
            .map(async link => {
              const image = new Image();
              image.src = link.href;
              await image.decode();
              return { rel: link.rel, sizes: link.sizes.value, type: link.type,
                embedded: link.href.startsWith('data:' + 'image/png;base64,'),
                width: image.naturalWidth, height: image.naturalHeight };
            })),
        }));
        assert.deepEqual(embeddedAssets.fonts, [
          { family: 'Game', weight: '700', style: 'normal', status: 'loaded' },
        ]);
        assert.deepEqual(embeddedAssets.icons, [
          { rel: 'icon', sizes: '32x32', type: 'image/png', embedded: true,
            width: 32, height: 32 },
          { rel: 'icon', sizes: '16x16', type: 'image/png', embedded: true,
            width: 16, height: 16 },
          { rel: 'apple-touch-icon', sizes: '', type: 'image/png', embedded: true,
            width: 180, height: 180 },
        ]);
      }
      const labels = await page.evaluate(() => globalThis.homeLabels);
      assert(labels['florr.io']);
      const guest = labels['Play as guest'];
      assert(guest);
      const guestPointer = await page.evaluate(label => {
        const canvas = document.getElementById('canvas');
        const bounds = canvas.getBoundingClientRect();
        return canvas.dataset.fakeLandscape === 'true'
          ? { x: bounds.left + bounds.width - label.y,
              y: bounds.top + label.x }
          : label;
      }, guest);
      const pixels = await page.evaluate(() => {
        const canvas = document.getElementById('canvas');
        const data = canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height).data;
        let opaque = 0, nonwhite = 0;
        for (let i = 0; i < data.length; i += 4) {
          if (data[i + 3]) {
            ++opaque;
            if (data[i] !== 255 || data[i + 1] !== 255 || data[i + 2] !== 255) ++nonwhite;
          }
        }
        return { opaque, nonwhite, total: canvas.width * canvas.height };
      });
      assert(pixels.opaque > 1000 && pixels.nonwhite > 1000, 'Blank homepage canvas');
      await page.screenshot({ path: path.join(output, `${device.name}.png`) });
      let touch;
      if (values.touch) {
        touch = await checkTouchInput(page, context, output, device.name);
      } else {
        await page.mouse.move(guestPointer.x, guestPointer.y);
        await page.mouse.down();
        await page.screenshot({ path: path.join(output, `${device.name}-pressed.png`) });
        await page.mouse.up();
      }
      await page.waitForFunction(() => globalThis.homeClient.snapshot().loginAction === 1);
      const clicked = await page.evaluate(() => globalThis.homeClient.snapshot());
      assert.equal(clicked.identityAction, 3);
      assert.equal(clicked.guestSelected, true);
      assert.equal(clicked.profileReady, false);
      assert.equal(clicked.hasAccountData, false);
      await page.screenshot({ path: path.join(output, `${device.name}-selected.png`) });
      await page.setViewportSize({ width: device.viewport.width - 20, height: device.viewport.height });
      await page.waitForFunction(expected =>
        globalThis.homeClient.snapshot().pixelWidth === expected,
      (fakeLandscape ? device.viewport.height : device.viewport.width - 20) *
        device.deviceScaleFactor);
      await page.evaluate(() => globalThis.homeClient.dispose());
      const disposed = await page.evaluate(() => globalThis.homeClient.snapshot()).catch(() => null);
      reports.push({ device, snapshot, clicked, disposed, labels, pixels, errors,
        unavailableIo, external, embeddedAssets, touch });
      assert.deepEqual(errors, []);
      assert.deepEqual(external, []);
    } finally {
      await context.close();
    }
  }
  if (manifest.runtime.browserEntry === 'client.mjs') {
    assert.deepEqual([...new Set(requests.filter(route => /\.[cm]?js$/.test(route)))],
      ['/client.mjs'], 'Homepage loaded a script outside the linked Emscripten artifact');
  }
  if (manifest.runtime.resourceCarrier === 'client.mjs') {
    assert.deepEqual(manifest.assets.map(asset => asset.path), ['index.html']);
    assert(!requests.some(route => route.startsWith('/assets/')),
      'Homepage requested an asset outside the two client artifacts');
  }
} finally {
  await browser?.close();
  await new Promise(resolve => server.close(resolve));
  await fs.writeFile(path.join(output, 'report.json'), `${JSON.stringify({
    schema: 'florr.client-home-browser-check/1',
    homepageComplete: false,
    authorizationConnected: false,
    input: values.touch ? 'trusted-touch' : 'mouse',
    wasmSha256: manifest.wasm.sha256,
    jsSha256: manifest.js.sha256,
    reports, requests,
  }, null, 2)}\n`);
}
console.log(`Verified candidate startup and ${values.touch ? 'trusted touch' : 'mouse'} Guest input: ${reports.length} viewports.`);
console.log(`Report: ${path.join(output, 'report.json')}`);
