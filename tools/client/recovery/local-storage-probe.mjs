import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { addFunctionExports } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = ['client/core/local_storage.cpp'];
const hex = value => Buffer.from(value).toString('hex');
const action = (kind, key = '', value = '', flag = 0) => ({ kind, key, value, flag });
const get = key => action('get', key);
const set = (key, value) => action('set', key, value);
const remove = key => action('delete', key);
const external = (key, value) => action('external', key, value ?? '', Number(value !== null));
const availability = value => action('availability', '', '', Number(value));
const fault = (kind, count = 1) => action('fault', kind, '', count);

export function localStorageScenarios() {
  const scenarios = [
    { name: 'missing-empty-positive-cache', actions: [
      get('key'), get('key'), external('key', ''), get('key'),
      external('key', 'first'), get('key'), external('key', 'external'),
      get('key'), remove('key'), get('key'), external('key', 'later'), get('key')] },
    { name: 'writes-removals-and-identical-values', actions: [
      set('key', ''), get('key'), set('key', ''), set('key', 'first'),
      set('key', 'first'), get('key'), remove('key'), remove('key'), get('key')] },
    { name: 'unavailable-is-shared-and-cached', actions: [
      availability(false), get('key'), set('key', ''), get('key'),
      availability(true), set('other', 'cached'), get('other'),
      remove('key'), get('key'), get('missing')] },
    { name: 'availability-result-does-not-refresh', actions: [
      get('missing'), availability(false), external('new', 'value'), get('new'),
      set('key', 'value'), remove('key')] },
    { name: 'availability-failure-keeps-prior-write', actions: [
      fault('available'), set('key', 'value'), get('key'), set('key', 'value'),
      get('other'), set('other', 'second'), get('other')] },
    { name: 'availability-failure-is-retryable', actions: [
      fault('available', 2), get('first'), get('second'), get('third')] },
    { name: 'write-failure-keeps-cache-and-suppresses-repeat', actions: [
      external('key', 'external'), fault('write'), set('key', 'cached'),
      get('key'), set('key', 'cached'), remove('key'), get('key')] },
    { name: 'remove-failure-discards-cache-before-effect', actions: [
      set('key', 'first'), external('key', 'external'), fault('remove'),
      remove('key'), get('key'), remove('key'), get('key')] },
    { name: 'read-failure-does-not-cache-absence', actions: [
      external('key', 'first'), fault('read'), get('key'), get('key'),
      external('key', 'external'), get('key')] },
    { name: 'cstring-key-value-and-present-empty', actions: [
      set('key\0suffix', 'value\0suffix'), get('key'), get('key\0other'),
      set('key\0different', 'value\0other'), remove('key\0tail'),
      external('key', '\0suffix'), get('key'), external('key', 'external'), get('key'),
      set('', '\0suffix'), get(''), remove('\0ignored'), get('')] },
    { name: 'long-and-unicode-owned-copies', actions: [
      set('k'.repeat(128), 'v'.repeat(4096)), get('k'.repeat(128)),
      external('k'.repeat(128), 'changed'), get('k'.repeat(128)),
      set('\u5171\u4eab', '\u503c\ud83d\ude00'), get('\u5171\u4eab'),
      remove('\u5171\u4eab'), get('\u5171\u4eab')] },
    { name: 'ordinary-oauth-settings-shared-keys', actions: [
      set('cp6_oauth2_state', 'synthetic-state'),
      set('florrio_lang', 'zh_CN'), set('oauth2_data_DO_NOT_SHARE', 'synthetic-data'),
      remove('oauth2_token_DO_NOT_SHARE'), get('cp6_oauth2_state'),
      get('florrio_lang'), get('oauth2_data_DO_NOT_SHARE')] },
  ];
  const keys = ['', 'short', 'prefix\0tail', 'prefix',
    'key-'.repeat(12), '\u5b58\u50a8', 'florrio_settings', 'cp6_oauth2_state'];
  const values = ['', '\0tail', 'first', 'other\0tail', '\u6587\u5b57',
    'v'.repeat(256), 'same', 'same'];
  for (let scenario = 0; scenario < 24; ++scenario) {
    let seed = scenario + 1;
    const next = () => (seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0);
    const actions = [];
    for (let step = 0; step < 48; ++step) {
      const kind = next() % 9, key = keys[next() % keys.length];
      const value = values[next() % values.length];
      if (kind < 3) actions.push(get(key));
      else if (kind < 5) actions.push(set(key, value));
      else if (kind === 5) actions.push(remove(key));
      else if (kind === 6) actions.push(external(key, value));
      else if (kind === 7) actions.push(availability(Boolean(next() & 1)));
      else actions.push(fault(['available', 'read', 'write', 'remove'][next() % 4]));
    }
    scenarios.push({ name: `mixed-sequence-${scenario}`, actions });
  }
  return scenarios;
}

function execute(command, args, input) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
    maxBuffer: 16 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

async function observeOriginal(module, actions) {
  let e;
  const storage = new Map(), events = [];
  let available = true, failure = '', failures = 0;
  const bytes = () => new Uint8Array(e.Nf.buffer);
  const view = () => new DataView(e.Nf.buffer);
  const get32 = at => view().getUint32(at, true);
  const allocate = size => {
    const at = e.Qf(Math.max(size, 16));
    assert(at > 0 && at + size <= bytes().length);
    bytes().fill(0, at, at + size);
    return at;
  };
  const allocateString = text => {
    const data = Buffer.from(`${text}\0`), at = allocate(data.length);
    bytes().set(data, at);
    return at;
  };
  const cstring = at => {
    const end = bytes().indexOf(0, at);
    assert(end >= at);
    return Buffer.from(bytes().subarray(at, end)).toString('utf8');
  };
  const effect = event => {
    events.push(event);
    if (failures && event[0] === failure) {
      --failures;
      throw new Error('declared-storage-failure');
    }
  };
  const imports = {};
  for (const entry of WebAssembly.Module.imports(module)) {
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      if (entry.module === 'a' && entry.name === 'Ka') {
        bytes().copyWithin(args[0], args[1], args[1] + args[2]);
        return;
      }
      if (entry.module === 'a' && entry.name === 'a') {
        const [selector, , descriptor] = args;
        if (selector === 4632807) {
          effect(['available', String(available)]);
          return Number(!available);
        }
        const key = cstring(get32(descriptor));
        if (selector === 4625006) {
          effect(['read', hex(key)]);
          const value = storage.get(key) || null;
          return value === null ? 0 : allocateString(value);
        }
        if (selector === 4624894) {
          const value = cstring(get32(descriptor + 4));
          effect(['write', hex(key), hex(value)]);
          storage.set(key, value);
          return 0;
        }
        if (selector === 4624956) {
          effect(['remove', hex(key)]);
          storage.delete(key);
          return 0;
        }
      }
      throw new Error(`Undeclared original import ${entry.module}.${entry.name}(${args})`);
    };
  }
  ({ exports: e } = await WebAssembly.instantiate(module, imports));
  const results = [], output = allocate(16);
  for (const { kind, key, value, flag } of actions) {
    events.length = 0;
    let result = null, failed = false;
    const keyAt = allocateString(key), valueAt = allocateString(value);
    try {
      if (kind === 'get') {
        bytes().fill(0, output, output + 16);
        e.observe_read(output, keyAt);
        if (bytes()[output + 12]) {
          const allocated = bytes()[output + 11] & 128;
          const begin = allocated ? get32(output) : output;
          const length = allocated ? get32(output + 4) : bytes()[output + 11];
          result = Buffer.from(bytes().subarray(begin, begin + length)).toString('hex');
          if (allocated) e.Pf(begin);
        }
      } else if (kind === 'set') e.observe_write(keyAt, valueAt);
      else if (kind === 'delete') e.observe_remove(keyAt);
      else if (kind === 'external') {
        if (flag) storage.set(key, value);
        else storage.delete(key);
      } else if (kind === 'availability') available = Boolean(flag);
      else if (kind === 'fault') { failure = key; failures = flag; }
      else assert.fail(`Unknown action ${kind}`);
    } catch (error) {
      assert.equal(error.message, 'declared-storage-failure');
      failed = true;
    } finally {
      e.Pf(keyAt);
      e.Pf(valueAt);
    }
    results.push({ value: result, failed, events: structuredClone(events) });
  }
  return results;
}

export async function probeLocalStorage({ emscripten = false } = {}) {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_read: 610, observe_write: 706, observe_remove: 732,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const observations = [];
  for (const scenario of localStorageScenarios()) {
    observations.push({ ...scenario,
      expected: await observeOriginal(module, scenario.actions) });
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-local-storage-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror', '-Iclient',
      'tests/client/local-storage-probe-driver.cpp', ...sources,
      ...(emscripten ? ['-fexceptions', '-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const input = observations.map(({ actions }) => [
      actions.length,
      ...actions.map(({ kind, key, value, flag }) =>
        `${kind} +${hex(key)} +${hex(value)} ${flag}`),
    ].join('\n')).join('\n') + '\n';
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], input)
      .trimEnd().split('\n').map(line => JSON.parse(line));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = output[index];
      row.matches = isDeepStrictEqual(row.expected, row.candidate);
      if (!row.matches) mismatches.push(row);
    }
    return {
      schema: 'client.local-storage-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : 'native',
      candidateSources: await Promise.all([
        'client/core/local_storage.hpp', ...sources,
        'tests/client/local-storage-probe-driver.cpp',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      scenarios: observations.length,
      operations: observations.reduce((count, row) => count + row.actions.length, 0),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Only ordinary shared native storage functions execute; no stored credentials, decoder, integrity routine or protection is invoked.',
        'The four browser storage effects and host exceptions are declared synthetic fixtures, not natural browser startup.',
        'Keys and values are synthetic; UTF-8/C-string prefixes are compared, not the entire malformed UTF-8 conversion contract.',
        'Original code/data sections are unchanged; only exports are appended.',
        'SDK exception-enabled differential drivers exercise failure continuations; the production module remains exception-disabled.',
        'Shared startup ownership, complete OAuth authorization and homepage acceptance are not established by this probe.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeLocalStorage({ emscripten: process.argv.includes('--emscripten') });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.scenarios} scenarios; ${report.operations} operations; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
