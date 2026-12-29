#!/usr/bin/env node
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { createServer } from 'node:http';
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { launchBrowser, defaultBrowser } from '../browser.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const devices = [
  { name: 'desktop', viewport: { width: 1280, height: 900 }, deviceScaleFactor: 1 },
  { name: 'mobile', viewport: { width: 390, height: 844 }, deviceScaleFactor: 3,
    isMobile: true, hasTouch: true },
];
const fixture = Buffer.from(`<!doctype html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Canvas Runtime Fixture</title>
<style>
* { box-sizing: border-box; }
html, body { margin: 0; min-height: 100%; background: #edf1f3; }
body { min-height: 100dvh; display: grid; place-items: center; padding: 16px; }
#canvas { display: block; width: 640px; max-width: 100%; height: auto; aspect-ratio: 16 / 9; }
</style></head><body>
<canvas id="canvas" width="320" height="180"></canvas>
<canvas id="auxiliary" width="8" height="8" hidden></canvas>
</body></html>`);

async function runFixture() {
  const report = {
    schema: 'florr.canvas-runtime-browser-device/1',
    subsystemOnly: true, homepageComplete: false, productionSelected: false,
    failures: [], stdout: [], stderr: [], callbacks: [], textCalls: [],
    contextRequests: [], objectUrls: [], revokedUrls: [],
  };
  const check = (condition, message) => {
    if (!condition) throw new Error(message);
  };
  const same = (actual, expected, message) =>
    check(Object.is(actual, expected), `${message}: ${JSON.stringify(actual)} != ${JSON.stringify(expected)}`);
  const canvas = document.getElementById('canvas');
  const originalGetContext = HTMLCanvasElement.prototype.getContext;
  const originalFillText = CanvasRenderingContext2D.prototype.fillText;
  const originalCreateUrl = URL.createObjectURL;
  const originalRevokeUrl = URL.revokeObjectURL;
  HTMLCanvasElement.prototype.getContext = function (kind, options) {
    if (this.id) report.contextRequests.push({ id: this.id, kind, options: options ?? null });
    return originalGetContext.call(this, kind, options);
  };
  CanvasRenderingContext2D.prototype.fillText = function (text, ...arguments_) {
    if (this.canvas === canvas) report.textCalls.push({ text: String(text), arguments: arguments_ });
    return originalFillText.call(this, text, ...arguments_);
  };
  URL.createObjectURL = function (object) {
    const url = originalCreateUrl.call(this, object);
    report.objectUrls.push({ url, type: object.type, size: object.size });
    return url;
  };
  URL.revokeObjectURL = function (url) {
    report.revokedUrls.push(String(url));
    return originalRevokeUrl.call(this, url);
  };

  let runtime;
  let consumer;
  let expectedCanvas;
  const surfaces = new Set();
  const images = new Set();
  let cleaned = false;
  const cleanup = () => {
    if (cleaned) return { alreadyCleaned: true };
    cleaned = true;
    const failures = [];
    try {
      if (runtime && consumer) {
        for (const id of images) runtime._canvas_release_image(id);
        for (const id of surfaces) runtime._canvas_release_surface(id);
        consumer.flushCommands();
        runtime._client_keyboard_detach?.();
        same(runtime._canvas_command_size(), 0, 'cleanup empties the command stream');
        same(report.revokedUrls.length, report.objectUrls.length, 'cleanup revokes every embedded image URL');
      }
    } catch (error) {
      failures.push(String(error.stack ?? error));
    } finally {
      HTMLCanvasElement.prototype.getContext = originalGetContext;
      CanvasRenderingContext2D.prototype.fillText = originalFillText;
      URL.createObjectURL = originalCreateUrl;
      URL.revokeObjectURL = originalRevokeUrl;
      expectedCanvas?.remove();
    }
    return {
      passed: failures.length === 0, failures,
      remainingCommandBytes: runtime?._canvas_command_size() ?? null,
      createdUrls: report.objectUrls.length, revokedUrls: report.revokedUrls.length,
      keyboardAttached: runtime?._client_keyboard_attached?.() ?? null,
    };
  };
  window.__canvasFixtureCleanup = cleanup;

  try {
    const [{ default: createRuntime }, host] = await Promise.all([
      import('/client.mjs'), import('/canvas-host.mjs'),
    ]);
    let initialized = 0;
    runtime = await createRuntime({
      canvas,
      locateFile: name => new URL(`/${name}`, location.origin).href,
      onRuntimeInitialized: () => ++initialized,
      print: value => report.stdout.push(String(value)),
      printErr: value => report.stderr.push(String(value)),
    });
    same(initialized, 1, 'standard Emscripten runtime initialization count');
    for (const name of [
      '_malloc', '_free', '_client_runtime_reset', '_canvas_clear',
      '_canvas_command_data', '_canvas_command_size', '_canvas_create_surface_from_element',
      '_canvas_release_surface', '_canvas_set_fill_color', '_canvas_fill_rect',
      '_canvas_fill_text', '_canvas_load_image', '_canvas_release_image',
    ]) check(typeof runtime[name] === 'function', `Missing semantic ABI ${name}`);
    runtime._client_runtime_reset();
    consumer = host.bindCanvasRuntime(runtime, {
      flushPending() {
        const bytes = consumer.flushCommands();
        report.callbacks.push({ kind: 'flushPending', bytes });
      },
      contextLost() { report.callbacks.push({ kind: 'contextLost' }); },
      contextRestored() { report.callbacks.push({ kind: 'contextRestored' }); },
      imageLoaded(image, width, height) {
        report.callbacks.push({ kind: 'imageLoaded', image, width, height });
      },
    });
    report.originalConsumer = host.originalCanvasIdentity;
    const encoder = new TextEncoder();
    const withBytes = (bytes, callback) => {
      const pointer = runtime._malloc(Math.max(1, bytes.length));
      check(Number.isSafeInteger(pointer) && pointer > 0, 'Emscripten malloc returns a nonzero pointer');
      try {
        runtime.HEAPU8.set(bytes, pointer);
        return callback(pointer, bytes.length);
      } finally {
        runtime._free(pointer);
      }
    };
    const withText = (text, callback) => withBytes(encoder.encode(text), callback);
    const createSurface = id => {
      const handle = withText(id, (pointer, length) =>
        runtime._canvas_create_surface_from_element(pointer, length, 1));
      surfaces.add(handle);
      return handle;
    };
    const releaseSurface = handle => {
      runtime._canvas_release_surface(handle);
      surfaces.delete(handle);
      consumer.flushCommands();
    };
    const rootSurface = createSurface('canvas');
    const rect = [1.2, 2.3, 90.7, 44.1];
    const text = 'Canvas \u753b\u5e03 caf\u00e9';
    const textPosition = [8.123, 100.123];
    runtime._canvas_set_fill_color(rootSurface, 23, 127, 251);
    runtime._canvas_fill_rect(rootSurface, ...rect);
    withText(text, (pointer, length) =>
      runtime._canvas_fill_text(rootSurface, pointer, length, ...textPosition));
    const pointer = runtime._canvas_command_data();
    const commandBytes = runtime._canvas_command_size();
    check(pointer > 0 && commandBytes > 0, 'The original consumer receives a nonzero absolute command span');
    same(consumer.flushCommands(), commandBytes, 'flush returns the consumed byte count');
    same(runtime._canvas_command_size(), 0, 'flush clears only the command bytes');
    same(runtime._canvas_command_data(), pointer, 'clear preserves the owned command storage');
    check(runtime.HEAPU8.byteOffset === 0, 'The original consumer has a complete Emscripten heap view');
    report.commandStream = { pointer, commandBytes, heapByteOffset: runtime.HEAPU8.byteOffset };
    const context = originalGetContext.call(canvas, '2d');
    expectedCanvas = document.createElement('canvas');
    expectedCanvas.width = canvas.width;
    expectedCanvas.height = canvas.height;
    expectedCanvas.hidden = true;
    // A connected reference inherits the same language-dependent fallback fonts.
    document.body.append(expectedCanvas);
    const expectedContext = originalGetContext.call(expectedCanvas, '2d', { alpha: true });
    expectedContext.fillStyle = 'rgb(23,127,251)';
    expectedContext.fillRect(...rect.map(Math.fround));
    expectedContext.fillText(text, ...textPosition.map(Math.fround));
    report.contextState = Object.fromEntries(
      ['font', 'textAlign', 'textBaseline', 'direction', 'fillStyle', 'globalAlpha'].map(key =>
        [key, { actual: context[key], expected: expectedContext[key] }]));
    same(report.textCalls.length, 1, 'UTF-8 reaches the original fillText call exactly once');
    same(report.textCalls[0].text, text, 'UTF-8 text decoding');
    same(report.textCalls[0].arguments[0], Math.fround(textPosition[0]), 'float32 text x');
    same(report.textCalls[0].arguments[1], Math.fround(textPosition[1]), 'float32 text y');
    const bindRequest = report.contextRequests.find(entry => entry.id === 'canvas');
    same(bindRequest?.kind, '2d', 'opcode 53 selects the existing DOM canvas');
    same(bindRequest?.options?.alpha, true, 'opcode 53 preserves alpha');
    same(bindRequest?.options?.willReadFrequently, false, 'opcode 53 preserves the original context options');
    report.binding = { rootSurface, contextRequest: bindRequest };

    const digest = async bytes => Array.from(new Uint8Array(
      await crypto.subtle.digest('SHA-256', bytes)),
    byte => byte.toString(16).padStart(2, '0')).join('');
    const pixelSnapshot = async phase => {
      const actual = context.getImageData(0, 0, canvas.width, canvas.height).data;
      const expected = expectedContext.getImageData(0, 0, canvas.width, canvas.height).data;
      let alphaPixels = 0;
      let textPixels = 0;
      let mismatchBytes = 0;
      const differences = [];
      for (let index = 0; index < actual.length; ++index) {
        if (actual[index] !== expected[index]) {
          ++mismatchBytes;
          if (differences.length < 8) differences.push({
            x: Math.floor(index / 4) % canvas.width,
            y: Math.floor(index / 4 / canvas.width),
            channel: index % 4, actual: actual[index], expected: expected[index],
          });
        }
        if (index % 4 === 3 && actual[index]) {
          ++alphaPixels;
          const y = Math.floor(index / 4 / canvas.width);
          if (y >= 80 && y < 105) ++textPixels;
        }
      }
      const knownPixel = Array.from(actual.slice((10 * canvas.width + 10) * 4,
        (10 * canvas.width + 10) * 4 + 4));
      report.lastPixelComparison = { phase, mismatchBytes, differences, knownPixel };
      same(mismatchBytes, 0, `${phase} RGBA matches direct native Canvas 2D`);
      check(alphaPixels > 3000, `${phase} is nonblank`);
      check(textPixels > 20, `${phase} contains rendered UTF-8 text`);
      same(JSON.stringify(knownPixel), '[23,127,251,255]', `${phase} known solid pixel`);
      return {
        phase, width: canvas.width, height: canvas.height,
        rgbaSha256: await digest(actual), expectedRgbaSha256: await digest(expected),
        mismatchBytes, alphaPixels, textPixels, knownPixel,
      };
    };
    report.pixels = [await pixelSnapshot('initial')];

    const auxiliary = createSurface('auxiliary');
    check(auxiliary !== rootSurface, 'clear preserves live surface IDs');
    consumer.flushCommands();
    releaseSurface(auxiliary);
    const reusedAuxiliary = createSurface('auxiliary');
    same(reusedAuxiliary, auxiliary, 'released surface ID is reused');
    consumer.flushCommands();
    releaseSurface(reusedAuxiliary);
    report.surfaceIds = { root: rootSurface, auxiliary, reusedAuxiliary };

    const svg = encoder.encode('<svg xmlns="http://www.w3.org/2000/svg" width="13" height="17">' +
      '<rect width="13" height="17" fill="#ef2353"/></svg>');
    const loadImage = name => {
      const handle = withText(`static/${name}.svg`, (source, sourceLength) =>
        withBytes(svg, (embedded, embeddedLength) =>
          runtime._canvas_load_image(source, sourceLength, embedded, embeddedLength)));
      images.add(handle);
      return handle;
    };
    const releaseImage = handle => {
      runtime._canvas_release_image(handle);
      images.delete(handle);
      consumer.flushCommands();
    };
    const image = loadImage('fixture-loaded');
    consumer.flushCommands();
    same(report.callbacks.length, 0, 'Image decoding is asynchronous');
    const pendingRect = [135.2, 28.3, 47.7, 31.1];
    runtime._canvas_set_fill_color(rootSurface, 234, 82, 39);
    runtime._canvas_fill_rect(rootSurface, ...pendingRect);
    const pendingBytes = runtime._canvas_command_size();
    await new Promise((resolve, reject) => {
      const deadline = performance.now() + 5000;
      const poll = () => {
        if (report.callbacks.some(entry => entry.kind === 'imageLoaded')) resolve();
        else if (performance.now() > deadline) reject(new Error('Image 71 callback timed out'));
        else setTimeout(poll, 10);
      };
      poll();
    });
    same(report.callbacks.length, 2, 'Image completion has one flush followed by one loaded callback');
    same(report.callbacks[0].kind, 'flushPending', 'Image completion flush ordering');
    same(report.callbacks[0].bytes, pendingBytes, 'Image completion consumes real queued commands');
    same(report.callbacks[1].kind, 'imageLoaded', 'Image completion callback ordering');
    same(report.callbacks[1].image, image, 'Image completion uses the resource handle');
    same(report.callbacks[1].width, 13, 'Real decoded image width');
    same(report.callbacks[1].height, 17, 'Real decoded image height');
    same(runtime._canvas_command_size(), 0, 'Image callback flush clears the pending stream');
    expectedContext.fillStyle = 'rgb(234,82,39)';
    expectedContext.fillRect(...pendingRect.map(Math.fround));
    report.pixels.push(await pixelSnapshot('image-callback-flush'));

    const cancelled = loadImage('fixture-cancelled');
    check(cancelled !== image, 'clear preserves live image IDs');
    consumer.flushCommands();
    releaseImage(cancelled);
    releaseImage(image);
    const reusedImage = loadImage('fixture-reused');
    same(reusedImage, image, 'released image ID is reused');
    consumer.flushCommands();
    releaseImage(reusedImage);
    await new Promise(resolve => setTimeout(resolve, 100));
    same(report.callbacks.length, 2, 'Released images do not deliver a stale loaded callback');
    same(report.objectUrls.length, 3, 'Opcode 71 creates real embedded image Blob URLs');
    same(report.revokedUrls.length, 3, 'Opcode 72 revokes every image Blob URL');
    for (const entry of report.objectUrls) {
      same(entry.type, 'image/svg+xml', 'Original embedded image MIME detection');
      same(entry.size, svg.length, 'Original embedded image byte range');
      same(report.revokedUrls.filter(url => url === entry.url).length, 1,
        'Every embedded image Blob URL is revoked once');
    }
    report.imageIds = { loaded: image, cancelled, reused: reusedImage };
    await new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve)));
    const bounds = canvas.getBoundingClientRect();
    report.page = {
      bodyText: document.body.innerText,
      domCanvasCount: document.querySelectorAll('canvas').length,
      visibleCanvasCount: [...document.querySelectorAll('canvas')]
        .filter(element => element.getClientRects().length > 0).length,
      bounds: { x: bounds.x, y: bounds.y, width: bounds.width, height: bounds.height },
      viewport: { width: innerWidth, height: innerHeight, devicePixelRatio },
      overflow: document.documentElement.scrollWidth > innerWidth,
    };
    same(report.page.bodyText, '', 'Fixture has no application UI or overlay');
    same(report.page.visibleCanvasCount, 1, 'Only the test canvas is visible');
    same(report.page.overflow, false, 'Canvas fits the viewport');
    check(bounds.width > 250 && bounds.height > 140, 'Canvas has a visible stable frame');
    check(bounds.x >= 0 && bounds.y >= 0 &&
      bounds.right <= innerWidth && bounds.bottom <= innerHeight, 'Canvas is fully framed');
    same(report.stderr.length, 0, 'Emscripten stderr');
    report.passed = true;
  } catch (error) {
    report.failures.push(String(error.stack ?? error));
    report.passed = false;
  }
  return report;
}

function parseArguments(argv) {
  const options = {};
  for (let index = 0; index < argv.length; ++index) {
    const key = argv[index];
    if (key === '--help') {
      console.log('Usage: node tools/client/recovery/canvas-runtime-browser-check.mjs --directory <browser-build> --out <new-directory>');
      return null;
    }
    assert(['--directory', '--out'].includes(key), `Unknown argument: ${key}`);
    assert(!options[key.slice(2)], `Duplicate argument: ${key}`);
    const value = argv[++index];
    assert(value && !value.startsWith('--'), `Missing value for ${key}`);
    options[key.slice(2)] = path.resolve(value);
  }
  assert(options.directory && options.out, '--directory and --out are required');
  return options;
}

async function main() {
  const options = parseArguments(process.argv.slice(2));
  if (!options) return;
  const manifestBytes = await readFile(path.join(options.directory, 'manifest.json'));
  const manifest = JSON.parse(manifestBytes);
  assert.equal(manifest.schema, 'florr.client-browser-candidate/1');
  assert(['diagnostic', 'release'].includes(manifest.configuration));
  assert.equal(manifest.runtime?.framework, 'Emscripten');
  assert.equal(manifest.homepageComplete, false);
  assert.equal(manifest.productionSelected, false);
  const descriptors = [manifest.js, manifest.wasm, manifest.canvasHost?.module, manifest.canvasHost?.bridge];
  const expectedNames = ['client.mjs', 'client.wasm', 'canvas-host.mjs', 'canvas-runtime.mjs'];
  const assets = new Map([['/', { bytes: fixture, type: 'text/html; charset=utf-8' }]]);
  const artifacts = [];
  for (let index = 0; index < descriptors.length; ++index) {
    const entry = descriptors[index];
    assert.equal(entry?.path, expectedNames[index], 'Unexpected build artifact path');
    const bytes = await readFile(path.join(options.directory, entry.path));
    assert.equal(bytes.length, entry.bytes, `Changed artifact length: ${entry.path}`);
    assert.equal(hash(bytes), entry.sha256, `Changed artifact hash: ${entry.path}`);
    artifacts.push(entry);
    assets.set(`/${entry.path}`, { bytes,
      type: entry.path.endsWith('.wasm') ? 'application/wasm' : 'text/javascript; charset=utf-8' });
  }
  await mkdir(path.dirname(options.out), { recursive: true });
  await mkdir(options.out);
  const report = {
    schema: 'florr.canvas-runtime-browser-validation/1',
    passed: false, subsystemOnly: true, homepageComplete: false, productionSelected: false,
    configuration: manifest.configuration, directory: options.directory,
    driver: { path: path.relative(root, fileURLToPath(import.meta.url)),
      sha256: hash(await readFile(fileURLToPath(import.meta.url))) },
    browser: { executablePath: defaultBrowser, version: null },
    manifestSha256: hash(manifestBytes), artifacts,
    fixtureSha256: hash(fixture), networkScope: 'loopback-fixture-only',
    limitations: [
      'This fixture validates a recovered canvas subsystem, not a rendered homepage.',
      'No production client is selected and no original-client UI is overlaid.',
      'Image decoding and lifecycle are tested; no image-drawing ABI is required.',
    ],
    devices: [],
  };
  const server = createServer((request, response) => {
    const url = new URL(request.url, 'http://127.0.0.1');
    const asset = request.method === 'GET' && !url.search ? assets.get(url.pathname) : null;
    response.setHeader('Cache-Control', 'no-store');
    response.setHeader('Content-Security-Policy', "default-src 'none'; script-src 'self' 'wasm-unsafe-eval'; " +
      "style-src 'unsafe-inline'; connect-src 'self'; img-src blob:; base-uri 'none'; form-action 'none'");
    if (!asset) {
      response.writeHead(url.pathname === '/favicon.ico' ? 204 : 404);
      response.end();
      return;
    }
    response.writeHead(200, { 'Content-Type': asset.type });
    response.end(asset.bytes);
  });
  let browser;
  try {
    await new Promise((resolve, reject) => {
      server.once('error', reject);
      server.listen(0, '127.0.0.1', resolve);
    });
    const origin = `http://127.0.0.1:${server.address().port}`;
    browser = await launchBrowser();
    report.browser.version = browser.version();
    for (const { name, ...device } of devices) {
      const context = await browser.newContext({
        ...device, locale: 'en-US', timezoneId: 'UTC', serviceWorkers: 'block',
      });
      const requests = [];
      const blockedRequests = [];
      const errors = [];
      const consoleErrors = [];
      let page;
      let result = { passed: false, failures: [] };
      try {
        await context.route('**/*', async route => {
          const request = route.request();
          const url = new URL(request.url());
          requests.push({ url: request.url(), method: request.method(), type: request.resourceType() });
          if (url.origin === origin && !url.search &&
              (assets.has(url.pathname) || url.pathname === '/favicon.ico') && request.method() === 'GET') {
            await route.continue();
          } else {
            blockedRequests.push(request.url());
            await route.abort('blockedbyclient');
          }
        });
        page = await context.newPage();
        page.on('pageerror', error => errors.push(error.message));
        page.on('console', message => {
          if (message.type() === 'error') consoleErrors.push({
            text: message.text(), location: message.location(),
          });
        });
        await page.goto(origin, { waitUntil: 'load', timeout: 20000 });
        result = await page.evaluate(runFixture);
        await page.screenshot({ path: path.join(options.out, `${name}-viewport.png`) });
        await page.locator('#canvas').screenshot({ path: path.join(options.out, `${name}-canvas.png`) });
      } catch (error) {
        result.failures ??= [];
        result.failures.push(String(error.stack ?? error));
        result.passed = false;
      } finally {
        try {
          result.cleanup = page ? await page.evaluate(() => window.__canvasFixtureCleanup?.()) : null;
        } catch (error) {
          result.failures.push(`Cleanup: ${String(error.stack ?? error)}`);
        }
        await context.close();
      }
      const cancelledUrls = new Set((result.objectUrls ?? []).slice(1).map(entry => entry.url));
      const isExpectedCancellation = entry =>
        entry.text === 'Failed to load resource: net::ERR_FILE_NOT_FOUND' &&
        cancelledUrls.has(entry.location.url);
      const expectedCancellationErrors = consoleErrors.filter(isExpectedCancellation);
      const unexpectedConsoleErrors = consoleErrors.filter(entry => !isExpectedCancellation(entry));
      result = {
        ...result, device: name, requests, blockedRequests, errors,
        consoleErrors: unexpectedConsoleErrors, expectedCancellationErrors,
      };
      result.passed = result.passed && result.cleanup?.passed === true &&
        !blockedRequests.length && !errors.length && !unexpectedConsoleErrors.length &&
        expectedCancellationErrors.length <= cancelledUrls.size;
      report.devices.push(result);
      await writeFile(path.join(options.out, `${name}.json`), `${JSON.stringify(result, null, 2)}\n`);
    }
    report.passed = report.devices.length === devices.length &&
      report.devices.every(device => device.passed);
  } finally {
    await browser?.close();
    await new Promise(resolve => {
      server.close(resolve);
      server.closeAllConnections?.();
    });
    await writeFile(path.join(options.out, 'report.json'), `${JSON.stringify(report, null, 2)}\n`);
  }
  assert(report.passed, `Canvas runtime browser validation failed: ${path.join(options.out, 'report.json')}`);
  console.log(JSON.stringify({
    passed: report.passed, configuration: report.configuration, out: options.out,
    devices: report.devices.map(device => ({
      device: device.device, passed: device.passed,
      pixels: device.pixels?.map(snapshot => snapshot.rgbaSha256),
    })),
  }, null, 2));
}

main().catch(error => {
  console.error(error);
  process.exitCode = 1;
});
