import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { parse } from 'acorn';
import {
  bundleBrowserHosts, embeddedBrowserAssetModule, embeddedBrowserAssetSources,
} from '../../tools/client/recovery/bundle-browser-host.mjs';

const clientDirectory = fileURLToPath(new URL('../../client/', import.meta.url));
const embedded = await embeddedBrowserAssetModule(clientDirectory);
const source = await fs.readFile(
  new URL('../../client/host/home_assets_runtime.mjs', import.meta.url), 'utf8');
const pngPrefix = 'data:' + 'image/png;base64,';
let instance = 0;

async function loadPrepare() {
  const bundle = bundleBrowserHosts([
    ['home_assets_runtime.mjs', source],
    ['home_runner.mjs', `
      import { prepareHomeAssets } from './home_assets_runtime.mjs';
      export function startHome(environment) { return prepareHomeAssets(environment); }
    `],
  ], embedded);
  const module = await import(`data:text/javascript,${encodeURIComponent(
    `${bundle}\n// Isolated document registry ${instance++}\n`)}`);
  return module.startHome;
}

function fixture(load = async () => {}) {
  const events = [];
  const faces = [];
  const links = [];
  const document = {
    fonts: { add(font) { events.push('font-add'); faces.push(font); } },
    createElement(tag) {
      assert.equal(tag, 'link');
      events.push('link-create');
      return {};
    },
    head: { append(link) { events.push('link-append'); links.push(link); } },
  };
  const environment = {
    document,
    FontFace: class {
      constructor(family, source, descriptors) {
        events.push('font-create');
        Object.assign(this, { family, source, descriptors });
      }
      async load() {
        events.push('font-load');
        await load();
        events.push('font-loaded');
        return this;
      }
    },
  };
  return { environment, document, events, faces, links };
}

test('embedded assets retain exact bytes and complete font/Unicode licences', async () => {
  const { getHomeAssets } = await import(
    `data:text/javascript,${encodeURIComponent(embedded)}`);
  const assets = getHomeAssets();
  const files = await Promise.all(embeddedBrowserAssetSources.map(file =>
    fs.readFile(new URL(`../../client/${file}`, import.meta.url))));
  const [font, licence, small, large, touch, unicodeLicence] = files;
  assert(embedded.startsWith(`/*!\n${licence.toString('utf8')}\n${unicodeLicence.toString('utf8')}*/\n`));
  assert.equal(assets.font, `data:font/ttf;base64,${font.toString('base64')}`);
  assert.deepEqual(assets.icons, [
    { rel: 'icon', sizes: '32x32', source: pngPrefix + large.toString('base64') },
    { rel: 'icon', sizes: '16x16', source: pngPrefix + small.toString('base64') },
    { rel: 'apple-touch-icon', source: pngPrefix + touch.toString('base64') },
  ]);
  const ast = parse(embedded, { sourceType: 'module', ecmaVersion: 'latest' });
  assert(!ast.body.some(node => node.type === 'ImportDeclaration'));
});

test('asset registration loads the original Game face before registering document icons', async () => {
  const prepare = await loadPrepare();
  const state = fixture();
  await prepare(state.environment);
  assert.deepEqual(state.events.slice(0, 4),
    ['font-create', 'font-load', 'font-loaded', 'font-add']);
  assert.equal(state.faces.length, 1);
  const [font] = state.faces;
  assert.equal(font.family, 'Game');
  assert.match(font.source, /^url\("data:font\/ttf;base64,[A-Za-z0-9+/=]+"\) format\("truetype"\)$/);
  assert.deepEqual(font.descriptors, { style: 'normal', weight: '700' });
  assert.equal(state.links.length, 3);
  assert.deepEqual(state.links.map(link => [link.rel, link.sizes, link.type]), [
    ['icon', '32x32', 'image/png'],
    ['icon', '16x16', 'image/png'],
    ['apple-touch-icon', undefined, 'image/png'],
  ]);
  assert(state.links.every(link => link.href.startsWith(pngPrefix)));
});

test('concurrent startup shares pending font readiness and creates no early icons', async () => {
  const prepare = await loadPrepare();
  let release;
  const state = fixture(() => new Promise(resolve => { release = resolve; }));
  const first = prepare(state.environment);
  const second = prepare(state.environment);
  assert.equal(first, second);
  await Promise.resolve();
  assert.deepEqual(state.events, ['font-create', 'font-load']);
  assert.equal(state.faces.length, 0);
  assert.equal(state.links.length, 0);
  release();
  await Promise.all([first, second]);
  assert.equal(state.faces.length, 1);
  assert.equal(state.links.length, 3);
});

test('application restarts in one document retain the same resources and readiness', async () => {
  const prepare = await loadPrepare();
  const state = fixture();
  const first = prepare(state.environment);
  await first;
  const events = state.events.slice();
  const second = prepare({ ...state.environment });
  assert.equal(first, second);
  await second;
  assert.deepEqual(state.events, events);
  assert.equal(state.faces.length, 1);
  assert.equal(state.links.length, 3);
});

test('different documents receive independent font and icon resources', async () => {
  const prepare = await loadPrepare();
  const first = fixture();
  const second = fixture();
  const a = prepare(first.environment);
  const b = prepare(second.environment);
  assert.notEqual(a, b);
  await Promise.all([a, b]);
  assert.notEqual(first.faces[0], second.faces[0]);
  assert.notEqual(first.links[0], second.links[0]);
  assert.equal(first.links.length, 3);
  assert.equal(second.links.length, 3);
});

test('missing browser font APIs reject without allocating resources', async () => {
  const prepare = await loadPrepare();
  for (const missing of ['document', 'fonts', 'add', 'FontFace']) {
    const state = fixture();
    if (missing === 'document') delete state.environment.document;
    if (missing === 'fonts') delete state.document.fonts;
    if (missing === 'add') delete state.document.fonts.add;
    if (missing === 'FontFace') delete state.environment.FontFace;
    await assert.rejects(prepare(state.environment), /font registration is unavailable/);
    assert.deepEqual(state.events, []);
  }
});

test('font load failure remains a shared startup failure without registering resources', async () => {
  const prepare = await loadPrepare();
  const failure = new Error('font decode failed');
  const state = fixture(async () => { throw failure; });
  const first = prepare(state.environment);
  await assert.rejects(first, error => error === failure);
  const second = prepare(state.environment);
  assert.equal(first, second);
  await assert.rejects(second, error => error === failure);
  assert.deepEqual(state.events, ['font-create', 'font-load']);
  assert.equal(state.faces.length, 0);
  assert.equal(state.links.length, 0);
});
