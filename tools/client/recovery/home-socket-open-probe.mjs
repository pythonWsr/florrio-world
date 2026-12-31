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
const driver = 'tests/client/home-socket-open-probe-driver.cpp';
const sources = [
  'client/net/home_socket_open.cpp', 'client/net/home_session.cpp',
  'client/net/packet_writer.cpp', 'client/core/local_storage.cpp',
];
const hex = value => Buffer.from(value).toString('hex');

function execute(command, args, input, env) {
  const result = spawnSync(command, args, {
    cwd: root, input, env, encoding: 'utf8', maxBuffer: 32 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

export function homeSocketOpenCases() {
  const scenarios = [];
  for (const phase of [0, 1, 2])
    for (const connection of ['', 'resume', '\0tail', 'r'.repeat(128)])
      for (const stored of [null, '', 'account', '\0tail', 'a'.repeat(128)])
        for (const available of [false, true])
          for (const socket of [false, true])
            for (const consumer of [false, true])
              scenarios.push({ phase, connection, stored, available, socket,
                consumer, failure: 0 });
  for (const failure of [1, 2, 3, 4]) {
    for (const connection of ['', 'resume'])
      scenarios.push({ phase: 1, connection, stored: 'account', available: true,
        socket: true, consumer: true, failure });
  }
  return scenarios;
}

async function original(module, callbackModule, scenario) {
  let exports, owner;
  const events = [];
  const bytes = () => new Uint8Array(exports.Nf.buffer);
  const view = () => new DataView(exports.Nf.buffer);
  const get = at => view().getUint32(at, true);
  const set = (at, value) => view().setUint32(at, value, true);
  const allocate = size => {
    const at = exports.Qf(Math.max(size, 16));
    assert(at > 0);
    bytes().fill(0, at, at + Math.max(size, 16));
    return at;
  };
  const cstring = at => {
    const end = bytes().indexOf(0, at);
    assert(end >= at);
    return Buffer.from(bytes().subarray(at, end)).toString('utf8');
  };
  const text = value => {
    const encoded = Buffer.from(value + '\0'), at = allocate(encoded.length);
    bytes().set(encoded, at);
    return at;
  };
  const event = (kind, fault = 0) => {
    events.push(`${kind}:${get(owner + 104)}`);
    if (fault && scenario.failure === fault) throw new Error('declared-failure');
  };
  const imports = {};
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      if (entry.module === 'a' && entry.name === 'Ka') {
        bytes().copyWithin(args[0], args[1], args[1] + args[2]);
        return args[0];
      }
      if (entry.module === 'a' && entry.name === 'a') {
        const [selector, , descriptor] = args;
        if (selector === 4632807) {
          event('available', 1);
          return Number(!scenario.available);
        }
        if (selector === 4625006) {
          assert.equal(cstring(get(descriptor)), 'cp6_player_id');
          event('read', 2);
          return scenario.stored ? text(scenario.stored) : 0;
        }
        if (selector === 4613491) {
          if (scenario.socket) event('ready', 3);
          return 0;
        }
      }
      throw new Error(`Undeclared original open import ${entry.module}.${entry.name}: ${args}`);
    };
  }
  ({ exports } = await WebAssembly.instantiate(module, imports));
  const callbacks = await WebAssembly.instantiate(callbackModule, {
    observe: {
      build(actualOwner, output, opcode) {
        assert.equal(actualOwner, owner);
        assert.equal(opcode, scenario.connection.length ? 49 : 48);
        set(output + 4, 1);
        set(output + 8, 0);
        set(output + 12, 0);
        const buffer = allocate(64);
        set(output + 8, 64);
        set(output + 12, buffer);
        bytes()[buffer] = opcode;
      },
      opened(actualConsumer) {
        assert.equal(actualConsumer, get(owner + 24));
        event('notify', 4);
      },
    },
  });
  assert.equal(exports.yg.get(0), null);
  exports.yg.set(0, callbacks.exports.build);
  // A fresh fixture installs an observer into a slot used only by its synthetic
  // consumer; original function and data bytes are not changed.
  exports.yg.set(exports.yg.length - 1, callbacks.exports.opened);
  const vtable = allocate(32), callback = allocate(8);
  owner = allocate(240);
  set(vtable + 28, 0);
  set(owner, vtable);
  set(owner + 104, scenario.phase);
  set(callback + 4, owner);
  const token = allocate(scenario.connection.length + 1);
  bytes().set(Buffer.from(scenario.connection + '\0'), token);
  exports.observe_assign(owner + 108, token, Buffer.byteLength(scenario.connection));
  if (scenario.socket) bytes()[owner + 232] = 1;
  if (scenario.consumer) {
    const consumer = allocate(8), consumerVtable = allocate(28);
    set(consumerVtable + 24, exports.yg.length - 1);
    set(consumer, consumerVtable);
    set(owner + 24, consumer);
  }
  let threw = false;
  try { exports.observe_open(callback); }
  catch (error) {
    assert.equal(error.message, 'declared-failure');
    threw = true;
  }
  return { phase: get(owner + 104), threw, events };
}

export async function probeHomeSocketOpen({ emscripten = false,
  sanitized = false } = {}) {
  assert(!(emscripten && sanitized));
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, { observe_open: 4027,
    observe_assign: 415 });
  const module = await WebAssembly.compile(patched.bytes);
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-home-socket-open-'));
  const env = { ...process.env,
    EM_CACHE: path.join(root, 'build/client/emscripten-cache'),
    EM_FROZEN_CACHE: '1' };
  try {
    const callbackPath = path.join(temporary, 'callback.wasm');
    execute('wat2wasm', ['tests/client/home-socket-open-callback.wat',
      '-o', callbackPath], undefined, env);
    const callbackModule = await WebAssembly.compile(await fs.readFile(callbackPath));
    const observations = [];
    for (const scenario of homeSocketOpenCases()) {
      observations.push({ scenario,
        original: await original(module, callbackModule, scenario) });
    }
    const compiler = emscripten ? process.env.EMXX ?? 'em++'
                               : process.env.CXX ?? 'c++';
    const version = execute(compiler, ['--version'], undefined, env);
    const toolchain = emscripten
      ? await verifyProbeSdk(compiler, version, env) : null;
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(compiler, ['-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-Iclient', driver, ...sources,
      ...(sanitized ? ['-g', '-fsanitize=address,undefined',
        '-fno-omit-frame-pointer'] : []),
      ...(emscripten ? ['-fexceptions', '-sENVIRONMENT=node',
        '-sSTACK_SIZE=1048576'] : []), '-o', executable], undefined, env);
    const input = observations.map(({ scenario: row }) => [
      row.phase, Number(row.available), Number(row.stored !== null),
      Number(row.socket), Number(row.consumer), row.failure,
      '+' + hex(row.connection), '+' + hex(row.stored ?? ''),
    ].join(' ')).join('\n') + '\n';
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], input, env).trimEnd().split('\n')
      .map(line => JSON.parse(line));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = output[index];
      const candidate = { ...row.candidate };
      delete candidate.packet;
      row.matches = isDeepStrictEqual(row.original, candidate);
      if (!row.matches) mismatches.push(row);
    }
    return { schema: 'client.home-socket-open-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation, toolchain,
      runtime: emscripten ? 'emscripten-node' : sanitized ? 'native-sanitized' : 'native',
      scenarios: observations.length, observations, mismatches,
      candidateSources: await Promise.all([
        'client/net/home_socket_open.hpp', ...sources, driver,
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      limitations: [
        'Appended exports execute original whole function4027 with unchanged code/data.',
        'Fixture vtables, memory observations and callbacks exist only in original analysis.',
        'Ready is always false or throws, so no encoding/protection path executes.',
        'This compares storage, readiness, transition and notification order, not network acceptance.',
        'Candidate bytes are checked by core tests; original packet bytes are not compared here.',
        'Stored credentials are synthetic and are not verified or used as live authorization.',
      ],
      result: mismatches.length ? 'mismatched' : 'local-differential-passed' };
  } finally { await fs.rm(temporary, { recursive: true, force: true }); }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeHomeSocketOpen({
    emscripten: process.argv.includes('--emscripten'),
    sanitized: process.argv.includes('--sanitized'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n',
    { flag: 'wx' });
  console.log(`${report.scenarios} scenarios; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
