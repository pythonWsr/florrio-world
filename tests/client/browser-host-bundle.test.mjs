import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import { test } from 'node:test';
import { parse } from 'acorn';
import {
  browserHostModules, bundleBrowserHosts,
} from '../../tools/client/recovery/bundle-browser-host.mjs';

test('browser host linking preserves module scopes and typed imports', async () => {
  const bundle = bundleBrowserHosts([
    ['first.mjs', 'const local = 3; export function read() { return local; }'],
    ['second.mjs', 'const local = 5; export function read() { return local; }'],
    ['home_runner.mjs', `
      import factory from './client.mjs';
      import { read as first } from './first.mjs';
      import { read as second } from './second.mjs';
      export function startHome() { return [factory(), first(), second()]; }
    `],
  ]);
  const module = await import(`data:text/javascript,${encodeURIComponent(
    'const createFlorrRuntime = () => 7;\n' + bundle)}`);
  assert.deepEqual(module.startHome(), [7, 3, 5]);
  assert(!parse(bundle, { sourceType: 'module', ecmaVersion: 'latest' }).body
    .some(node => node.type === 'ImportDeclaration'));
});

test('browser host linking does not rewrite strings or nested source', async () => {
  const bundle = bundleBrowserHosts([['home_runner.mjs', `
    // export function in a comment is not an export.
    export async function startHome() {
      return 'import x from "./not-a-module.mjs"; export default x;';
    }
  `]]);
  const module = await import(`data:text/javascript,${encodeURIComponent(bundle)}`);
  assert.equal(await module.startHome(),
    'import x from "./not-a-module.mjs"; export default x;');
});

test('browser host linking rejects unsupported module contracts', () => {
  assert.throws(() => bundleBrowserHosts([
    ['home_runner.mjs', 'import x from "./missing.mjs";'],
  ]), /Unresolved browser import/);
  assert.throws(() => bundleBrowserHosts([
    ['home_runner.mjs', 'export default 1;'],
  ]), /Unsupported browser export/);
  assert.throws(() => bundleBrowserHosts([
    ['home_runner.mjs', 'export const mutable = 1;'],
  ]), /export named functions/);
  assert.throws(() => bundleBrowserHosts([]), /Missing browser entry/);
});

test('all shipped browser adapters link into one script without server inputs', async () => {
  const sources = await Promise.all(browserHostModules.map(async ([name, relative]) => {
    assert(!relative.includes('server'));
    return [name, await fs.readFile(new URL(`../../client/${relative}`, import.meta.url), 'utf8')];
  }));
  const bundle = bundleBrowserHosts(sources);
  assert.match(bundle, /export const startHome = florrBrowserHost.startHome/);
  assert(!parse(bundle, { sourceType: 'module', ecmaVersion: 'latest' }).body
    .some(node => node.type === 'ImportDeclaration'));
});
