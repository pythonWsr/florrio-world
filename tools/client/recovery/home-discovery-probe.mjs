import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import vm from 'node:vm';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { parse } from 'acorn';
import { addFunctionExports } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = ['client/net/home_discovery.cpp'];
const hex = value => Buffer.from(value).toString('hex');

function sendSelector(source) {
  const pending = [parse(source, { ecmaVersion: 'latest' })];
  let selected;
  while (pending.length) {
    const node = pending.pop();
    if (!node || typeof node !== 'object') continue;
    if (node.type === 'Property' && node.key.value === 4613535) {
      assert.equal(selected, undefined, 'Duplicate original send selector');
      selected = source.slice(node.value.start, node.value.end);
    }
    for (const value of Object.values(node)) {
      if (Array.isArray(value)) pending.push(...value);
      else if (value && typeof value === 'object') pending.push(value);
    }
  }
  assert.equal(typeof selected, 'string', 'Missing original send selector');
  return selected;
}

function execute(command, args, input) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
    maxBuffer: 16 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

async function original(module, selector, input) {
  let e, send;
  const events = [];
  const bytes = () => new Uint8Array(e.Nf.buffer);
  const view = () => new DataView(e.Nf.buffer);
  const get = at => view().getUint32(at, true);
  const set = (at, value) => view().setUint32(at, value, true);
  const allocate = size => {
    const at = e.Qf(Math.max(size, 16));
    assert(at > 0);
    bytes().fill(0, at, at + Math.max(size, 16));
    return at;
  };
  const imports = {};
  for (const entry of WebAssembly.Module.imports(module)) {
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      if (entry.module === 'a' && entry.name === 'Ka') {
        bytes().copyWithin(args[0], args[1], args[1] + args[2]);
        return;
      }
      if (entry.module === 'a' && entry.name === 'a' &&
          args[0] === 4613535) {
        const descriptor = args[2];
        const socket = get(descriptor), begin = get(descriptor + 4);
        const length = get(descriptor + 8);
        events.push(['attempt', hex(bytes().subarray(begin, begin + length))]);
        const result = send(socket, begin, length);
        events.push(['result', String(result)]);
        return result;
      }
      throw new Error(`Undeclared original import ${entry.module}.${entry.name}: ${args}`);
    };
  }
  ({ exports: e } = await WebAssembly.instantiate(module, imports));
  const socket = {
    readyState: input.readyState,
    send(payload) {
      events.push(['send', hex(payload)]);
      if (input.throws) throw new Error('declared-send-failure');
    },
  };
  send = vm.runInNewContext(`(${selector})`, { pa: [socket], X: bytes() });
  const owner = allocate(64), callback = allocate(8), browserSocket = allocate(104);
  set(callback + 4, owner);
  set(owner + 60, browserSocket);
  set(browserSocket, 0);
  const payloadAt = allocate(Math.max(input.payload.length, 1));
  const payloadRef = allocate(4), lengthRef = allocate(4);
  set(payloadRef, payloadAt);
  set(lengthRef, 1);
  bytes()[payloadAt] = 0;
  for (let index = 0; index < input.previous; ++index)
    e.observe_message(callback, payloadRef, lengthRef);
  events.length = 0;
  e.observe_open(callback);
  bytes().set(input.payload, payloadAt);
  set(lengthRef, input.payload.length);
  e.observe_message(callback, payloadRef, lengthRef);
  return { received: get(owner + 4), events };
}

async function sorting(module) {
  let e;
  const bytes = () => new Uint8Array(e.Nf.buffer);
  const view = () => new DataView(e.Nf.buffer);
  const get = at => view().getUint32(at, true);
  const set = (at, value) => view().setUint32(at, value, true);
  const imports = {};
  for (const entry of WebAssembly.Module.imports(module)) {
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      if (entry.module === 'a' && entry.name === 'Ka') {
        bytes().copyWithin(args[0], args[1], args[1] + args[2]);
        return;
      }
      throw new Error(`Undeclared original sorting import ${entry.module}.${entry.name}: ${args}`);
    };
  }
  ({ exports: e } = await WebAssembly.instantiate(module, imports));
  const observations = [];
  for (const size of [0, 1, 2, 3, 4, 5, 7, 8, 16, 32, 64, 127]) {
    const counts = Array.from({ length: size }, (_, index) =>
      (Math.imul(index + 3, 37) % 11) - (index % 13 === 0 ? 20 : 0));
    const pointers = counts.map(count => {
      const at = e.Qf(64);
      bytes().fill(0, at, at + 64);
      set(at + 4, count);
      return at;
    });
    const array = e.Qf(Math.max(size * 4, 16));
    pointers.forEach((pointer, index) => set(array + index * 4, pointer));
    e.observe_sort(array, array + size * 4, 32);
    const sorted = Array.from({ length: size }, (_, index) =>
      view().getInt32(get(array + index * 4) + 4, true));
    assert.deepEqual(sorted, [...counts].sort((left, right) => right - left));
    observations.push({ input: counts, descending: sorted });
  }
  return observations;
}

export async function probeHomeDiscovery({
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
    observe_open: 3424, observe_message: 3427, observe_sort: 1411,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const selector = sendSelector(js.toString('utf8'));
  const payloads = [[], [1], [1, 0], [0], [0, 255], [0, 1, 2, 3],
    Array.from({ length: 257 }, (_, index) => index ? index & 255 : 0)];
  const observations = [];
  for (let previous = 0; previous < 9; ++previous) {
    for (const payload of payloads) {
      for (const [readyState, throws] of [[0, false], [1, false],
        [2, false], [3, false], [1, true]]) {
        const input = { previous, readyState, throws, payload };
        observations.push({ input,
          expected: await original(module, selector, input) });
      }
    }
  }
  const sortObservations = await sorting(module);
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-home-discovery-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', sanitized ? '-O1' : '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-exceptions', '-fno-rtti', '-Iclient',
      ...(sanitized ? ['-g', '-fsanitize=address,undefined',
        '-fno-omit-frame-pointer'] : []),
      'tests/client/home-discovery-probe-driver.cpp', ...sources,
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const input = observations.map(({ input: row }) =>
      `${row.previous} ${row.readyState} ${Number(row.throws)} +${hex(row.payload)}`
    ).join('\n') + '\n';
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
      schema: 'client.home-discovery-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : sanitized ? 'native-sanitized' : 'native',
      sendSelectorSha256: sha256(selector),
      scenarios: observations.length, observations, sortObservations, mismatches,
      candidateSources: await Promise.all([
        'client/net/home_discovery.hpp', ...sources,
        'tests/client/home-discovery-probe-driver.cpp',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Only appended exports invoke unchanged original functions3424,3427 and1411; original code/data sections remain unchanged.',
        'Synthetic probe owners and socket handles exist only in the original-analysis fixture, not recovered production code.',
        'Open and the first nine accepted messages compare exact counters and effects through the source-bound send selector.',
        'The tenth-message pool completion, close/destruction callbacks and whole discovery startup are not dynamically compared.',
        'Sort observations execute the original sort and check descending signed counters; they do not claim a candidate sort implementation.',
        'JSON flat-hash iteration order, catalog parsing, network scheduling, Realm policy and natural browser/server acceptance remain separate.',
        'No account data, cryptographic or integrity-protection routine is invoked.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeHomeDiscovery({
    emscripten: process.argv.includes('--emscripten'),
    sanitized: process.argv.includes('--sanitized'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n',
    { flag: 'wx' });
  console.log(`${report.scenarios} scenarios; ${report.sortObservations.length} original sort cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
