import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import http from 'node:http';
import path from 'node:path';
import { parseArgs } from 'node:util';
import { fileURLToPath } from 'node:url';
import { launchBrowser } from '../browser.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sha256 = bytes => createHash('sha256').update(bytes).digest('hex');
const sha512 = bytes => createHash('sha512').update(bytes).digest('hex');
const source = 'tools/client/recovery/library-browser-probe.cpp';
const html = 'tools/client/recovery/library-browser-probe.html';
const version = '2.32.10';
const archiveHash = '001738b610b42a8f8badfd6af3402f0a1a8601034adef0b8c702dd2b1951dc1b71b733a6779d97499b6f7314d226ec0c8dcffeb753f35a5c51e995ca20bdd459';
const portUrl = `https://github.com/libsdl-org/SDL/archive/release-${version}.zip`;
const defaultCache = path.join(root, 'build/client/library-reuse-20261228/cache');

export async function buildLibraryBrowserProbe({ out, cache = defaultCache, compiler = 'em++' }) {
  const directory = path.resolve(out);
  const cacheRoot = path.resolve(cache);
  assert(!directory.startsWith(path.join(root, 'client') + path.sep));
  const lock = JSON.parse(await fs.readFile(path.join(root, 'client/toolchain-lock.json'), 'utf8'));
  const run = (args, options = {}) => execFileSync(compiler, args, {
    cwd: root, encoding: 'utf8', maxBuffer: 8 * 1024 * 1024,
    env: { ...process.env, EM_CACHE: cacheRoot, EM_PORTS: path.join(cacheRoot, 'ports') },
    ...options,
  });
  const compilerVersion = run(['--version']).split('\n')[0];
  assert(compilerVersion.includes(lock.emccVersion), 'Pinned SDK version changed');
  const resolvedCompiler = await fs.realpath(execFileSync('which', [compiler], { encoding: 'utf8' }).trim());
  let sdk = path.resolve(path.dirname(resolvedCompiler), '../libexec');
  try { await fs.access(path.join(sdk, 'em++.py')); }
  catch { sdk = path.dirname(resolvedCompiler); }
  const executables = [];
  for (const [relative, expected] of Object.entries(lock.executables)) {
    const file = path.join(sdk, relative);
    const digest = sha256(await fs.readFile(file));
    assert.equal(digest, expected, `Pinned executable changed: ${relative}`);
    executables.push({ path: relative, sha256: digest });
  }
  const portMetadata = await fs.readFile(path.join(sdk, 'tools/ports/sdl2.py'));
  assert(portMetadata.includes(Buffer.from(`VERSION = '${version}'`)));
  assert(portMetadata.includes(Buffer.from(archiveHash)));
  assert.equal((await fs.readFile(path.join(cacheRoot, 'ports/sdl2/.emscripten_url'), 'utf8')).trim(), portUrl);
  const archive = await fs.readFile(path.join(cacheRoot, 'ports/sdl2.32.10.zip'));
  assert.equal(sha512(archive), archiveHash, 'Cached official SDL2 archive changed');
  const portRoot = path.join(cacheRoot, `ports/sdl2/SDL-release-${version}`);
  const portFiles = ['src/video/emscripten/SDL_emscriptenevents.c',
    'src/video/emscripten/SDL_emscriptenvideo.c',
    'src/video/emscripten/SDL_emscriptenframebuffer.c', 'src/events/SDL_mouse.c',
    'src/events/SDL_keyboard.c', 'include/SDL_version.h'];
  const officialSources = await Promise.all(portFiles.map(async relative => ({
    path: relative, sha256: sha256(await fs.readFile(path.join(portRoot, relative))),
  })));
  const toolchainGlue = await Promise.all(['src/lib/libbrowser.js', 'src/lib/libhtml5.js']
    .map(async relative => ({ path: relative, sha256: sha256(await fs.readFile(path.join(sdk, relative))) })));
  const automation = {
    packageVersion: JSON.parse(await fs.readFile(path.join(root, 'node_modules/playwright-core/package.json'),
      'utf8')).version,
    listenerSourceSha256: sha256(await fs.readFile(path.join(root,
      'node_modules/playwright-core/lib/generated/injectedScriptSource.js'))),
    focusSourceSha256: sha256(await fs.readFile(path.join(root,
      'node_modules/playwright-core/lib/server/chromium/crPage.js'))),
  };
  await fs.mkdir(directory, { recursive: true });
  const command = ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
    '-fno-fast-math', '-ffp-contract=off', '-fno-exceptions', '-fno-rtti',
    '-DEMSCRIPTEN_HAS_UNBOUND_TYPE_NAMES=0',
    '--bind', '--no-entry', '--use-port=sdl2', path.join(root, source),
    '-sENVIRONMENT=web', '-sMODULARIZE=1', '-sEXPORT_ES6=1',
    '-sINVOKE_RUN=0', '-sASSERTIONS=2', '-sALLOW_MEMORY_GROWTH=0',
    '-sINITIAL_MEMORY=67108864', '-sSTACK_SIZE=1048576',
    '-o', path.join(directory, 'library-probe.mjs')];
  const compile = run(command);
  await fs.copyFile(path.join(root, html), path.join(directory, 'index.html'));
  const assets = await Promise.all(['library-probe.mjs', 'library-probe.wasm', 'index.html']
    .map(async relative => {
      const bytes = await fs.readFile(path.join(directory, relative));
      return { path: relative, bytes: bytes.length, sha256: sha256(bytes) };
    }));
  const manifest = { schema: 'florr.library-browser-fixture/1',
    independentFixture: true, originalApplicationExecuted: false,
    homepageAcceptance: false, productionIntegration: false,
    compilerVersion, executables, toolchainGlue, automation, library: { name: 'SDL2', version,
      portMetadataSha256: sha256(portMetadata), archiveSha512: archiveHash,
      staticLibrarySha256: sha256(await fs.readFile(path.join(cacheRoot,
        'sysroot/lib/wasm32-emscripten/libSDL2.a'))), officialSources },
    sourceSha256: sha256(await fs.readFile(path.join(root, source))),
    htmlSha256: sha256(await fs.readFile(path.join(root, html))), command,
    compile, assets };
  await fs.writeFile(path.join(directory, 'manifest.json'), `${JSON.stringify(manifest, null, 2)}\n`);
  return manifest;
}

const devices = [
  { name: 'desktop-dpr1', viewport: { width: 960, height: 640 }, deviceScaleFactor: 1 },
  { name: 'desktop-dpr2', viewport: { width: 960, height: 640 }, deviceScaleFactor: 2 },
  { name: 'mobile-dpr2', viewport: { width: 390, height: 844 }, deviceScaleFactor: 2,
    isMobile: true, hasTouch: true },
];
const events = (snapshot, type) => snapshot.native.events.filter(event => event.type === type);
const handlerOwner = handler => handler.stack.includes('Object.registerOrRemoveHandler')
  ? 'sdl-html5' : handler.stack.includes('addHitTargetInterceptorListeners')
    ? 'playwright' : handler.name === 'pointerLockChange' && handler.stack.includes('Object.init')
      ? 'emscripten-browser' : 'unknown';
const groupedHandlers = snapshot => Object.fromEntries(
  ['sdl-html5', 'emscripten-browser', 'playwright', 'unknown']
    .map(owner => [owner, snapshot.handlers.filter(handler => handlerOwner(handler) === owner)]));
const sample = page => page.evaluate(() => window.libraryProbe.snapshot());
async function advance(page, frames = 2) {
  const before = await page.evaluate(() => window.libraryProbe.snapshot().native.frames);
  await page.waitForFunction(value => window.libraryProbe.snapshot().native.frames >= value,
    before + frames, { polling: 20 });
}
async function clear(page) {
  await advance(page);
  await page.evaluate(() => window.libraryProbe.clear());
}
const readPixels = page => page.evaluate(() => {
  const canvas = document.getElementById('canvas');
  const data = canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height).data;
  let colored = 0, opaque = 0, checksum = 0;
  for (let i = 0; i < data.length; i += 16) {
    if (data[i + 3] === 255) ++opaque;
    if (data[i] !== 242 || data[i + 1] !== 246 || data[i + 2] !== 249) ++colored;
    checksum = (checksum * 33 + data[i] + data[i + 1] + data[i + 2]) >>> 0;
  }
  return { width: canvas.width, height: canvas.height, colored, opaque, checksum };
});

export async function probeLibraryBrowser({ candidate, out }) {
  const directory = path.resolve(candidate);
  const output = path.resolve(out);
  const manifest = JSON.parse(await fs.readFile(path.join(directory, 'manifest.json'), 'utf8'));
  assert.equal(manifest.schema, 'florr.library-browser-fixture/1');
  const assets = new Map();
  for (const asset of manifest.assets) {
    const bytes = await fs.readFile(path.join(directory, asset.path));
    assert.equal(sha256(bytes), asset.sha256, `Changed fixture asset: ${asset.path}`);
    assets.set(`/${asset.path}`, bytes);
  }
  await fs.mkdir(output, { recursive: true });
  const requests = [];
  const server = http.createServer((request, response) => {
    const pathname = new URL(request.url, 'http://localhost').pathname;
    requests.push(pathname);
    const key = pathname === '/' ? '/index.html' : pathname;
    const bytes = key === '/focus'
      ? Buffer.from('<!doctype html><title>Focus target</title><input autofocus>')
      : assets.get(key);
    response.writeHead(bytes ? 200 : 404, {
      'Content-Type': key.endsWith('.wasm') ? 'application/wasm'
        : key.endsWith('.mjs') ? 'text/javascript' : 'text/html',
      'Cache-Control': 'no-store',
    }).end(bytes);
  });
  await new Promise((resolve, reject) => {
    server.once('error', reject);
    server.listen(0, '127.0.0.1', resolve);
  });
  const origin = `http://127.0.0.1:${server.address().port}`;
  const reports = [];
  let browser;
  try {
    browser = await launchBrowser();
    for (const { name, ...device } of devices) {
      const context = await browser.newContext({ ...device, locale: 'en-US', serviceWorkers: 'block' });
      const errors = [], external = [];
      await context.route('**/*', async route => {
        if (new URL(route.request().url()).origin === origin) await route.continue();
        else {
          external.push(route.request().url());
          await route.abort('blockedbyclient');
        }
      });
      const page = await context.newPage();
      page.on('pageerror', error => errors.push(String(error)));
      const observation = { name, device, status: 'running', errors, external };
      reports.push(observation);
      try {
        await page.goto(origin, { waitUntil: 'networkidle' });
        await page.waitForFunction(() => window.libraryProbe || window.libraryProbeError, null, { polling: 20 });
        assert.equal(await page.evaluate(() => window.libraryProbeError || ''), '');
        await advance(page, 3);
        const initial = await sample(page);
        assert(initial.native.initialized && !initial.native.disposed);
        assert.equal(initial.native.version, version);
        assert.equal(initial.native.error, '');
        assert.deepEqual(initial.errors, []);
        assert.equal(groupedHandlers(initial)['sdl-html5'].length, 20);
        assert.equal(initial.native.width, device.viewport.width);
        assert.equal(initial.native.height, device.viewport.height - 64);
        assert.equal(initial.native.pixelWidth, device.viewport.width * device.deviceScaleFactor);
        assert.equal(initial.native.pixelHeight, (device.viewport.height - 64) * device.deviceScaleFactor);
        assert.equal(await page.evaluate(() => window.libraryProbe.start()), false);
        await page.mouse.move(30, 40);
        await clear(page);
        await page.mouse.move(135, 145);
        await page.mouse.down();
        await page.mouse.up();
        await advance(page);
        const mouse = await sample(page);
        assert.deepEqual(events(mouse, 'motion').map(event => [event.x, event.y]), [[135, 145]]);
        assert.deepEqual(events(mouse, 'mousedown').map(event => [event.button, event.x, event.y]), [[1, 135, 145]]);
        assert.deepEqual(events(mouse, 'mouseup').map(event => [event.button, event.x, event.y]), [[1, 135, 145]]);
        assert(mouse.dom.filter(event => ['mousemove', 'mousedown', 'mouseup'].includes(event.type))
          .every(event => event.trusted));
        await clear(page);
        await page.locator('#canvas').focus();
        await page.keyboard.press('c');
        await advance(page);
        const keyboard = await sample(page);
        assert.deepEqual(events(keyboard, 'keydown').map(event => [event.code, event.key, event.repeat]), [[6, 99, 0]]);
        assert.deepEqual(events(keyboard, 'keyup').map(event => [event.code, event.key, event.repeat]), [[6, 99, 0]]);
        assert.deepEqual(events(keyboard, 'text').map(event => event.text), ['c']);
        assert(keyboard.dom.filter(event => ['keydown', 'keyup', 'keypress'].includes(event.type))
          .every(event => event.trusted));
        await clear(page);
        await page.keyboard.type('Cafe');
        await advance(page);
        const text = await sample(page);
        assert.equal(events(text, 'text').map(event => event.text).join(''), 'Cafe');
        assert.equal(events(text, 'keydown').length, 4);
        assert.equal(events(text, 'keyup').length, 4);
        await clear(page);
        await page.mouse.wheel(0, 100);
        await advance(page);
        const wheel = await sample(page);
        const domWheel = wheel.dom.filter(event => event.type === 'wheel');
        assert.equal(domWheel.length, 1);
        assert(domWheel[0].trusted);
        assert.equal(domWheel[0].deltaMode, 0);
        assert.equal(domWheel[0].deltaX, 0);
        assert.equal(domWheel[0].deltaY, 100 / device.deviceScaleFactor);
        const wheelY = -domWheel[0].deltaY / 100;
        assert.deepEqual(events(wheel, 'wheel').map(event =>
          [event.x, event.y, event.preciseX, event.preciseY]),
        [[0, Math.trunc(wheelY) || 0, 0, wheelY]]);
        await clear(page);
        await page.locator('#outside').focus();
        await page.keyboard.type('outside');
        await advance(page);
        const isolation = await sample(page);
        assert.equal(await page.locator('#outside').inputValue(), 'outside');
        assert.equal(events(isolation, 'keydown').length, 0);
        assert.equal(events(isolation, 'text').length, 0);
        let touch = null;
        if (device.hasTouch) {
          await clear(page);
          await page.touchscreen.tap(120, 160);
          await advance(page);
          touch = await sample(page);
          assert.equal(events(touch, 'touchdown').length, 1);
          assert.equal(events(touch, 'touchup').length, 1);
          for (const event of [...events(touch, 'touchdown'), ...events(touch, 'touchup')]) {
            assert(Math.abs(event.preciseX - 120 / device.viewport.width) < 1e-6);
            assert(Math.abs(event.preciseY - 160 / (device.viewport.height - 64)) < 1e-6);
          }
          assert.equal(events(touch, 'mousedown').length, 0);
          assert.equal(events(touch, 'mouseup').length, 0);
          assert(touch.dom.filter(event => ['touchstart', 'touchend'].includes(event.type))
            .every(event => event.trusted));
        }
        const focusSession = await context.newCDPSession(page);
        await focusSession.send('Emulation.setFocusEmulationEnabled', { enabled: false });
        await page.bringToFront();
        await page.locator('#canvas').focus();
        await clear(page);
        await page.keyboard.down('a');
        await page.keyboard.down('a');
        await advance(page);
        const held = await sample(page);
        assert(held.native.aPressed);
        assert.deepEqual(events(held, 'keydown').map(event => event.repeat), [0, 1]);
        const other = await context.newPage();
        await other.goto(`${origin}/focus`);
        const otherSession = await context.newCDPSession(other);
        await otherSession.send('Emulation.setFocusEmulationEnabled', { enabled: false });
        await other.bringToFront();
        await page.waitForTimeout(80);
        const blurred = await sample(page);
        await page.bringToFront();
        await advance(page);
        const focus = await sample(page);
        await other.close();
        const focusLost = focus.native.events.some(event => event.type === 'window' && event.code === 13);
        const focusGained = focus.native.events.some(event => event.type === 'window' && event.code === 12);
        assert(focusLost && focusGained);
        assert(!blurred.documentFocus && focus.documentFocus);
        assert(!blurred.native.aPressed);
        assert(focus.dom.some(event => event.type === 'blur' && event.target === 'window' && event.trusted));
        assert(focus.dom.some(event => event.type === 'focus' && event.target === 'window' && event.trusted));
        assert.deepEqual(events(focus, 'keyup').map(event => [event.code, event.key, event.repeat]), [[4, 97, 0]]);
        await page.keyboard.up('a');
        await advance(page);
        const released = await sample(page);
        assert(!released.native.aPressed);
        await clear(page);
        const resizedViewport = { width: device.viewport.width - 48, height: device.viewport.height - 36 };
        await page.setViewportSize(resizedViewport);
        await advance(page);
        const resized = await sample(page);
        assert.equal(resized.native.width, resizedViewport.width);
        assert.equal(resized.native.height, resizedViewport.height - 64);
        assert.equal(resized.native.pixelWidth, resizedViewport.width * device.deviceScaleFactor);
        assert.equal(resized.native.pixelHeight, (resizedViewport.height - 64) * device.deviceScaleFactor);
        assert(events(resized, 'window').some(event => event.code === 5));
        await page.setViewportSize(device.viewport);
        await advance(page);
        const pixel = await readPixels(page);
        assert(pixel.colored > 100 && pixel.opaque > 100);
        await advance(page, 6);
        const nextPixel = await readPixels(page);
        assert.notEqual(nextPixel.checksum, pixel.checksum);
        await page.screenshot({ path: path.join(output, `${name}.png`) });
        const beforeDispose = await sample(page);
        assert.equal(beforeDispose.metrics.starts, 1);
        assert.equal(beforeDispose.metrics.maxPending, 1);
        assert.equal(beforeDispose.metrics.duplicateTimestamps, 0);
        assert.equal(beforeDispose.metrics.callbacks, beforeDispose.metrics.frames);
        assert.equal(beforeDispose.native.frames, beforeDispose.metrics.frames);
        assert.equal(beforeDispose.metrics.pending, 1);
        assert.deepEqual(beforeDispose.errors, []);
        const disposed = await page.evaluate(() => window.libraryProbe.dispose());
        assert(disposed.native.disposed);
        assert.equal(disposed.native.wasInit, 0);
        assert.equal(disposed.metrics.pending, 0);
        const cleanupHandlers = groupedHandlers(disposed);
        assert.deepEqual(cleanupHandlers['sdl-html5'], []);
        assert.deepEqual(cleanupHandlers.unknown, []);
        assert.deepEqual(cleanupHandlers['emscripten-browser'].map(handler => [handler.target, handler.type]),
          [['document', 'pointerlockchange']]);
        assert.equal(cleanupHandlers.playwright.length, 6);
        assert.equal(await page.evaluate(() => document.getElementById('canvas').width), 0);
        await page.locator('#outside').focus();
        await page.keyboard.press('c');
        await page.mouse.move(180, 190);
        await page.mouse.down();
        await page.mouse.up();
        await page.waitForTimeout(80);
        const afterDispose = await sample(page);
        assert.equal(afterDispose.native.frames, disposed.native.frames);
        assert.equal(afterDispose.native.eventCount, disposed.native.eventCount);
        assert.deepEqual(errors, []);
        assert.deepEqual(external, []);
        Object.assign(observation, { status: 'passed', initial, mouse, keyboard, text, wheel, isolation, touch,
          held, focus, focusLost, focusGained, released, resizedViewport, resized,
          blurred, pixel, nextPixel, beforeDispose, disposed, afterDispose, cleanupHandlers });
      } catch (error) {
        Object.assign(observation, { status: 'failed', failure: String(error.stack || error),
          last: await sample(page).catch(() => null) });
      } finally {
        await context.close();
      }
    }
    const report = { schema: 'florr.library-browser-observation/1',
      independentFixture: true, originalApplicationExecuted: false,
      homepageAcceptance: false, productionIntegration: false,
      fixtureManifestSha256: sha256(await fs.readFile(path.join(directory, 'manifest.json'))),
      browser: browser.version(), reports, requests,
      status: reports.every(item => item.status === 'passed') ? 'passed' : 'failed',
      limitations: [
        'This tests the pinned SDK SDL2 backend, not equivalence to the original application.',
        'ASCII keypress text input is observed; composition, IME, mobile soft keyboards and audio are excluded.',
        'Playwright forced focus is disabled through CDP before switching tabs; no DOM events are synthesized.',
        'Touch-to-mouse and mouse-to-touch conversion are disabled by official SDL hints in this fixture.',
        'SDL_Quit is observed separately from Emscripten module and automation listener lifetimes.',
      ] };
    await fs.writeFile(path.join(output, 'report.json'), `${JSON.stringify(report, null, 2)}\n`);
    assert.equal(report.status, 'passed', `Library browser probe failed; see ${path.join(output, 'report.json')}`);
    return report;
  } finally {
    if (browser) await browser.close();
    await new Promise(resolve => server.close(resolve));
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const { values } = parseArgs({ options: {
    candidate: { type: 'string' }, build: { type: 'boolean', default: false },
    out: { type: 'string', default: 'reports/client/library-browser' },
    cache: { type: 'string', default: defaultCache },
  } });
  assert(values.candidate, '--candidate is required');
  if (values.build) await buildLibraryBrowserProbe({ out: values.candidate, cache: values.cache });
  const report = await probeLibraryBrowser({ candidate: values.candidate, out: values.out });
  process.stdout.write(`${JSON.stringify({ browser: report.browser,
    devices: report.reports.map(item => ({ name: item.name, focusLost: item.focusLost,
      focusGained: item.focusGained, frames: item.beforeDispose.native.frames,
      residualHandlers: Object.fromEntries(Object.entries(item.cleanupHandlers)
        .map(([owner, handlers]) => [owner, handlers.length])) })),
    homepageAcceptance: false }, null, 2)}\n`);
}
