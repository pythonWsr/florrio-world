import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { after, before, test } from 'node:test';
import { pathToFileURL } from 'node:url';

import { buildCandidate } from '../../tools/client/recovery/build.mjs';

const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const candidates = {};
let directory;

before(async () => {
  directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-client-browser-build-'));
  for (const configuration of ['diagnostic', 'release']) {
    const supplied = process.env[`CLIENT_BROWSER_${configuration.toUpperCase()}_DIRECTORY`];
    const output = supplied ?? path.join(directory, configuration);
    if (!supplied) {
      await buildCandidate({ config: configuration, runtime: 'browser', out: output });
    }
    const manifest = JSON.parse(await fs.readFile(path.join(output, 'manifest.json'), 'utf8'));
    const wasm = await fs.readFile(path.join(output, 'client.wasm'));
    const js = await fs.readFile(path.join(output, 'client.mjs'));
    candidates[configuration] = { output, manifest, wasm, js };
  }
});

after(async () => {
  if (directory) await fs.rm(directory, { recursive: true, force: true });
});

test('browser builds preserve the generated Emscripten artifacts', async () => {
  for (const [configuration, { output, manifest, wasm, js }] of Object.entries(candidates)) {
    assert.equal(manifest.schema, 'florr.client-browser-candidate/2');
    assert.equal(manifest.configuration, configuration);
    assert.deepEqual(manifest.wasm,
      { path: 'client.wasm', bytes: wasm.length, sha256: hash(wasm) });
    assert.deepEqual(manifest.js,
      { path: 'client.mjs', bytes: js.length, sha256: hash(js) });
    assert.deepEqual(wasm, await fs.readFile(path.join(output, 'cmake/client.wasm')));
    assert.deepEqual(js, await fs.readFile(path.join(output, 'cmake/client.mjs')));
    const module = await WebAssembly.compile(wasm);
    assert.deepEqual(manifest.imports, WebAssembly.Module.imports(module));
    assert.deepEqual(manifest.exports, WebAssembly.Module.exports(module));
    assert.equal(manifest.exports.filter(entry => entry.kind === 'memory').length, 1);
    assert(!manifest.exports.some(entry => entry.name === 'Nf'));
    assert.deepEqual(manifest.runtime.metadataAdaptations, []);
  }
});

test('browser builds use typed bindings without public heap interfaces', async () => {
  for (const { output, manifest, wasm } of Object.values(candidates)) {
    const { default: createRuntime } = await import(pathToFileURL(path.join(output, 'client.mjs')).href);
    let initialized = 0;
    const runtime = await createRuntime({
      wasmBinary: wasm,
      onRuntimeInitialized() { ++initialized; },
    });
    assert.equal(initialized, 1);
    assert.equal(manifest.runtime.framework, 'Emscripten');
    assert.equal(manifest.runtime.bindings, 'embind');
    assert.equal(manifest.runtime.constructors, 'generated-runtime');
    for (const name of manifest.runtime.publicExports) {
      assert.notEqual(runtime[name], undefined, name);
    }
    const heapDescriptor = Object.getOwnPropertyDescriptor(runtime, 'HEAPU8');
    const floatHeapDescriptor = Object.getOwnPropertyDescriptor(runtime, 'HEAPF32');
    assert(!heapDescriptor?.get || /not exported/.test(heapDescriptor.get.toString()));
    assert(!floatHeapDescriptor?.get ||
      /not exported/.test(floatHeapDescriptor.get.toString()));
    assert.equal(runtime._client_runtime_reset, undefined);
    assert.deepEqual(manifest.runtime.memoryViews, []);
    const frames = [];
    const app = runtime.createHomeApplication(bytes => {
      assert(bytes instanceof Uint8Array);
      frames.push(bytes.slice());
    });
    try {
      assert.equal(app.snapshot().initialized, false);
      app.resize(1280, 900, runtime.UiDevice.desktop);
      assert.equal(app.start(100, 100), false);
      assert.equal(frames.length, 0);
      assert.equal(app.setTextHost(undefined, undefined), false);
      assert.equal(app.setTextHost((text, size) => text.length * size * 0.5,
        () => undefined), true);
      app.configureBrowser('en-US', false, false, false);
      assert.equal(app.start(100, 100), true);
      assert.equal(frames.length, 1);
      assert.equal(app.setTextHost(() => 0, () => undefined), false);
      assert.equal(app.start(100, 100), false);
      assert.equal(frames.length, 1);
      assert.equal(app.frame(116), true);
      const state = app.snapshot();
      assert.equal(state.frames, 2);
      assert.equal(state.sampleMs, 116);
      assert.equal(state.pixelWidth, 1280);
      assert.equal(state.pixelHeight, 900);
      assert.equal(state.inFrame, false);
      assert.equal(state.textHostReady, true);
      assert.equal(state.titleFontSize, 80);
      assert.equal(state.loginButtons, 3);
      assert(state.loginWidth > 150);
      assert(state.loginHeight > 0);
      assert(state.registeredTargets >= 3);
      app.dispose();
      assert.equal(app.frame(132), false);
    } finally {
      app.dispose();
      app.delete();
    }
  }
});

test('browser dependency manifests exclude frozen and retired host bridges', async () => {
  const excluded = /(?:original_canvas|linear_memory|host\/abi\.cpp|host\/browser_runtime\.cpp|host\/keyboard_runtime\.cpp|\/reference\/|\/goals\/)/;
  for (const { output, manifest } of Object.values(candidates)) {
    assert(manifest.sources.includes('client/host/home_browser.cpp'));
    assert(manifest.sources.includes('client/browser/home_scene.cpp'));
    assert(manifest.sources.includes('client/browser/title_scene.cpp'));
    assert(manifest.sources.includes('client/browser/home_background.cpp'));
    assert(manifest.sources.includes('client/browser/home_toolbar_renderer.cpp'));
    assert(manifest.sources.includes('client/browser/login_icons.cpp'));
    assert(manifest.sources.includes('client/ui/login_icon_paths.cpp'));
    assert(manifest.sources.every(file => !excluded.test(file)));
    assert(manifest.dependencies.every(file => !excluded.test(file.path)));
    assert(manifest.inputs.every(file => !excluded.test(file.path)));
    for (const asset of manifest.assets) {
      const bytes = await fs.readFile(path.join(output, asset.path));
      assert.equal(bytes.length, asset.bytes);
      assert.equal(hash(bytes), asset.sha256);
    }
    for (const expected of ['home_text_runtime.mjs', 'home_nickname_input_runtime.mjs',
      'assets/fonts/Ubuntu-B.ttf', 'assets/fonts/ubuntu-LICENCE.txt',
      'assets/icons/favicon-16x16.png', 'assets/icons/favicon-32x32.png',
      'assets/icons/apple-touch-icon.png']) {
      assert(manifest.assets.some(asset => asset.path === expected));
      assert(manifest.inputs.some(input => input.path ===
        `client/${expected}` || input.path === `client/host/${expected}`));
    }
    for (const retired of ['canvas-host.mjs', 'canvas-runtime.mjs', 'socket-runtime.mjs']) {
      await assert.rejects(fs.stat(path.join(output, retired)), { code: 'ENOENT' });
    }
    assert.equal(manifest.compiler.lockSha256,
      manifest.inputs.find(file => file.path === 'client/toolchain-lock.json').sha256);
  }
});

test('browser manifests do not claim homepage or authorization acceptance', () => {
  for (const { manifest } of Object.values(candidates)) {
    assert.equal(manifest.maturity, 'homepage-in-progress');
    assert.equal(manifest.originalWasmRequired, false);
    assert.equal(manifest.homepageComplete, false);
    assert.equal(manifest.productionSelected, false);
    assert(manifest.limitations.some(value => /not yet accepted/.test(value)));
    assert(manifest.limitations.some(value => /account UI.*not yet accepted/.test(value)));
    assert(manifest.runtime.publicExports.includes('HomeAuthorization'));
  }
});

test('invalid runtime is rejected before output creation', async () => {
  const output = path.join(directory, 'invalid-runtime');
  await assert.rejects(buildCandidate({ runtime: 'unknown', out: output }),
    /Unsupported runtime: unknown/);
  await assert.rejects(fs.stat(output), { code: 'ENOENT' });
});
