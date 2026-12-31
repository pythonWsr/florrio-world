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
  out: { type: 'string', default: 'reports/client/home-changelog' },
  'native-timeout-ms': { type: 'string', default: '15000' },
} });
assert(values.candidate, '--candidate is required');
const candidate = path.resolve(root, values.candidate);
const output = path.resolve(root, values.out);
await fs.mkdir(output, { recursive: true });
const manifest = JSON.parse(await fs.readFile(
  path.join(candidate, 'manifest.json'), 'utf8'));
const results = [];
let host;
let browser;
let failure;

async function state(page) {
  return page.evaluate(() => {
    if (globalThis.homeClientError) throw new Error(globalThis.homeClientError);
    if (!globalThis.homeClient) return null;
    const current = globalThis.homeClient.snapshot();
    return {
      page: current.page, scale: current.scale,
      initialized: current.initialized, profileReady: current.profileReady,
      rendered: current.changelogPageRendered,
      alpha: current.changelogPanelAlpha,
      scroll: current.changelogScrollY,
      contentHeight: current.changelogContentHeight,
      attention: current.changelogAttention,
      acknowledged: current.changelogAcknowledged,
      readyChecked: current.readyChecked,
      contacts: current.activeTouchContacts,
    };
  });
}

async function until(page, predicate, description) {
  const deadline = Date.now() + 15000;
  let current;
  do {
    current = await state(page);
    if (predicate(current)) return current;
    await page.waitForTimeout(40);
  } while (Date.now() < deadline);
  throw new Error(`${description}: ${JSON.stringify(current)}`);
}

function observe() {
  if (!sessionStorage.changelogReadSeeded) {
    localStorage.changelog = btoa('en_US\0old\0');
    sessionStorage.changelogReadSeeded = 'true';
  }
  globalThis.changelogWrites = [];
  const storage = localStorage;
  Object.defineProperty(window, 'localStorage', {
    configurable: true,
    value: new Proxy(storage, {
      get(target, key) {
        const value = Reflect.get(target, key, target);
        return typeof value === 'function' ? value.bind(target) : value;
      },
      set(target, key, value) {
        if (key === 'changelog') globalThis.changelogWrites.push(value);
        return Reflect.set(target, key, value, target);
      },
    }),
  });
  globalThis.changelogTransforms = [];
  const setTransform = CanvasRenderingContext2D.prototype.setTransform;
  CanvasRenderingContext2D.prototype.setTransform = function(...args) {
    const result = setTransform.apply(this, args);
    const scale = globalThis.changelogObservationScale;
    if (scale && this.canvas.id === 'canvas') {
      const matrix = this.getTransform();
      if (Math.abs(matrix.e / scale - 142.5) < 1 &&
          Math.abs(matrix.f / scale - 32.5) < 1) {
        globalThis.changelogTransforms.push([
          Math.hypot(matrix.a, matrix.b) / scale,
          Math.atan2(matrix.b, matrix.a),
        ]);
        if (globalThis.changelogTransforms.length > 120)
          globalThis.changelogTransforms.shift();
      }
    }
    return result;
  };
  globalThis.homeLabels = {};
  globalThis.changelogTouchEvents = [];
  for (const type of ['touchstart', 'touchmove', 'touchend'])
    document.addEventListener(type, event => {
      globalThis.changelogTouchEvents.push({type, trusted: event.isTrusted});
    }, {capture: true, passive: true});
  const fillText = CanvasRenderingContext2D.prototype.fillText;
  CanvasRenderingContext2D.prototype.fillText = function(text, x, y, ...rest) {
    if (this.canvas.id === 'canvas') {
      const metrics = this.measureText(text);
      const point = this.getTransform().transformPoint({
        x: x + (this.textAlign === 'left' ? metrics.width / 2 : 0),
        y: y + (metrics.actualBoundingBoxDescent - metrics.actualBoundingBoxAscent) / 2,
      });
      globalThis.homeLabels[text] = {
        x: point.x / devicePixelRatio, y: point.y / devicePixelRatio,
      };
    }
    return fillText.call(this, text, x, y, ...rest);
  };
}

async function point(page, position) {
  return page.evaluate(position => {
    const canvas = document.getElementById('canvas');
    const bounds = canvas.getBoundingClientRect();
    return canvas.dataset.fakeLandscape === 'true'
      ? { x: bounds.left + bounds.width - position.y, y: bounds.top + position.x }
      : { x: bounds.left + position.x, y: bounds.top + position.y };
  }, position);
}

async function click(page, position) {
  const screen = await point(page, position);
  await page.mouse.move(screen.x, screen.y);
  await page.mouse.down();
  await page.waitForTimeout(45);
  await page.mouse.up();
}

async function check(device) {
  const { name, ...options } = device;
  const context = await browser.newContext({
    ...options, locale: 'en-US', serviceWorkers: 'block',
  });
  const result = { device, errors: [], external: [], scripts: [] };
  results.push(result);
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
    await until(page, current => current?.initialized, 'Homepage startup');
    await page.waitForFunction(() => globalThis.homeLabels['Play as guest']);
    await click(page, await page.evaluate(() => globalThis.homeLabels['Play as guest']));
    result.selected = await until(page, current => current?.profileReady, 'Guest profile');
    await page.waitForTimeout(800);
    result.unread = await until(page, current => current?.attention, 'Unread attention');
    assert.equal(result.unread.acknowledged, false);
    await page.evaluate(scale => { globalThis.changelogObservationScale = scale; },
      result.unread.scale);
    await page.waitForTimeout(1100);
    result.emphasis = await page.evaluate(() => globalThis.changelogTransforms);
    assert(result.emphasis.length > 10, 'No rendered Changelog button samples');
    const scales = result.emphasis.map(value => value[0]);
    const angles = result.emphasis.map(value => value[1]);
    assert(Math.max(...scales) - Math.min(...scales) > 0.05,
      'Unread button scale did not animate');
    assert(Math.max(...angles) - Math.min(...angles) > 0.1,
      'Unread button rotation did not animate');
    assert.deepEqual(await page.evaluate(() => globalThis.changelogWrites), []);
    await page.screenshot({ path: path.join(output, `${name}-unread.png`) });
    const logical = async (x, y) => {
      const scale = (await state(page)).scale / device.deviceScaleFactor;
      return { x: x * scale, y: y * scale };
    };
    // The ordinary Guest toolbar has Settings, Account, then Changelog.
    const toolbarPoint = await point(page, await logical(142.5, 32.5));
    await page.mouse.move(toolbarPoint.x, toolbarPoint.y);
    await page.mouse.down();
    await page.waitForTimeout(100);
    result.pressed = await state(page);
    assert.notEqual(result.pressed.page, 3);
    assert.equal(result.pressed.attention, true);
    assert.deepEqual(await page.evaluate(() => globalThis.changelogWrites), []);
    await page.mouse.up();
    result.opened = await until(page, current =>
      current?.page === 3 && current.rendered && current.alpha > 0.99,
    'Changelog reveal');
    assert(result.opened.contentHeight > 1000);
    assert.equal(result.opened.scroll, 0);
    assert.equal(result.opened.attention, false);
    assert.equal(result.opened.acknowledged, true);
    result.readRecord = await page.evaluate(() => ({
      value: localStorage.changelog, writes: globalThis.changelogWrites,
      decoded: atob(localStorage.changelog),
    }));
    assert.match(result.readRecord.decoded, /^en_US\0\d{1,10}\0$/);
    assert.deepEqual(result.readRecord.writes, [result.readRecord.value]);
    await page.waitForFunction(() => globalThis.homeLabels['December 21st 2025']);
    await page.screenshot({ path: path.join(output, `${name}-opened.png`) });

    const scrollPoint = await point(page, await logical(250, 300));
    await page.mouse.move(scrollPoint.x, scrollPoint.y);
    await page.mouse.down();
    const dragEnd = await point(page, await logical(250, 180));
    await page.mouse.move(dragEnd.x, dragEnd.y, {steps: 6});
    await page.mouse.up();
    await page.waitForTimeout(160);
    result.mouseDragged = await state(page);
    assert.equal(result.mouseDragged.scroll, 0, 'Mouse drag created a gesture');

    if (device.hasTouch) {
      if (device.isMobile) {
        await page.mouse.wheel(0, 180);
        await page.waitForTimeout(160);
        result.wheelIgnored = await state(page);
        assert.equal(result.wheelIgnored.scroll, 0, 'Touch physics accepted wheel');
      }
      const touch = await context.newCDPSession(page);
      try {
        const send = async (type, contacts) => {
          await touch.send('Input.dispatchTouchEvent', {
            type, touchPoints: contacts.map(([id, position]) => ({id, ...position})),
          });
          await page.evaluate(() => new Promise(resolve =>
            requestAnimationFrame(() => requestAnimationFrame(resolve))));
          return state(page);
        };
        result.touchStarted = await send('touchStart', [[71, scrollPoint]]);
        assert.equal(result.touchStarted.contacts, 1);
        result.touchMoved = await send('touchMove', [[71, dragEnd]]);
        assert(result.touchMoved.scroll > 0, 'Real touch did not move content');
        const outside = await point(page, await logical(250, 90));
        result.touchOutside = await send('touchMove', [[71, outside]]);
        assert(result.touchOutside.scroll > result.touchMoved.scroll,
          'Gesture ownership was lost outside the viewport');
        const other = await point(page, await logical(300, 300));
        result.twoTouches = await send('touchStart', [[71, outside], [72, other]]);
        assert.equal(result.twoTouches.contacts, 2);
        result.oneTouch = await send('touchEnd', [[71, outside]]);
        assert.equal(result.oneTouch.contacts, 1);
        result.touchEnded = await send('touchEnd', []);
        assert.equal(result.touchEnded.contacts, 0);
        result.trustedTouches = await page.evaluate(() => globalThis.changelogTouchEvents);
        assert(result.trustedTouches.length >= 6);
        assert(result.trustedTouches.every(event => event.trusted));
      } finally {
        await touch.detach();
      }
      result.scrolled = await until(page, current => current?.scroll > 20,
        'Changelog trusted touch scroll');
    } else {
      await page.mouse.wheel(0, 180);
      result.scrolled = await until(page, current => current?.scroll > 20, 'Changelog wheel');
    }
    assert(result.scrolled.scroll < result.scrolled.contentHeight);
    await page.screenshot({ path: path.join(output, `${name}-scrolled.png`) });
    result.pixels = await page.evaluate(() => {
      const canvas = document.getElementById('canvas');
      const {data} = canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height);
      const colors = new Set();
      for (let index = 0; index < data.length; index += 4 * 101)
        colors.add(`${data[index]},${data[index + 1]},${data[index + 2]},${data[index + 3]}`);
      return colors.size;
    });
    assert(result.pixels > 20, 'Blank Changelog canvas');

    const closePosition = await logical(483.57, 90.6);
    const closePoint = await point(page, closePosition);
    await page.mouse.move(closePoint.x, closePoint.y);
    await page.waitForFunction(() =>
      getComputedStyle(document.getElementById('canvas')).cursor === 'pointer');
    result.closeCursor = await page.evaluate(() =>
      getComputedStyle(document.getElementById('canvas')).cursor);
    assert.equal(result.closeCursor, 'pointer');
    await click(page, closePosition);
    result.closed = await until(page, current =>
      current?.page === 0 && current.alpha < 0.0001, 'Changelog close');
    await click(page, await logical(142.5, 32.5));
    result.reopened = await until(page, current =>
      current?.page === 3 && current.alpha > 0.99, 'Changelog reopen');
    assert(result.reopened.scroll > 20, 'Reopening discarded the scroll position');

    await page.setViewportSize({
      width: device.viewport.width - 20, height: device.viewport.height,
    });
    await page.waitForTimeout(150);
    result.resized = await state(page);
    assert.equal(result.resized.page, 3);
    assert.equal(result.resized.rendered, true);
    assert.equal(result.resized.readyChecked, false);
    await page.screenshot({ path: path.join(output, `${name}-resized.png`) });
    assert.deepEqual(await page.evaluate(() => globalThis.changelogWrites),
      [result.readRecord.value], 'Close/reopen must not write again');
    await page.reload({ waitUntil: 'domcontentloaded' });
    await until(page, current => current?.initialized, 'Reload startup');
    await page.waitForFunction(() => globalThis.homeLabels['Play as guest']);
    await click(page, await page.evaluate(() => globalThis.homeLabels['Play as guest']));
    result.reloaded = await until(page, current =>
      current?.profileReady && !current.attention, 'Read state after reload');
    assert.equal(result.reloaded.readyChecked, false);
    assert.equal(await page.evaluate(() => localStorage.changelog), result.readRecord.value);
    assert.deepEqual(await page.evaluate(() => globalThis.changelogWrites), []);
    assert.deepEqual(result.errors, []);
    assert.deepEqual(result.external, []);
    assert.deepEqual([...new Set(result.scripts)], ['/client.mjs']);
    await page.evaluate(() => globalThis.homeClient.dispose());
  } catch (error) {
    result.lastState = await state(page).catch(() => null);
    await page.screenshot({ path: path.join(output, `${name}-failure.png`) }).catch(() => {});
    throw error;
  } finally {
    await context.close();
  }
}

try {
  host = await startHomeServer({ candidate,
    ...(values.native ? { nativeBinary: path.resolve(root, values.native) } : {}),
    startupTimeoutMs: Number(values['native-timeout-ms']) });
  browser = await launchBrowser();
  for (const device of [
    { name: 'desktop', viewport: { width: 1280, height: 720 }, deviceScaleFactor: 1 },
    { name: 'desktop-dpr2', viewport: { width: 1280, height: 720 }, deviceScaleFactor: 2 },
    { name: 'desktop-touch', viewport: { width: 1280, height: 720 },
      deviceScaleFactor: 1, hasTouch: true },
    { name: 'phone', viewport: { width: 390, height: 844 }, deviceScaleFactor: 3,
      isMobile: true, hasTouch: true,
      userAgent: 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) Mobile' },
  ]) await check(device);
} catch (error) {
  failure = error;
} finally {
  await browser?.close();
  await host?.close();
  await fs.writeFile(path.join(output, 'report.json'), `${JSON.stringify({
    schema: 'florr.client-home-changelog-browser-check/3',
    wasmSha256: manifest.wasm.sha256, jsSha256: manifest.js.sha256,
    originalPageEquivalent: false, homepageComplete: false, readyClicked: false,
    results, failure: failure?.stack ?? null,
  }, null, 2)}\n`);
}
if (failure) throw failure;
console.log(`Verified natural Changelog operations: ${results.length} viewports.`);
console.log(`Report: ${path.join(output, 'report.json')}`);
