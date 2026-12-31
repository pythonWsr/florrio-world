import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';

import { addFunctionExports } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const key = 'cp6_player_id';
const driver = 'tests/client/home-account-token-ingress-probe-driver.cpp';
const sources = [
  'client/net/home_account_token_ingress.cpp', 'client/net/packet_reader.cpp',
  'client/core/local_storage.cpp',
];
const hex = value => Buffer.from(value).toString('hex');
const command = value => Buffer.concat([Buffer.from([91]), Buffer.from(value)]);

function execute(program, args, input, environment) {
  const result = spawnSync(program, args, { cwd: root, input, env: environment,
    encoding: 'utf8', maxBuffer: 16 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

export function homeAccountTokenIngressCases() {
  const patterns = [
    { name: 'missing-body', body: '' },
    { name: 'empty-string', body: '\0' },
    { name: 'unterminated', body: 'new-account' },
    { name: 'terminated', body: 'new-account\0' },
    { name: 'nul-preserves-tail', body: 'new\0tail' },
    { name: 'two-records', body: 'first\0[second\0', calls: 2 },
    { name: 'unseparated-record-is-string', body: 'first[second\0' },
    { name: 'long-unterminated', body: 'x'.repeat(257) },
    { name: 'unicode-terminated', body: '花瓣\0' },
  ];
  const cases = [];
  for (const pattern of patterns) {
    for (const skip of [false, true]) {
      for (const bit of [0, 7]) {
        const prefix = Buffer.from(bit ? [11, 22, 255] : [11, 22]);
        cases.push({
          name: `${pattern.name}-skip${Number(skip)}-bit${bit}`,
          available: true, initial: 'old-account', prime: true,
          actions: [{ payload: Buffer.concat([prefix, command(pattern.body)]).toString('hex'),
            cursor: 2, bit, skip, calls: pattern.calls ?? 1, failure: 0 }],
        });
      }
    }
  }
  for (const failure of [0, 1, 2]) {
    for (const skip of [false, true]) {
      for (const prime of [false, true]) {
        cases.push({
          name: `failure${failure}-skip${Number(skip)}-prime${Number(prime)}`,
          available: true, initial: 'old-account', prime,
          actions: [
            { payload: command('new-account').toString('hex'), cursor: 0, bit: 0,
              skip, calls: 1, failure },
            { payload: command('new-account\0').toString('hex'), cursor: 0, bit: 0,
              skip: false, calls: 1, failure: 0 },
          ],
        });
      }
    }
  }
  for (const initial of [null, '', 'same']) {
    for (const available of [false, true]) {
      cases.push({
        name: `availability${Number(available)}-initial${initial ?? 'absent'}`,
        available, initial, prime: true,
        actions: [
          { payload: command('same\0').toString('hex'), cursor: 0, bit: 0,
            skip: false, calls: 1, failure: 0 },
          { payload: command('same').toString('hex'), cursor: 0, bit: 0,
            skip: false, calls: 1, failure: 0 },
        ],
      });
    }
  }
  return cases;
}

async function original(module, scenario) {
  let exports, reader = 0, failure = 0;
  let browser = scenario.initial === null ? null : Buffer.from(scenario.initial);
  const events = [];
  const bytes = () => new Uint8Array(exports.Nf.buffer);
  const view = () => new DataView(exports.Nf.buffer);
  const get = at => view().getUint32(at, true);
  const put = (at, value) => view().setUint32(at, value, true);
  const allocate = size => {
    const at = exports.Qf(Math.max(size, 16));
    assert(at > 0 && at + size <= bytes().length);
    bytes().fill(0, at, at + Math.max(size, 16));
    return at;
  };
  const own = value => {
    const data = Buffer.concat([Buffer.from(value), Buffer.from([0])]);
    const at = allocate(data.length);
    bytes().set(data, at);
    return at;
  };
  const cstring = at => {
    const end = bytes().indexOf(0, at);
    assert(end >= at);
    return Buffer.from(bytes().subarray(at, end));
  };
  const event = (kind, fault = 0) => {
    events.push(`${kind}:${reader ? get(reader + 8) : 0}:${reader ? get(reader + 12) : 0}`);
    if (fault && failure === fault) throw Error('declared-storage-failure');
  };
  const imports = {};
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      if (entry.module === 'a' && entry.name === 'Ka') {
        bytes().copyWithin(args[0], args[1], args[1] + args[2]);
        return;
      }
      if (entry.module === 'a' && entry.name === 'a') {
        const [selector, , descriptor] = args;
        if (selector === 4632807) {
          event('available', 1);
          return Number(!scenario.available);
        }
        assert.equal(cstring(get(descriptor)).toString(), key);
        if (selector === 4625006) {
          event('read');
          return browser?.length ? own(browser) : 0;
        }
        if (selector === 4624894) {
          const value = cstring(get(descriptor + 4));
          event(`write:${hex(value)}`, 2);
          browser = value;
          return 0;
        }
      }
      throw Error(`Undeclared original token ingress import ${entry.module}.${entry.name}`);
    };
  }
  ({ exports } = await WebAssembly.instantiate(module, imports));
  const keyAt = own(key), output = allocate(16);
  const read = () => {
    bytes().fill(0, output, output + 16);
    exports.observe_read(output, keyAt);
    if (!bytes()[output + 12]) return null;
    const long = (bytes()[output + 11] & 128) !== 0;
    const begin = long ? get(output) : output;
    const length = long ? get(output + 4) : bytes()[output + 11];
    const value = hex(bytes().subarray(begin, begin + length));
    if (long) exports.Pf(begin);
    return value;
  };
  if (scenario.prime) read();
  const dispatches = [];
  for (const action of scenario.actions) {
    const payload = Buffer.from(action.payload, 'hex'), at = allocate(payload.length);
    bytes().set(payload, at);
    reader = allocate(16);
    put(reader, at);
    put(reader + 4, payload.length);
    put(reader + 8, action.cursor);
    put(reader + 12, action.bit);
    failure = action.failure;
    for (let count = 0; count < action.calls; ++count) {
      events.length = 0;
      let failed = false;
      try { exports.observe_ingress(0, reader, Number(action.skip)); }
      catch (error) {
        assert.equal(error.message, 'declared-storage-failure');
        failed = true;
      }
      const cursor = get(reader + 8), bit = get(reader + 12);
      assert(cursor <= payload.length);
      dispatches.push({ cursor, bit, failed, events: [...events],
        tail: hex(payload.subarray(cursor)) });
    }
    reader = 0;
  }
  failure = 0;
  events.length = 0;
  const cached = read();
  return { dispatches, cached, browser: browser === null ? null : hex(browser),
    readEvents: [...events] };
}

export async function probeHomeAccountTokenIngress({
  emscripten = false, sanitized = false,
} = {}) {
  assert(!(emscripten && sanitized));
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_ingress: 2418, observe_read: 610,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const observations = [];
  for (const scenario of homeAccountTokenIngressCases())
    observations.push({ scenario, original: await original(module, scenario) });
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-account-token-'));
  const environment = { ...process.env,
    EM_CACHE: path.join(root, 'build/client/emscripten-cache'), EM_FROZEN_CACHE: '1' };
  try {
    const compiler = emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++';
    const version = execute(compiler, ['--version'], undefined, environment);
    const toolchain = emscripten
      ? await verifyProbeSdk(compiler, version, environment) : null;
    const binary = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(compiler, ['-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-Iclient', driver, ...sources,
      ...(sanitized ? ['-g', '-fsanitize=address,undefined',
        '-fno-omit-frame-pointer'] : []),
      ...(emscripten ? ['-fexceptions', '-sENVIRONMENT=node',
        '-sSTACK_SIZE=1048576'] : []), '-o', binary], undefined, environment);
    const input = observations.map(({ scenario }) => [
      [Number(scenario.available), Number(scenario.initial !== null),
        Number(scenario.prime), scenario.actions.length,
        '+' + hex(scenario.initial ?? '')].join(' '),
      ...scenario.actions.map(action => [action.cursor, action.bit,
        Number(action.skip), action.calls, action.failure,
        '+' + action.payload].join(' ')),
    ].join('\n')).join('\n') + '\n';
    const outputs = execute(emscripten ? process.execPath : binary,
      emscripten ? [binary] : [], input, environment).trimEnd().split('\n')
      .map(line => JSON.parse(line));
    assert.equal(outputs.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = outputs[index];
      row.matches = isDeepStrictEqual(row.original, row.candidate);
      if (!row.matches) mismatches.push(row);
    }
    return { schema: 'client.home-account-token-ingress-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation, toolchain,
      runtime: emscripten ? 'emscripten-node' : sanitized ? 'native-sanitized' : 'native',
      cases: observations.length,
      dispatches: observations.reduce((total, row) => total + row.original.dispatches.length, 0),
      observations, mismatches,
      candidateSources: await Promise.all([
        'client/net/home_account_token_ingress.hpp', ...sources, driver,
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      limitations: [
        'Only appended exports execute original function2418 command91 and shared storage read.',
        'Original code and data sections remain unchanged; memory access is analysis-only.',
        'Synthetic strings, browser storage, readers and exceptions; no real credential is used.',
        'No transport codec, protection, whole startup or live authorization flow is executed.',
        'Allocation failure and malformed UTF-8 browser conversion are not established.',
      ],
      result: mismatches.length ? 'local-differential-failed' : 'local-differential-passed' };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const output = process.argv[2];
  assert(output, 'An output report path is required');
  const report = await probeHomeAccountTokenIngress({
    emscripten: process.argv.includes('--emscripten'),
    sanitized: process.argv.includes('--sanitized'),
  });
  await fs.writeFile(output, JSON.stringify(report, null, 2) + '\n');
  console.log(JSON.stringify({ output, cases: report.cases,
    dispatches: report.dispatches, mismatches: report.mismatches.length }));
  if (report.mismatches.length) process.exitCode = 1;
}
