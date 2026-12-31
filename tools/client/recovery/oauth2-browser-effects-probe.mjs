import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import vm from 'node:vm';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { parse } from 'acorn';
import { createOAuth2BrowserEffects } from '../../../client/host/oauth2_browser_effects.mjs';
import { BUILD, JS_SHA, sha256 } from './fixture.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const selectors = {
  state: 4625461, code: 4625543, contains: 4625624,
  cleanup: 4625892, encode: 4614152, navigate: 4615462,
};

function extractSelectors(source) {
  const wanted = new Set(Object.values(selectors));
  const found = new Map();
  const pending = [parse(source, { ecmaVersion: 'latest' })];
  while (pending.length) {
    const node = pending.pop();
    if (!node || typeof node !== 'object') continue;
    if (node.type === 'Property' && wanted.has(node.key.value)) {
      assert(!found.has(node.key.value), 'Duplicate original selector');
      found.set(node.key.value, source.slice(node.value.start, node.value.end));
    }
    for (const value of Object.values(node)) {
      if (Array.isArray(value)) pending.push(...value);
      else if (value && typeof value === 'object') pending.push(value);
    }
  }
  assert.equal(found.size, wanted.size, 'Missing original selector');
  return found;
}

function environment(input) {
  let location = input.location;
  const effects = [];
  const host = {
    URL, encodeURIComponent,
    document: { title: 'Fixture title' },
    console: { error: error => effects.push({
      effect: 'error', name: error.name, message: error.message,
    }) },
    history: {
      replaceState(state, title, url) {
        effects.push({ effect: 'history', state, title, url: url.href });
        if (input.historyFailure) throw new Error('fixture history failure');
        location = url.href;
      },
    },
  };
  Object.defineProperty(host, 'location', {
    get: () => location,
    set: value => {
      effects.push({ effect: 'navigate', url: value });
      if (input.navigationFailure) throw new Error('fixture navigation failure');
      location = value;
    },
  });
  return { host, effects, location: () => location };
}

function observe(input, original, sources) {
  const fixture = environment(input);
  let functions;
  if (original) {
    const context = vm.createContext({
      window: fixture.host, document: fixture.host.document,
      console: fixture.host.console, URL, encodeURIComponent,
      R: value => value, y: value => value, Aa: value => value,
    });
    const invoke = (name, ...args) =>
      vm.runInContext(`(${sources.get(selectors[name])})`, context)(...args);
    functions = {
      state: () => invoke('state'), code: () => invoke('code'),
      contains: value => invoke('contains', value),
      cleanup: () => invoke('cleanup'),
      encode: value => invoke('encode', value),
      navigate: value => invoke('navigate', value),
    };
  } else {
    const host = createOAuth2BrowserEffects({ environment: fixture.host });
    functions = {
      state: () => host.readQuery('state'), code: () => host.readQuery('code'),
      contains: host.containsCallbackQuery, cleanup: host.removeCallbackQuery,
      encode: host.encodeComponent, navigate: host.navigate,
    };
  }
  let result = null;
  let error = null;
  try {
    result = functions[input.operation](input.value) ?? null;
  } catch (caught) {
    error = { name: caught.name, message: caught.message };
  }
  // VM objects have different prototypes; this report compares browser values.
  return JSON.parse(JSON.stringify({
    result, error, location: fixture.location(), effects: fixture.effects,
  }));
}

export async function probeOAuth2BrowserEffects() {
  const js = await fs.readFile(path.join(root, 'reference/52618cae/client.js'), 'utf8');
  assert.equal(sha256(js), JS_SHA);
  const sources = extractSelectors(js);
  const cases = [];
  const ordinary = 'https://florr.io/?keep=one#fragment';
  for (const location of [
    ordinary,
    'https://florr.io/?state=&code=&oauth2=discord',
    'https://florr.io/?state=first&state=second&code=one&code=two',
    'https://florr.io/?state=a%2Bb+c&code=%E7%AC%A6%E5%8F%B7%00tail',
    'https://florr.io/?state=%EF%BF%BD&code=%',
    'not a URL',
  ]) {
    for (const operation of ['state', 'code', 'cleanup'])
      cases.push({ operation, location });
  }
  for (const [location, value] of [
    [ordinary, 'https://florr.io/'],
    [ordinary, 'https://elsewhere.invalid/different-path'],
    ['https://local.invalid/other?oauth2=discord', 'https://florr.io/?oauth2=discord'],
    ['https://florr.io/?oauth2=appleid', 'https://florr.io/?oauth2=discord'],
    ['https://florr.io/?a=1&a=2&b=', 'https://florr.io/?a=2&a=1&b='],
    ['https://florr.io/?a=1', 'https://florr.io/?a=1&a=1'],
    ['https://florr.io/?a=1', 'https://florr.io/?a=1&a=2'],
    ['https://florr.io/?a=+&b=%2B', 'https://florr.io/?a=%20&b=%2b'],
    [ordinary, 'not a URL'],
    ['not a URL', 'https://florr.io/'],
  ]) cases.push({ operation: 'contains', location, value });
  for (const value of [
    '', 'abcAZ09-_.!~*\'()', 'a b+c&?=/#', '\u72b6\u6001', 'x\0tail',
    '\ud83d\ude00', '\ud800', '\udfff',
  ]) cases.push({ operation: 'encode', location: ordinary, value });
  for (const historyFailure of [false, true]) cases.push({
    operation: 'cleanup',
    location: 'https://florr.io/?state=one&keep=1&state=two&code=&oauth2=discord&keep=2#hash',
    historyFailure,
  });
  for (const navigationFailure of [false, true]) cases.push({
    operation: 'navigate', location: ordinary,
    value: 'https://provider.invalid/?fixture=only', navigationFailure,
  });
  const observations = cases.map(input => {
    const expected = observe(input, true, sources);
    const candidate = observe(input, false, sources);
    return { input, expected, candidate,
      matches: isDeepStrictEqual(expected, candidate) };
  });
  const mismatches = observations.filter(row => !row.matches);
  return {
    schema: 'client.oauth2-browser-effects-differential/1', build: BUILD,
    jsSha256: JS_SHA,
    selectors: Object.fromEntries(Object.entries(selectors).map(([name, id]) => [
      name, { id, sourceSha256: sha256(sources.get(id)) },
    ])),
    candidateSha256: sha256(await fs.readFile(path.join(root,
      'client/host/oauth2_browser_effects.mjs'))),
    observations, mismatches,
    result: mismatches.length ? 'mismatched' : 'local-differential-passed',
    limitations: [
      'Exact original selector bodies run in isolated JavaScript realms with synthetic window effects.',
      'R, Aa and y are identity boundaries; native UTF-8/C-string conversions are not accepted here.',
      'No browser navigation, real credential, live provider, network request or natural startup is exercised.',
      'No storage owner, credential writer or state producer is implemented by this stateless adapter.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeOAuth2BrowserEffects();
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n',
    { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
