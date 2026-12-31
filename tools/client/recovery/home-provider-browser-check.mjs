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
  out: { type: 'string', default: 'reports/client/home-provider' },
} });
assert(values.candidate, '--candidate is required');
const candidate = path.resolve(root, values.candidate);
const output = path.resolve(root, values.out);
await fs.mkdir(output, { recursive: true });
const manifest = JSON.parse(await fs.readFile(path.join(candidate, 'manifest.json'), 'utf8'));
const results = [];
let host, browser, failure;

function observe() {
  const observed = globalThis.providerObservation = { labels: {}, writes: [] };
  const storage = localStorage;
  Object.defineProperty(globalThis, 'localStorage', { configurable: true,
    value: new Proxy(storage, {
      get(target, key) {
        const value = Reflect.get(target, key, target);
        return typeof value === 'function' ? value.bind(target) : value;
      },
      set(target, key, value) {
        const result = Reflect.set(target, key, value, target);
        if (key === 'cp6_oauth2_state') {
          observed.writes.push(String(value));
          void globalThis.recordProviderWrite({
            value: String(value), stored: storage.getItem(key),
          });
        }
        return result;
      },
    }),
  });
  const fillText = CanvasRenderingContext2D.prototype.fillText;
  CanvasRenderingContext2D.prototype.fillText = function(text, x, y, ...rest) {
    if (this.canvas.id === 'canvas') {
      const metrics = this.measureText(text);
      const direction = this.textAlign === 'center' ? 0
        : this.textAlign === 'right' || this.textAlign === 'end' ? -1 : 1;
      const point = this.getTransform().transformPoint({
        x: x + direction * metrics.width / 2,
        y: y + (metrics.actualBoundingBoxDescent - metrics.actualBoundingBoxAscent) / 2,
      });
      observed.labels[text] = {
        x: point.x / devicePixelRatio, y: point.y / devicePixelRatio,
        time: performance.now(),
      };
    }
    return fillText.call(this, text, x, y, ...rest);
  };
}

async function state(page) {
  return page.evaluate(() => {
    if (globalThis.homeClientError) throw new Error(globalThis.homeClientError);
    const current = globalThis.homeClient?.snapshot();
    return current ? {
      frames: current.frames, scale: current.scale, page: current.page,
      profileReady: current.profileReady, readyChecked: current.readyChecked,
      accountRendered: current.accountPageRendered, accountAlpha: current.accountPanelAlpha,
      guestSelected: current.guestSelected, pending: current.oauth2LoginPending,
      titleStage: current.titleStage, readyProgress: current.readyVisualProgress,
    } : null;
  });
}

async function label(page, text) {
  await page.waitForFunction(text => {
    const point = globalThis.providerObservation?.labels[text];
    return point && performance.now() - point.time < 150;
  }, text);
  return page.evaluate(text => providerObservation.labels[text], text);
}

async function screenPoint(page, point) {
  return page.evaluate(point => {
    const canvas = document.getElementById('canvas');
    const bounds = canvas.getBoundingClientRect();
    return canvas.dataset.fakeLandscape === 'true'
      ? { x: bounds.left + bounds.width - point.y, y: bounds.top + point.x }
      : { x: bounds.left + point.x, y: bounds.top + point.y };
  }, point);
}

async function click(page, point) {
  const screen = await screenPoint(page, point);
  await page.mouse.move(screen.x, screen.y);
  await page.mouse.down();
  await page.waitForTimeout(80);
  await page.mouse.up();
}

async function check(device, surface, provider) {
  const { name, ...options } = device;
  const context = await browser.newContext({
    ...options, locale: 'en-US', serviceWorkers: 'block',
  });
  const result = { device: name, surface, provider, errors: [], external: [], scripts: [] };
  results.push(result);
  const writes = [];
  let completeWrite;
  const firstWrite = new Promise(resolve => { completeWrite = resolve; });
  await context.exposeBinding('recordProviderWrite', (_, value) => {
    writes.push(value);
    completeWrite();
  });
  const page = await context.newPage();
  page.setDefaultTimeout(15000);
  const watchdog = setTimeout(() => { void context.close(); }, 45000);
  await context.addInitScript(observe);
  let completeNavigation, rejectNavigation;
  const navigated = new Promise((resolve, reject) => {
    completeNavigation = resolve;
    rejectNavigation = reject;
  });
  // Attach immediately so a failed observation cannot become an unhandled rejection.
  void navigated.catch(() => {});
  await context.route('**/*', async route => {
    const url = new URL(route.request().url());
    if (url.origin === new URL(host.url).origin) {
      await route.continue();
      return;
    }
    result.external.push(url.origin + url.pathname);
    try {
      assert.equal(route.request().isNavigationRequest(), true);
      assert.equal(url.origin + url.pathname, provider === 'discord'
        ? 'https://discord.com/api/oauth2/authorize'
        : 'https://appleid.apple.com/auth/authorize');
      assert.equal(route.request().method(), 'GET');
      const generated = url.searchParams.get('state');
      assert.match(generated, /^[a-zA-Z0-9]{32}$/);
      let timer;
      try {
        await Promise.race([firstWrite, new Promise((_, reject) => {
          timer = setTimeout(() => reject(new Error('No state storage observation')), 5000);
        })]);
      } finally {
        clearTimeout(timer);
      }
      assert(writes.length === 1 && writes[0].value === generated &&
        writes[0].stored === generated, 'State storage must precede navigation');
      const query = [...url.searchParams];
      assert.deepEqual(query, [
        ['response_type', 'code'],
        ['client_id', provider === 'discord' ? '994839766535241769' : 'io.m28.florrio.appleid'],
        ['redirect_uri', provider === 'discord' ? 'https://florr.io/?oauth2=discord'
          : 'https://oauth2.florr.io/callback?oauth2=appleid'],
        ['scope', provider === 'discord' ? 'identify email' : 'email'],
        ['state', generated],
        ...(provider === 'appleid' ? [['response_mode', 'form_post']] : []),
      ]);
      result.navigation = {
        endpoint: url.origin + url.pathname,
        query: query.map(([key, value]) => [key, key === 'state' ? '<32-base62>' : value]),
        storageWrites: writes.length,
        storageBeforeNavigation: true, readyChecked: false,
      };
      await route.fulfill({ status: 200, contentType: 'text/html',
        body: '<!doctype html><title>Intercepted provider navigation</title>' });
      completeNavigation();
    } catch (error) {
      rejectNavigation(error);
      await route.abort('blockedbyclient');
    }
  });
  page.on('pageerror', error => result.errors.push(String(error)));
  page.on('console', message => {
    if (message.type() === 'error') result.errors.push(message.text());
  });
  page.on('request', request => {
    if (request.resourceType() === 'script')
      result.scripts.push(new URL(request.url()).pathname);
  });
  try {
    await page.goto(host.url, { waitUntil: 'domcontentloaded' });
    await label(page, 'Play as guest');
    if (surface === 'account') {
      await click(page, await label(page, 'Play as guest'));
      await page.waitForFunction(() => {
        const current = globalThis.homeClient?.snapshot();
        return current?.profileReady && current.readyVisualProgress > 0.9999;
      }, undefined, { timeout: 20000 });
      const scale = (await state(page)).scale / device.deviceScaleFactor;
      await click(page, { x: 82.5 * scale, y: 32.5 * scale });
      await page.waitForFunction(() => {
        const current = homeClient.snapshot();
        return current.page === 2 && current.accountPageRendered &&
          current.accountPanelAlpha > 0.9999;
      });
    }
    const text = provider === 'discord' ? 'Sign in with Discord' : 'Sign in with Apple';
    let point = await screenPoint(page, await label(page, text));
    result.before = await state(page);
    assert.equal(result.before.readyChecked, false);
    result.canvasColors = await page.evaluate(() => {
      const canvas = document.getElementById('canvas');
      const pixels = canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height).data;
      const colors = new Set();
      for (let index = 0; index < pixels.length; index += 1600)
        colors.add(`${pixels[index]},${pixels[index + 1]},${pixels[index + 2]}`);
      return colors.size;
    });
    assert(result.canvasColors > 4, 'Blank candidate canvas');
    result.cancelledReleaseExercised = surface === 'title';
    if (surface === 'title') {
      await page.mouse.move(point.x, point.y);
      await page.mouse.down();
      await page.waitForTimeout(100);
      assert.deepEqual(result.external, [], 'Press must not navigate');
      await page.mouse.move(1, 1);
      await page.mouse.up();
      await page.waitForTimeout(100);
      assert.deepEqual(result.external, [], 'Cancelled release must not navigate');
      assert.equal(await page.evaluate(() => providerObservation.writes.length), 0);
      point = await screenPoint(page, await label(page, text));
    }
    await page.mouse.move(point.x, point.y);
    await page.mouse.down();
    await page.waitForTimeout(100);
    assert.deepEqual(result.external, []);
    await page.screenshot({ path: path.join(output, `${name}-${surface}-${provider}-pressed.png`) });
    await page.mouse.up();
    let timer;
    try {
      await Promise.race([
        navigated,
        new Promise((_, reject) => {
          timer = setTimeout(() => reject(new Error('Provider navigation timed out')), 10000);
        }),
      ]);
    } finally {
      clearTimeout(timer);
    }
    assert.equal(result.external.length, 1);
    assert.deepEqual(result.errors, []);
    assert.deepEqual([...new Set(result.scripts)], ['/client.mjs']);
  } catch (error) {
    result.lastState = await state(page).catch(() => null);
    throw error;
  } finally {
    clearTimeout(watchdog);
    await context.close();
  }
}

try {
  host = await startHomeServer({ candidate,
    ...(values.native ? { nativeBinary: path.resolve(root, values.native) } : {}) });
  browser = await launchBrowser();
  for (const device of [
    { name: 'desktop', viewport: { width: 1280, height: 720 }, deviceScaleFactor: 1 },
    { name: 'desktop-dpr2', viewport: { width: 1280, height: 720 }, deviceScaleFactor: 2 },
    { name: 'phone', viewport: { width: 390, height: 844 }, deviceScaleFactor: 3,
      isMobile: true, hasTouch: true,
      userAgent: 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) Mobile' },
  ]) {
    for (const surface of ['title', 'account'])
      for (const provider of ['discord', 'appleid'])
        await check(device, surface, provider);
  }
} catch (error) {
  failure = error;
} finally {
  await browser?.close();
  await host?.close();
  await fs.writeFile(path.join(output, 'report.json'), `${JSON.stringify({
    schema: 'florr.client-home-provider-browser-check/1',
    wasmSha256: manifest.wasm.sha256, jsSha256: manifest.js.sha256,
    providerNetworkAccessed: false, credentialsSubmitted: false, readyClicked: false,
    stateProducerEquivalent: false, originalAuthorizationEquivalent: false,
    originalPageEquivalent: false, homepageComplete: false,
    results, failure: failure?.stack ?? null,
  }, null, 2)}\n`);
}
if (failure) throw failure;
console.log(`Verified natural provider navigation: ${results.length} cases.`);
console.log(`Report: ${path.join(output, 'report.json')}`);
