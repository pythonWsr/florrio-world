import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import vm from 'node:vm';
import { isDeepStrictEqual } from 'node:util';
import { fileURLToPath } from 'node:url';
import { parse } from 'acorn';
import { addFunctionExports } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import {
  buildOAuth2HostFixture, oauth2Environment, oauth2HostFixture, root, sources,
} from './oauth2-host-fixture.mjs';

const selectors = {
  state: 4625461, code: 4625543, contains: 4625624,
  cleanup: 4625892, encode: 4614152, navigate: 4615462,
};
const helperNames = ['Ca', 'y', 'Ka', 'La', 'Aa', 'R'];
const plain = value => JSON.parse(JSON.stringify(value));

function extract(source) {
  const selectorSources = new Map();
  const helpers = new Map();
  const pending = [parse(source, { ecmaVersion: 'latest' })];
  while (pending.length) {
    const node = pending.pop();
    if (!node || typeof node !== 'object') continue;
    if (node.type === 'FunctionDeclaration' && helperNames.includes(node.id?.name)) {
      assert(!helpers.has(node.id.name), 'Ambiguous original string helper');
      helpers.set(node.id.name, source.slice(node.start, node.end));
    }
    if (node.type === 'Property' && Object.values(selectors).includes(node.key.value)) {
      assert(!selectorSources.has(node.key.value), 'Duplicate original selector');
      selectorSources.set(node.key.value, source.slice(node.value.start, node.value.end));
    }
    for (const value of Object.values(node)) {
      if (Array.isArray(value)) pending.push(...value);
      else if (value && typeof value === 'object') pending.push(value);
    }
  }
  assert.equal(helpers.size, helperNames.length);
  assert.equal(selectorSources.size, Object.keys(selectors).length);
  return { helpers, selectorSources };
}

async function originalHost(module, extracted, input) {
  let e;
  const state = oauth2Environment(input);
  const { events, environment } = state;
  const bytes = () => new Uint8Array(e.Nf.buffer);
  const view = () => new DataView(e.Nf.buffer);
  const alloc = size => {
    const at = e.Qf(size);
    assert(at > 0);
    bytes().fill(0, at, at + size);
    return at;
  };
  const rawString = value => {
    const at = alloc(value.length + 1);
    bytes().set(value, at);
    return at;
  };
  const cbytes = at => {
    if (!at) return null;
    const end = bytes().indexOf(0, at);
    assert(end >= at);
    return [...bytes().subarray(at, end)];
  };
  const context = vm.createContext({
    window: environment, document: environment.document,
    console: environment.console, URL, encodeURIComponent, TextDecoder,
    Bc: new TextDecoder('utf8'), ba: alloc,
  });
  vm.runInContext([...extracted.helpers.values()].join('\n'), context);
  const invoke = (name, ...args) => vm.runInContext(
    `(${extracted.selectorSources.get(selectors[name])})`, context)(...args);
  const imports = {};
  for (const entry of WebAssembly.Module.imports(module)) {
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      if (entry.module === 'a' && entry.name === 'Ka') {
        bytes().copyWithin(args[0], args[1], args[1] + args[2]);
        return;
      }
      if (entry.module === 'a' && entry.name === 'a' && args[0] === selectors.encode) {
        const at = view().getUint32(args[2], true);
        events.push(['encode', context.y(at)]);
        return invoke('encode', at);
      }
      throw new Error(`Undeclared original import ${entry.module}.${entry.name}: ${args}`);
    };
  }
  ({ exports: e } = await WebAssembly.instantiate(module, imports));
  context.P = bytes();
  context.X = new Int8Array(e.Nf.buffer);
  let result = null;
  let error = null;
  try {
    if (input.operation === 'encode') {
      const raw = Buffer.from(input.hex, 'hex');
      const output = alloc(12);
      e.observe_encode(output, rawString(raw), raw.length);
      const dynamic = bytes()[output + 11] & 128;
      const start = dynamic ? view().getUint32(output, true) : output;
      const length = dynamic ? view().getUint32(output + 4, true) : bytes()[output + 11];
      result = [...bytes().subarray(start, start + length)];
    } else if (input.operation === 'state' || input.operation === 'code') {
      events.push(['query', input.operation]);
      result = cbytes(invoke(input.operation));
    } else if (input.operation === 'contains') {
      const at = rawString(Buffer.from(input.hex, 'hex'));
      events.push(['contains', context.y(at)]);
      result = Boolean(invoke('contains', at));
    } else if (input.operation === 'navigate') {
      invoke('navigate', rawString(Buffer.from(input.hex, 'hex')));
    } else if (input.operation === 'cleanup') {
      events.push(['cleanup']);
      invoke('cleanup');
    } else assert.fail('Unknown probe operation');
  } catch (caught) {
    error = { name: caught.name, message: caught.message };
  }
  return plain({ result, error, events, location: state.location() });
}

function candidateHost(runtime, input) {
  const state = oauth2HostFixture(runtime, input);
  let result = null;
  let error = null;
  try {
    const raw = () => Uint8Array.from(Buffer.from(input.hex, 'hex'));
    if (input.operation === 'encode') result = state.app.encode(raw());
    else if (input.operation === 'state') result = state.app.readQuery(false);
    else if (input.operation === 'code') result = state.app.readQuery(true);
    else if (input.operation === 'contains') result = state.app.contains(raw());
    else if (input.operation === 'navigate') state.app.navigate(raw());
    else if (input.operation === 'cleanup') state.app.remove();
    else assert.fail('Unknown probe operation');
  } catch (caught) {
    error = { name: caught.name, message: caught.message };
  }
  const resultState = plain({
    result, error, events: state.events, location: state.location(),
  });
  state.dispose();
  return resultState;
}

function fixtures() {
  const cases = [];
  const base = 'https://florr.io/?keep=1#hash';
  const addBytes = (operation, raw, extra = {}) =>
    cases.push({ operation, hex: Buffer.from(raw).toString('hex'), location: base, ...extra });
  for (const text of [
    '', 'asciiAZ09-_.!~*\'()', 'a b+c&?=/#', '\u72b6\u6001',
    '\ud83d\ude00', 'x\0ignored', '\0ignored', 'x'.repeat(16),
    'x'.repeat(17), '\ufeffshort', `\ufeff${'x'.repeat(17)}`,
    '\u00e9'.repeat(512),
  ]) addBytes('encode', Buffer.from(text));
  // Complete malformed sequences exercise the SDK decoder without depending
  // on the original's reads beyond an incomplete terminal sequence.
  for (const raw of [
    [0xc0, 0xaf], [0xed, 0xa0, 0x80], [0xed, 0xbf, 0xbf],
    [0xf4, 0x90, 0x80, 0x80], [0x80, 0x80, 0x80, 0x80],
    [0xe0, 0x80, 0x80],
  ]) {
    addBytes('encode', raw);
    addBytes('encode', [...Array(17).fill(0x78), ...raw]);
  }
  for (const location of [
    base, 'https://florr.io/?state=&code=',
    'https://florr.io/?state=first&state=second&code=one&code=two',
    'https://florr.io/?state=a%2Bb+c&code=%E7%AC%A6%F0%9F%98%80',
    'https://florr.io/?state=%00suffix&code=prefix%00suffix',
    'https://florr.io/?state=%EF%BB%BF&code=%EF%BF%BD',
    'https://florr.io/?state=%ED%A0%80&code=%',
    'not a URL',
  ]) {
    cases.push({ operation: 'state', location });
    cases.push({ operation: 'code', location });
    cases.push({ operation: 'cleanup', location });
  }
  for (const [location, callback] of [
    [base, 'https://florr.io/'],
    ['https://local.invalid/other?oauth2=discord', 'https://florr.io/?oauth2=discord'],
    ['https://florr.io/?a=1&a=2&b=', 'https://florr.io/?a=2&a=1&b='],
    ['https://florr.io/?a=1', 'https://florr.io/?a=1&a=2'],
    [base, 'https://florr.io/\0invalid suffix'],
    [base, 'not a URL'],
    ['not a URL', 'https://florr.io/'],
  ]) addBytes('contains', Buffer.from(callback), { location });
  for (const historyFailure of [false, true]) cases.push({
    operation: 'cleanup', historyFailure,
    location: 'https://florr.io/?state=one&state=two&oauth2=discord&code=&keep=1#hash',
  });
  for (const navigationFailure of [false, true])
    addBytes('navigate', Buffer.from('https://provider.invalid/?fixture=only\0ignored'),
      { navigationFailure });
  return cases;
}

export async function probeOAuth2Host({ release = false } = {}) {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js'), 'utf8'),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const extracted = extract(js);
  const patched = addFunctionExports(wasm, { observe_encode: 1254 });
  const module = await WebAssembly.compile(patched.bytes);
  const built = await buildOAuth2HostFixture({ release });
  const observations = [];
  try {
    for (const input of fixtures()) {
      const expected = await originalHost(module, extracted, input);
      const candidate = candidateHost(built.runtime, input);
      observations.push({ input, expected, candidate,
        matches: isDeepStrictEqual(expected, candidate) });
    }
  } finally { await built.dispose(); }
  const mismatches = observations.filter(row => !row.matches);
  return {
    schema: 'client.oauth2-host-differential/1', build: BUILD,
    originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    transformation: patched.transformation,
    runtime: release ? 'emscripten-O3' : 'emscripten-O0',
    originalHelperSources: Object.fromEntries([...extracted.helpers].map(
      ([name, source]) => [name, sha256(source)])),
    candidateSources: await Promise.all([...sources, 'client/browser/oauth2_host.hpp',
      'client/browser/local_storage_host.hpp',
      'client/host/oauth2_browser_effects.mjs'].map(async file => ({
      path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
    }))),
    observations, mismatches,
    result: mismatches.length ? 'mismatched' : 'local-differential-passed',
    limitations: [
      'Only an export is added to execute the original native URI bridge; original code and data remain unchanged.',
      'The six exact original selectors and six exact string helpers execute in isolated synthetic browser realms.',
      'The candidate uses the pinned Emscripten/Embind standard UTF-8 bridge with TEXTDECODER=1, not a custom codec.',
      'Incomplete terminal UTF-8, allocation failure and disabled TextDecoder environments are not accepted.',
      'Shared storage, caches and pending ownership have separate typed integration tests, not full original-startup comparison.',
      'No real credential, state producer, integrity helper, external navigation or complete authorization is exercised.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeOAuth2Host({ release: process.argv.includes('--release') });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
