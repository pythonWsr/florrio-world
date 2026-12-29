import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import http from 'node:http';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../..');
const CONFIGURATIONS = ['diagnostic', 'release'];
const DEVICES = ['desktop', 'mobile'];
const AC_SOURCE = 'function Ac(a,b){$a.font="700 "+(2048*b|0)/2048+"px Game, Microsoft YaHei, sans-serif";return $a.measureText(a)}';
const sha256 = bytes => createHash('sha256').update(bytes).digest('hex');

async function browserCheck(configuration, device, identities) {
  const exceptions = [];
  const stderr = [];
  const stdout = [];
  addEventListener('error', event => exceptions.push({
    kind: 'error', message: event.message, filename: event.filename,
    line: event.lineno, column: event.colno,
  }));
  addEventListener('unhandledrejection', event => exceptions.push({
    kind: 'unhandledrejection', message: String(event.reason?.stack ?? event.reason),
  }));
  const report = {
    schema: 'florr.client-browser-runtime-check/1',
    configuration, device, identities,
    subsystemOnly: true, homepageComplete: false,
    environment: {
      userAgent: navigator.userAgent,
      width: innerWidth, height: innerHeight, dpr: devicePixelRatio,
      maxTouchPoints: navigator.maxTouchPoints,
      offscreenCanvas: typeof OffscreenCanvas !== 'undefined',
    },
    exceptions, stderr, stdout, widths: [], bounds: [], failures: [],
  };
  const same = (actual, expected, label) => {
    if (!Object.is(actual, expected)) {
      report.failures.push({ label, actual, expected });
    }
  };
  let module;
  let textPointer;
  let boundsPointer;
  try {
    const font = new FontFace('Game', "url('/Ubuntu-B.ttf')", { weight: '700' });
    await font.load();
    document.fonts.add(font);
    await document.fonts.ready;
    report.font = {
      family: font.family, weight: font.weight, status: font.status,
      checked: document.fonts.check('700 20px Game', 'Settings'),
    };
    if (font.status !== 'loaded' || !report.font.checked) {
      throw new Error('The local Game FontFace did not load');
    }
    if (typeof OffscreenCanvas === 'undefined') {
      throw new Error('This fixture requires an offscreen 2D canvas');
    }
    const directContext = new OffscreenCanvas(1, 1).getContext('2d');
    const fallbackContext = new OffscreenCanvas(1, 1).getContext('2d');
    const Ac = (a, b) => {
      directContext.font = '700 ' + ((2048 * b | 0) / 2048) +
        'px Game, Microsoft YaHei, sans-serif';
      return directContext.measureText(a);
    };
    fallbackContext.font = '700 20px sans-serif';
    report.font.gameWidth = Ac('Settings', 20).width;
    report.font.fallbackWidth = fallbackContext.measureText('Settings').width;
    report.font.differsFromFallback =
      report.font.gameWidth !== report.font.fallbackWidth;
    if (!report.font.differsFromFallback) {
      throw new Error('The Game FontFace has no distinct English width witness');
    }
    let initialized = 0;
    const { default: createClient } =
      await import('/' + configuration + '/client.mjs');
    module = await createClient({
      locateFile: file => '/' + configuration + '/' + file,
      print: value => stdout.push(String(value)),
      printErr: value => stderr.push(String(value)),
      onRuntimeInitialized: () => ++initialized,
    });
    same(initialized, 1, 'standard Emscripten runtime initialization count');
    const required = [
      '_malloc', '_free', '_client_runtime_reset', '_client_text_set',
      '_client_text_width', '_client_font_top', '_client_font_bottom',
      '_client_font_measure', '_client_font_cache_count',
      '_home_toolbar_reset', '_home_toolbar_count', '_home_toolbar_page',
      '_home_toolbar_group', '_home_toolbar_category', '_home_toolbar_shortcut',
      '_home_toolbar_shortcut_enabled', '_home_toolbar_dynamic_title',
      '_home_toolbar_title_size', '_home_toolbar_title_copy',
      '_home_toolbar_action_url_size', '_home_toolbar_action_url_copy',
      '_home_toolbar_alpha', '_home_toolbar_alpha_step', '_home_toolbar_activate',
      '_home_toolbar_shortcut_activate', '_home_toolbar_current_page',
    ];
    report.exports = Object.fromEntries(required.map(name => [
      name, typeof module[name] === 'function',
    ]));
    if (Object.values(report.exports).some(present => !present)) {
      throw new Error('A required Emscripten Module function is unavailable');
    }
    report.memory = {
      bytes: module.HEAPU8.byteLength,
      u8: module.HEAPU8 instanceof Uint8Array,
      f32: module.HEAPF32 instanceof Float32Array,
      sharedBuffer: module.HEAPU8.buffer === module.HEAPF32.buffer,
    };
    if (!report.memory.u8 || !report.memory.f32 || !report.memory.sharedBuffer) {
      throw new Error('Emscripten HEAP views are unavailable or disagree');
    }
    module._client_runtime_reset();
    textPointer = module._malloc(4096);
    boundsPointer = module._malloc(8);
    if (!textPointer || !boundsPointer) throw new Error('Fixture allocation failed');
    const titles = [
      'UI/Craft/Title', 'UI/Talent/Title', 'UI/Inventory/Title',
      'UI/Settings/Title', 'UI/Login/Title', 'UI/Achievements/Title',
      'UI/Guild/Title', 'UI/MobGallery/Title', 'UI/Shop/Title',
      'UI/Changelog/Title', 'UI/Social/Discord', 'UI/Social/QQ',
    ];
    const pages = [5, 7, 4, 1, 2, 10, 9, 6, 8, 3, 0, 0];
    const categories = [0, 0, 0, 0, 2, 1, 1, 1, 1, 2, 2, 2];
    const urls = [
      ...Array(10).fill(''), 'https://discord.com/invite/TRMtDSE',
      'https://qm.qq.com/q/5dMiUwLocg',
    ];
    const decoder = new TextDecoder();
    const copyToolbarText = (slot, kind) => {
      const length = module['_home_toolbar_' + kind + '_size'](slot);
      same(module['_home_toolbar_' + kind + '_copy'](slot, textPointer, 4096),
        length, kind + ' copied byte count @ ' + slot);
      return decoder.decode(module.HEAPU8.subarray(textPointer, textPointer + length));
    };
    same(module._home_toolbar_count(), 12, 'toolbar descriptor count');
    report.toolbar = { descriptors: [], activations: [] };
    for (let slot = 0; slot < 12; ++slot) {
      const entry = {
        slot, page: module._home_toolbar_page(slot),
        group: module._home_toolbar_group(slot),
        category: module._home_toolbar_category(slot),
        title: copyToolbarText(slot, 'title'),
        url: copyToolbarText(slot, 'action_url'),
        shortcut: module._home_toolbar_shortcut(slot),
        shortcutEnabled: module._home_toolbar_shortcut_enabled(slot),
        dynamicTitle: module._home_toolbar_dynamic_title(slot),
      };
      same(entry.page, pages[slot], 'toolbar page @ ' + slot);
      same(entry.group, slot < 3 ? 1 : 0, 'toolbar group @ ' + slot);
      same(entry.category, categories[slot], 'toolbar category @ ' + slot);
      same(entry.title, titles[slot], 'toolbar title @ ' + slot);
      same(entry.url, urls[slot], 'toolbar action URL @ ' + slot);
      same(entry.shortcut, [6, 27, 29][slot] ?? 0, 'toolbar shortcut @ ' + slot);
      same(entry.shortcutEnabled, slot < 3 ? 1 : 0, 'toolbar shortcut gate @ ' + slot);
      same(entry.dynamicTitle, slot === 0 ? 1 : 0, 'toolbar title provider @ ' + slot);
      report.toolbar.descriptors.push(entry);
    }
    same(module._home_toolbar_activate(3, 7, 8, 1, 0), 0,
      'stale toolbar generation rejected');
    same(module._home_toolbar_current_page(), 0, 'stale activation preserves home');
    same(module._home_toolbar_activate(3, 7, 7, 0, 0), 0,
      'toolbar activation requires input');
    same(module._home_toolbar_activate(0, 7, 8, 0, 1), 1,
      'toolbar shortcut does not depend on pointer generation');
    same(module._home_toolbar_current_page(), 5, 'keyboard activation selects Craft');
    same(module._home_toolbar_activate(3, 7, 7, 0, 1), 0,
      'toolbar item without an enabled shortcut rejects a keyboard activation');
    module._home_toolbar_reset();
    for (const [code, page] of [[6, 5], [6, 0], [27, 7], [41, 0], [41, 1], [29, 4]]) {
      same(module._home_toolbar_shortcut_activate(code), 1, 'toolbar shortcut activation ' + code);
      const current = module._home_toolbar_current_page();
      same(current, page, 'toolbar shortcut selection ' + code);
      report.toolbar.activations.push({ code, current });
    }
    same(module._home_toolbar_activate(10, 7, 7, 1, 0), 1,
      'page-zero toolbar command accepted');
    same(module._home_toolbar_current_page(), 4, 'page-zero command preserves selection');
    const opened = module._home_toolbar_alpha_step(3, 16, 1, 1, 1, 0, 0);
    const held = module._home_toolbar_alpha_step(3, 16, 0, 0, 0, 0, 0);
    const closed = module._home_toolbar_alpha_step(3, 16, 1, 0, 1, 0, 0);
    same(opened, 0.19282744824886322, 'toolbar 16 ms opening alpha');
    same(closed, 0.15564502775669098, 'toolbar 16 ms closing alpha');
    same(held, opened, 'toolbar outer gate preserves alpha');
    report.toolbar.fade = { opened, held, closed };
    module._home_toolbar_reset();
    same(module._home_toolbar_current_page(), 0, 'toolbar reset clears selection');
    same(module._home_toolbar_alpha(3), 0, 'toolbar reset clears alpha');
    const texts = [
      'Settings', 'Nickname', 'Show hitboxes', 'Inventory', 'Florr.io',
      '0123456789', '', 'AV fi _-', '\u8bbe\u7f6e',
      '\u6e38\u620f\u4e3b\u9875',
    ];
    const sizes = device === 'desktop'
      ? [12, 16, 20, 24, 36, 56, 20.125, 16.0001]
      : [15, 18, 24, 30, 42, 64, 28.125, 18.0001];
    const encoder = new TextEncoder();
    for (const inputSize of sizes) {
      const size = Math.fround(inputSize);
      for (const text of texts) {
        const bytes = encoder.encode(text);
        assertBuffer(bytes.length <= 4096, 'Fixture text exceeds its allocation');
        module.HEAPU8.set(bytes, textPointer);
        module._client_text_set(textPointer, bytes.length, size);
        const actual = module._client_text_width();
        const repeated = module._client_text_width();
        const direct = Ac(text, size);
        const expected = Math.fround(direct.width);
        same(actual, expected, 'width ' + JSON.stringify(text) + ' @ ' + size);
        same(repeated, expected, 'repeated width @ ' + size);
        report.widths.push({
          text, inputSize, size, font: directContext.font, actual,
          direct: direct.width, expected,
        });
      }
      const direct = Ac('0aA-_', size);
      const expectedTop = Math.fround(-direct.fontBoundingBoxAscent);
      const expectedBottom = Math.fround(direct.fontBoundingBoxDescent);
      const top = module._client_font_top(size);
      const bottom = module._client_font_bottom(size);
      module._client_font_measure(size, boundsPointer, boundsPointer + 4);
      const memoryTop = module.HEAPF32[boundsPointer >>> 2];
      const memoryBottom = module.HEAPF32[(boundsPointer + 4) >>> 2];
      same(top, expectedTop, 'font top @ ' + size);
      same(bottom, expectedBottom, 'font bottom @ ' + size);
      same(memoryTop, expectedTop, 'font top memory output @ ' + size);
      same(memoryBottom, expectedBottom, 'font bottom memory output @ ' + size);
      report.bounds.push({
        size, top, bottom, memoryTop, memoryBottom, expectedTop, expectedBottom,
      });
    }
    report.nativeFontBounds = module.clientFontBoundsAvailable;
    same(report.nativeFontBounds, true, 'native TextMetrics font bounds support');
    same(module._client_font_cache_count(), 0, 'uncached browser host policy');
    report.hostInstalled = typeof module.clientMeasureText === 'function';
    same(report.hostInstalled, true, 'default compiled EM_JS measurement host');
    report.page = {
      bodyText: document.body.innerText,
      domCanvasCount: document.querySelectorAll('canvas').length,
      nonScriptBodyChildren: [...document.body.children]
        .filter(element => element.tagName !== 'SCRIPT').length,
    };
    same(report.page.bodyText, '', 'fixture does not add visible page text');
    same(report.page.domCanvasCount, 0, 'measurement does not insert a Canvas');
    same(report.page.nonScriptBodyChildren, 0, 'fixture has no visible controls');
    report.resources = performance.getEntriesByType('resource').map(entry => ({
      url: entry.name, initiator: entry.initiatorType,
    }));
    for (const resource of report.resources) {
      same(new URL(resource.url).origin, location.origin, 'local-only resource');
    }
  } catch (error) {
    report.failures.push({ label: 'fixture exception', message: String(error.stack ?? error) });
  } finally {
    if (module && textPointer) module._free(textPointer);
    if (module && boundsPointer) module._free(boundsPointer);
  }
  report.passed = report.failures.length === 0 && exceptions.length === 0 &&
    stderr.length === 0;
  document.querySelector('#result').textContent = JSON.stringify(report);
  await fetch('/result', {
    method: 'POST', headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(report),
  });

  function assertBuffer(condition, message) {
    if (!condition) throw new Error(message);
  }
}

async function main() {
  const args = process.argv.slice(2);
  if (args.length === 1 && args[0] === '--help') {
    console.log('Usage: node tools/client/recovery/browser-runtime-check.mjs --diagnostic <browser-build> --release <browser-build> --out <new-directory>');
    return;
  }
  const options = {};
  for (let index = 0; index < args.length; index += 2) {
    assert(['--diagnostic', '--release', '--out'].includes(args[index]));
    assert(args[index + 1], 'Missing argument value');
    assert(!Object.hasOwn(options, args[index].slice(2)), 'Duplicate argument');
    options[args[index].slice(2)] = path.resolve(args[index + 1]);
  }
  assert(options.diagnostic && options.release && options.out, 'All paths are required');
  await fs.mkdir(options.out);
  const originalJs = await fs.readFile(path.join(ROOT, 'reference/52618cae/client.js'), 'utf8');
  assert(originalJs.includes(AC_SOURCE), 'The retained original Ac expression changed');
  const assets = new Map();
  const identities = {};
  for (const configuration of CONFIGURATIONS) {
    const manifest = JSON.parse(await fs.readFile(path.join(options[configuration], 'manifest.json'), 'utf8'));
    assert.equal(manifest.runtime.framework, 'Emscripten');
    assert.equal(manifest.homepageComplete, false);
    identities[configuration] = {};
    for (const name of ['client.mjs', 'client.wasm']) {
      const bytes = await fs.readFile(path.join(options[configuration], name));
      const digest = sha256(bytes);
      const expected = name.endsWith('.mjs') ? manifest.js : manifest.wasm;
      assert.equal(digest, expected.sha256, 'Browser artifact identity changed');
      identities[configuration][name] = { bytes: bytes.length, sha256: digest };
      assets.set('/' + configuration + '/' + name, {
        bytes, type: name.endsWith('.mjs') ? 'text/javascript' : 'application/wasm',
      });
    }
  }
  const font = await fs.readFile(path.join(ROOT, 'reference/52618cae/Ubuntu-B.ttf'));
  assets.set('/Ubuntu-B.ttf', { bytes: font, type: 'font/ttf' });
  const evidence = {
    originalAc: AC_SOURCE,
    originalJsSha256: sha256(Buffer.from(originalJs)),
    font: { bytes: font.length, sha256: sha256(font) },
  };
  await fs.writeFile(path.join(options.out, 'identities.json'),
    JSON.stringify({ identities, evidence }, null, 2) + '\n');
  const requests = [];
  const reports = new Map();
  const server = http.createServer(async (request, response) => {
    const url = new URL(request.url, 'http://127.0.0.1');
    requests.push({ method: request.method, path: url.pathname, query: url.search });
    response.setHeader('Cache-Control', 'no-store');
    response.setHeader('Content-Security-Policy',
      "default-src 'none'; script-src 'self' 'unsafe-inline' 'wasm-unsafe-eval'; connect-src 'self'; font-src 'self'");
    try {
      if (request.method === 'GET' && url.pathname === '/') {
        const configuration = url.searchParams.get('configuration');
        const device = url.searchParams.get('device');
        const hold = url.searchParams.get('hold') === '1';
        assert(CONFIGURATIONS.includes(configuration) && DEVICES.includes(device));
        response.setHeader('Content-Type', 'text/html; charset=utf-8');
        const start = '<!doctype html><meta charset="utf-8">' +
          '<meta name="viewport" content="width=device-width,initial-scale=1">' +
          '<title>Client runtime check</title><body>' +
          '<script id="result" type="application/json">{}</script>' +
          '<script type="module">const run=()=>(' + browserCheck.toString() + ')(' +
          JSON.stringify(configuration) + ',' + JSON.stringify(device) + ',' +
          JSON.stringify({ ...identities[configuration], ...evidence }) + ');' +
          (hold ? 'globalThis.startClientRuntimeCheck=run;' : 'await run();') +
          '</script></body>';
        response.end(start);
        return;
      }
      if (request.method === 'GET' && assets.has(url.pathname)) {
        const asset = assets.get(url.pathname);
        response.setHeader('Content-Type', asset.type);
        response.end(asset.bytes);
        return;
      }
      if (request.method === 'GET' && url.pathname === '/favicon.ico') {
        response.writeHead(204).end();
        return;
      }
      if (request.method === 'POST' && url.pathname === '/result') {
        let text = '';
        for await (const chunk of request) {
          text += chunk;
          assert(text.length <= 2 * 1024 * 1024, 'Oversized result');
        }
        const report = JSON.parse(text);
        assert(CONFIGURATIONS.includes(report.configuration) && DEVICES.includes(report.device));
        const key = report.configuration + '-' + report.device;
        assert(!reports.has(key), 'Duplicate check result');
        reports.set(key, report);
        await fs.writeFile(path.join(options.out, key + '.json'),
          JSON.stringify(report, null, 2) + '\n');
        response.writeHead(204).end();
        console.log(key + ': ' + (report.passed ? 'PASS' : 'FAIL') +
          ', widths=' + report.widths.length + ', bounds=' + report.bounds.length +
          ', exceptions=' + report.exceptions.length + ', stderr=' + report.stderr.length);
        if (reports.size === CONFIGURATIONS.length * DEVICES.length) {
          await finish();
        }
        return;
      }
      response.writeHead(404).end();
    } catch (error) {
      response.writeHead(400, { 'Content-Type': 'text/plain' }).end(String(error));
    }
  });
  let finished = false;
  const timeout = setTimeout(() => finish('Fixture timed out'), 240_000);
  async function finish(error) {
    if (finished) return;
    finished = true;
    clearTimeout(timeout);
    const summary = {
      schema: 'florr.client-browser-runtime-check-summary/1',
      homepageComplete: false, subsystemOnly: true,
      passed: !error && reports.size === 4 &&
        [...reports.values()].every(report => report.passed),
      error, requests,
      reports: [...reports.keys()],
    };
    await fs.writeFile(path.join(options.out, 'summary.json'),
      JSON.stringify(summary, null, 2) + '\n');
    process.exitCode = summary.passed ? 0 : 1;
    server.close();
    server.closeIdleConnections();
    console.log('Report directory: ' + options.out);
  }
  process.once('SIGINT', () => finish('Interrupted'));
  process.once('SIGTERM', () => finish('Terminated'));
  await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
  console.log('Fixture URL: http://127.0.0.1:' + server.address().port);
  console.log('Append /?configuration=diagnostic|release&device=desktop|mobile');
}

await main();
