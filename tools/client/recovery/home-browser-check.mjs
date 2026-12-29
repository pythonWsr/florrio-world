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
      await page.mouse.move(guestPointer.x, guestPointer.y);
      await page.mouse.down();
      await page.screenshot({ path: path.join(output, `${device.name}-pressed.png`) });
      await page.mouse.up();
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
        unavailableIo, external });
      assert.deepEqual(errors, []);
      assert.deepEqual(external, []);
    } finally {
      await context.close();
    }
  }
} finally {
  await browser?.close();
  await new Promise(resolve => server.close(resolve));
  await fs.writeFile(path.join(output, 'report.json'), `${JSON.stringify({
    schema: 'florr.client-home-browser-check/1',
    homepageComplete: false,
    authorizationConnected: false,
    wasmSha256: manifest.wasm.sha256,
    jsSha256: manifest.js.sha256,
    reports, requests,
  }, null, 2)}\n`);
}
console.log(`Verified candidate startup and natural guest clicks: ${reports.length} viewports.`);
console.log(`Report: ${path.join(output, 'report.json')}`);
