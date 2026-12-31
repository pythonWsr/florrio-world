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
const discordCallback = 'https://florr.io/?oauth2=discord';
const appleCallback = 'https://florr.io/?oauth2=appleid';
const sources = ['client/core/oauth2_callback.cpp', 'client/core/oauth2_provider.cpp'];
const prefix = value => value === null ? null : value.split('\0')[0];
const hex = value => value === null ? null : Buffer.from(value).toString('hex');
const encoded = value => value === null ? '-' : `+${hex(value)}`;

function execute(command, args, input) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
    maxBuffer: 16 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

export async function probeOAuth2Callback({ emscripten = false } = {}) {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_callback: 2250, observe_provider: 1273, observe_assign: 415,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const fixtures = [];
  for (const stored of [null, '', 'fixture-state']) {
    for (const state of [null, '', 'fixture-state', 'other-state']) {
      for (const code of [null, '', 'code', 'longer-fixture-code']) {
        for (const contains of [false, true])
          fixtures.push({ stored, state, code, contains });
      }
    }
  }
  fixtures.push(
    { stored: 'fixture-state', state: 'fixture-state\0tail', code: 'code\0tail', contains: true },
    { stored: 'fixture-state\0tail', state: 'fixture-state', code: 'code', contains: true },
    { stored: '\u72b6\u6001', state: '\u72b6\u6001',
      code: '\u7b26\u53f7-code', contains: true },
    { stored: 'fixture-state', state: 'fixture-state', code: 'x'.repeat(4096), contains: true },
  );
  const cases = fixtures.map(input => ({
    ...input, callbackUrl: discordCallback, alternateCallback: '',
  }));
  for (const code of [null, '', 'fixture-code']) {
    for (const contains of [false, true]) cases.push({
      stored: 'fixture-state', state: 'fixture-state', code, contains,
      callbackUrl: appleCallback,
      alternateCallback: 'https://oauth2.florr.io/callback?oauth2=appleid',
    });
  }
  const observations = [];
  for (const input of cases) {
    const callbackUrl = input.callbackUrl;
    let e;
    const calls = [];
    const bytes = () => new Uint8Array(e.Nf.buffer);
    const view = () => new DataView(e.Nf.buffer);
    const get = at => view().getUint32(at, true);
    const alloc = size => {
      const at = e.Qf(size);
      assert(at > 0);
      bytes().fill(0, at, at + size);
      return at;
    };
    const cstring = at => {
      let end = at;
      while (bytes()[end]) ++end;
      return Buffer.from(bytes().subarray(at, end)).toString('utf8');
    };
    const allocateString = value => {
      if (value === null) return 0;
      const data = Buffer.from(`${value}\0`);
      const at = alloc(data.length);
      bytes().set(data, at);
      return at;
    };
    const readOptional = at => {
      if (!bytes()[at + 12]) return null;
      const allocated = bytes()[at + 11] & 128;
      const begin = allocated ? get(at) : at;
      const length = allocated ? get(at + 4) : bytes()[at + 11];
      return Buffer.from(bytes().subarray(begin, begin + length)).toString('hex');
    };
    const imports = {};
    for (const entry of WebAssembly.Module.imports(module)) {
      imports[entry.module] ??= {};
      imports[entry.module][entry.name] = (...args) => {
        if (entry.module === 'a' && entry.name === 'Ka') {
          bytes().copyWithin(args[0], args[1], args[1] + args[2]);
          return 0;
        }
        if (entry.module === 'a' && entry.name === 'a') {
          if (args[0] === 4632807) return 0;
          if (args[0] === 4625006) {
            assert.equal(cstring(get(args[2])), 'cp6_oauth2_state');
            calls.push('stored-state');
            return allocateString(input.stored || null);
          }
          if (args[0] === 4625461) {
            calls.push('query-state');
            return allocateString(input.state);
          }
          if (args[0] === 4625543) {
            calls.push('query-code');
            return allocateString(input.code);
          }
          if (args[0] === 4625624) {
            assert.equal(cstring(get(args[2])), callbackUrl);
            calls.push('callback-query');
            return Number(input.contains);
          }
        }
        throw new Error(`Undeclared original import ${entry.module}.${entry.name}`);
      };
    }
    ({ exports: e } = await WebAssembly.instantiate(module, imports));
    const provider = alloc(112), output = alloc(16);
    const url = allocateString(callbackUrl);
    e.observe_provider(provider, 0, 0, 0, 0, 0, 0, url,
      Buffer.byteLength(callbackUrl), 0, 0);
    e.observe_assign(provider + 52, allocateString(input.alternateCallback),
      Buffer.byteLength(input.alternateCallback));
    e.observe_callback(output, provider);
    const first = readOptional(output);
    e.observe_callback(output, provider);
    const second = readOptional(output);
    observations.push({
      input,
      effective: { stored: prefix(input.stored || null),
        state: prefix(input.state), code: prefix(input.code),
        contains: input.contains, callbackUrl },
      expected: { first, second, calls },
    });
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-oauth2-callback-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-exceptions', '-fno-rtti', '-Iclient',
      'tests/client/oauth2-callback-probe-driver.cpp', ...sources,
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [],
      observations.map(({ effective: row }) =>
        [encoded(row.stored), encoded(row.state), encoded(row.code),
          Number(row.contains), encoded(row.callbackUrl)]
          .join(' ')).join('\n') + '\n')
      .trimEnd().split('\n').map(line => JSON.parse(line));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, item] of observations.entries()) {
      item.candidate = output[index];
      item.matches = isDeepStrictEqual(item.expected, item.candidate);
      if (!item.matches) mismatches.push(item);
    }
    return { schema: 'client.oauth2-callback-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : 'native',
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all(sources.map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Only provider callback validation and cached result/call ordering are compared.',
        'Storage availability is fixed; the current URL and query-containment boolean are synthetic browser effects.',
        'Original provider construction and callback functions execute unchanged, outside natural startup.',
        'The storage cache, startup consumption, redirect construction, identity packets and full Account page are not differentially accepted.',
        'No real credential, external request, state producer or integrity algorithm is exercised.',
      ] };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeOAuth2Callback({
    emscripten: process.argv.includes('--emscripten'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
