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
  out: { type: 'string', default: 'reports/client/settings-touch-browser' },
} });
assert(values.candidate, '--candidate is required');
const candidate = path.resolve(root, values.candidate);
const output = path.resolve(root, values.out);
await fs.mkdir(output, { recursive: true });
const manifest = JSON.parse(await fs.readFile(path.join(candidate, 'manifest.json'), 'utf8'));
const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const assets = new Map();
for (const entry of [manifest.wasm, manifest.js, ...manifest.assets]) {
  const bytes = await fs.readFile(path.join(candidate, entry.path));
  assert.equal(hash(bytes), entry.sha256);
  assets.set(`/${entry.path}`, bytes);
}
const types = { '.html': 'text/html', '.mjs': 'text/javascript',
  '.wasm': 'application/wasm', '.ttf': 'font/ttf', '.txt': 'text/plain',
  '.png': 'image/png' };
const server = http.createServer((request, response) => {
  const pathname = new URL(request.url, 'http://localhost').pathname;
  const bytes = assets.get(pathname === '/' ? '/index.html' : pathname);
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
const browser = await launchBrowser();
const context = await browser.newContext({
  viewport: { width: 390, height: 844 },
  deviceScaleFactor: 3,
  isMobile: true,
  hasTouch: true,
  userAgent: 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) Mobile',
  locale: 'en-US',
  serviceWorkers: 'block',
});
await context.route('**/*', async route => {
  if (new URL(route.request().url()).origin === new URL(origin).origin)
    await route.continue();
  else await route.abort('blockedbyclient');
});
await context.addInitScript(() => {
  const labels = globalThis.homeLabels = {};
  const fillText = CanvasRenderingContext2D.prototype.fillText;
  CanvasRenderingContext2D.prototype.fillText = function(text, x, y, ...rest) {
    if (this.canvas.id === 'canvas') {
      const metrics = this.measureText(text);
      const centerX = x + (this.textAlign === 'left' ? metrics.width / 2 : 0);
      const centerY = y +
        (metrics.actualBoundingBoxDescent - metrics.actualBoundingBoxAscent) / 2;
      const point = this.getTransform().transformPoint({x: centerX, y: centerY});
      labels[text] = {x: point.x / devicePixelRatio, y: point.y / devicePixelRatio};
    }
    return fillText.call(this, text, x, y, ...rest);
  };
});
const page = await context.newPage();
await page.goto(`${origin}index.html`, { waitUntil: 'commit' });
await page.waitForFunction(() => globalThis.homeClient || globalThis.homeClientError);
const state = () => page.evaluate(() => {
  if (globalThis.homeClientError) throw new Error(globalThis.homeClientError);
  return globalThis.homeClient.snapshot();
});
await page.waitForFunction(() => globalThis.homeLabels?.['Play as guest']);
const toScreen = async point => page.evaluate(point => {
  const canvas = document.getElementById('canvas');
  const bounds = canvas.getBoundingClientRect();
  return canvas.dataset.fakeLandscape === 'true'
    ? {x: bounds.left + bounds.width - point.y, y: bounds.top + point.x}
    : {x: bounds.left + point.x, y: bounds.top + point.y};
}, point);
const labelPoint = text => page.evaluate(text => globalThis.homeLabels[text], text);
const touch = await page.context().newCDPSession(page);
const frame = async () => {
  const before = (await state()).frames;
  await page.waitForFunction(before => globalThis.homeClient.snapshot().frames > before, before);
  return state();
};
const send = async (type, contacts) => {
  await touch.send('Input.dispatchTouchEvent', {
    type, touchPoints: contacts.map(([id, point]) => ({id, ...point})),
  });
  return frame();
};
const guest = await toScreen(await labelPoint('Play as guest'));
await send('touchStart', [[1, guest]]);
const selected = await send('touchEnd', []);
assert.equal(selected.guestSelected, true);
await page.keyboard.press('Escape');
await page.waitForFunction(() => globalThis.homeClient.snapshot().settingsPageRendered);
await page.waitForTimeout(180);
const anchor = await labelPoint('Language');
assert(anchor && Number.isFinite(anchor.x) && Number.isFinite(anchor.y));
const start = await toScreen({x: anchor.x + 70, y: anchor.y + 55});
const end = await toScreen({x: anchor.x + 70, y: anchor.y - 170});
const before = (await state()).settingsScrollY;
await send('touchStart', [[2, start]]);
await send('touchMove', [[2, end]]);
await send('touchEnd', []);
await page.waitForTimeout(120);
const after = await state();
assert(after.settingsScrollY > before,
  `Settings touch scroll did not advance: ${before} -> ${after.settingsScrollY}`);
await page.screenshot({path: path.join(output, 'phone-settings-touch-scroll.png')});
await fs.writeFile(path.join(output, 'report.json'), JSON.stringify({
  passed: true, before, after: after.settingsScrollY,
  activeTouchContacts: after.activeTouchContacts,
  candidate: manifest.wasm.sha256,
}, null, 2) + '\n');
await touch.detach();
await context.close();
await browser.close();
await new Promise(resolve => server.close(resolve));
console.log(`Verified Settings touch scroll: ${before} -> ${after.settingsScrollY}`);
