import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { pathToFileURL } from 'node:url';
import { createOAuth2BrowserEffects } from '../../../client/host/oauth2_browser_effects.mjs';

export const root = path.resolve(import.meta.dirname, '../../..');
export const sources = [
  'tests/client/oauth2-host-val-driver.cpp',
  'client/browser/oauth2_host.cpp',
  'client/browser/local_storage_host.cpp',
  'client/core/local_storage.cpp',
  'client/core/oauth2_callback.cpp',
  'client/core/oauth2_provider.cpp',
];

export async function buildOAuth2HostFixture({ release = false } = {}) {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-oauth2-host-'));
  try {
    const output = path.join(directory, 'host.mjs');
    const result = spawnSync(process.env.EMXX ?? '/opt/homebrew/bin/em++', [
      '-std=c++20', release ? '-O3' : '-O0', '-Wall', '-Wextra', '-Werror',
      '-fno-exceptions', '-fno-rtti', '-fno-fast-math', '-ffp-contract=off',
      '-DEMSCRIPTEN_HAS_UNBOUND_TYPE_NAMES=0',
      '-Iclient', '--bind', '--no-entry', ...sources,
      '-sMODULARIZE=1', '-sEXPORT_ES6=1', '-sENVIRONMENT=node',
      '-sFILESYSTEM=0', '-sDYNAMIC_EXECUTION=0', '-sTEXTDECODER=1',
      '-sINITIAL_MEMORY=67108864', '-sSTACK_SIZE=1048576',
      '-sSTACK_OVERFLOW_CHECK=2', `-sASSERTIONS=${release ? 0 : 1}`,
      '-o', output,
    ], {
      cwd: root, encoding: 'utf8', timeout: 120000,
      env: { ...process.env,
        EM_CACHE: process.env.EM_CACHE ?? path.join(root, 'build/client/emscripten-cache'),
        EM_FROZEN_CACHE: '1' },
    });
    if (result.error) throw result.error;
    assert.equal(result.status, 0, `${result.stdout}\n${result.stderr}`);
    const { default: createRuntime } = await import(pathToFileURL(output).href);
    const runtime = await createRuntime({ printErr() {} });
    return { runtime, directory,
      async dispose() { await fs.rm(directory, { recursive: true, force: true }); } };
  } catch (error) {
    await fs.rm(directory, { recursive: true, force: true });
    throw error;
  }
}

export function oauth2Environment(input = {}) {
  let location = input.location ?? 'https://florr.io/';
  const events = [];
  const values = Object.assign(Object.create(null), input.stored);
  const environment = {
    URL, encodeURIComponent,
    document: { title: 'OAuth fixture' },
    console: { error(error) {
      events.push(['error', error.name, error.message]);
    } },
    history: { replaceState(state, title, url) {
      events.push(['history', state, title, url.href]);
      if (input.historyFailure) throw new Error('fixture history failure');
      location = url.href;
    } },
    get localStorage() {
      events.push(['storage']);
      if (input.storageUnavailable) throw new Error('fixture storage unavailable');
      return values;
    },
  };
  Object.defineProperty(environment, 'location', {
    get() { return location; },
    set(value) {
      events.push(['navigate', value]);
      if (input.navigationFailure) throw new Error('fixture navigation failure');
      location = value;
    },
  });
  return { environment, events, values, location: () => location };
}

export function oauth2HostFixture(runtime, input = {}) {
  const state = oauth2Environment(input);
  const { environment, events } = state;
  const effects = createOAuth2BrowserEffects({ environment });
  const app = new runtime.OAuth2HostDriver();
  assert.equal(app.setStorageHost(
    () => {
      try { environment.localStorage; return true; } catch { return false; }
    },
    key => {
      const value = environment.localStorage[key] || null;
      events.push(['read', key]);
      return value;
    },
    (key, value) => {
      environment.localStorage[key] = value;
      events.push(['write', key, value]);
    },
    key => {
      delete environment.localStorage[key];
      events.push(['remove', key]);
    }), true);
  const host = {
    read(key) { events.push(['query', key]); return effects.readQuery(key); },
    contains(url) { events.push(['contains', url]); return effects.containsCallbackQuery(url); },
    remove() { events.push(['cleanup']); effects.removeCallbackQuery(); },
    encode(value) { events.push(['encode', value]); return effects.encodeComponent(value); },
    navigate: effects.navigate,
  };
  const bind = (overrides = {}) => {
    const selected = { ...host, ...overrides };
    return app.setHost(selected.read, selected.contains, selected.remove,
      selected.encode, selected.navigate);
  };
  assert.equal(bind(), true);
  return { ...state, app, host, bind,
    dispose() { app.clear(); app.delete(); } };
}
