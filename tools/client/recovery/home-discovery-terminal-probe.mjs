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

function execute(command, args, input) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
    maxBuffer: 16 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

async function observeOriginal(module, callbackModule, scenario) {
  let e, completed = false, result = null;
  const events = [];
  const logs = [];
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
  const text = at => {
    const long = view().getInt8(at + 11) < 0;
    const begin = long ? get(at) : at;
    const length = long ? get(at + 4) : bytes()[at + 11];
    return Buffer.from(bytes().subarray(begin, begin + length)).toString('utf8');
  };
  const assign = (at, value) => {
    const encoded = Buffer.from(`${value}\0`);
    const source = allocate(encoded.length);
    bytes().set(encoded, source);
    e.observe_string(at, source);
    e.Pf(source);
  };
  const imports = {};
  for (const entry of WebAssembly.Module.imports(module)) {
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      if (entry.module === 'a' && entry.name === 'Ka') {
        bytes().copyWithin(args[0], args[1], args[1] + args[2]);
        return;
      }
      if (entry.module === 'a' && entry.name === 'La') {
        const [fd, vectors, count, written] = args;
        assert([1, 2].includes(fd), 'Only original stdout/stderr are supported');
        let length = 0;
        for (let index = 0; index < count; ++index) {
          const begin = get(vectors + index * 8);
          const size = get(vectors + index * 8 + 4);
          logs.push(Buffer.from(bytes().subarray(begin, begin + size)).toString('utf8'));
          length += size;
        }
        set(written, length);
        return 0;
      }
      if (entry.module === 'a' && entry.name === 'a') {
        if (args[0] === 4613535) {
          const descriptor = args[2], begin = get(descriptor + 4);
          events.push(['send', get(descriptor),
            Buffer.from(bytes().subarray(begin, begin + get(descriptor + 8)))
              .toString('hex')]);
          return 1;
        }
        if (args[0] === 4613265) {
          events.push(['close', get(args[2])]);
          return 0;
        }
      }
      throw new Error(`Undeclared original terminal import ${entry.module}.${entry.name}: ${args}`);
    };
  }
  ({ exports: e } = await WebAssembly.instantiate(module, imports));
  const callbacks = await WebAssembly.instantiate(callbackModule, {
    observe: { complete(_holder, reference) {
      assert.equal(completed, false, 'Duplicate original terminal callback');
      completed = true;
      const vector = get(reference);
      if (vector) {
        result = Array.from({ length: get(vector) }, (_, index) =>
          text(get(vector + 8) + index * 48 + 36));
      }
      events.push(['complete', result?.[0] ?? null]);
    } },
  });
  assert.equal(e.yg.get(0), null);
  e.yg.set(0, callbacks.exports.complete);
  let noop;
  for (let index = 1; index < e.yg.length; ++index) {
    if (e.yg.get(index) === e.observe_noop) { noop = index; break; }
  }
  assert.notEqual(noop, undefined, 'Missing source-bound no-op destructor');
  const vtable = allocate(28), holder = allocate(32), pool = allocate(40);
  set(vtable + 20, noop);
  set(vtable + 24, 0);
  set(holder, vtable);
  set(pool + 16, holder);
  const rows = allocate(scenario.count * 4);
  set(pool + 24, scenario.count);
  set(pool + 28, scenario.count);
  set(pool + 32, rows);
  const probes = [];
  for (let index = 0; index < scenario.count; ++index) {
    const probe = allocate(64), socket = allocate(104), callback = allocate(8);
    set(probe, pool);
    set(probe + 4, scenario.counts[index]);
    for (const [field, value] of [
      [12, `probe${index}`], [24, '127.0.0.1'], [36, '::1'], [48, `r${index}`],
    ]) assign(probe + field, value);
    set(probe + 60, socket);
    set(socket, index);
    set(callback + 4, probe);
    set(rows + index * 4, probe);
    probes.push(callback);
  }
  const states = [];
  if (scenario.mode === 'win') {
    const payload = allocate(4), payloadRef = allocate(4), lengthRef = allocate(4);
    bytes().set([0, 255, 1, 2], payload);
    set(payloadRef, payload);
    set(lengthRef, 4);
    e.observe_message(probes[scenario.winner], payloadRef, lengthRef);
  } else {
    for (const index of scenario.order) {
      e.observe_close(probes[index]);
      states.push({ complete: completed,
        live: completed ? [] : Array.from({ length: get(pool + 24) }, (_, offset) =>
          Number(text(get(get(pool + 32) + offset * 4) + 48).slice(1))) });
    }
  }
  assert(completed);
  return { selected: result?.[0] ?? null, ordered: result, events, states, logs };
}

export async function probeHomeDiscoveryTerminal({
  emscripten = false, sanitized = false,
} = {}) {
  assert(!(emscripten && sanitized));
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  const js = await fs.readFile(path.join(root, 'reference/52618cae/client.js'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_message: 3427, observe_close: 3430,
    observe_string: 580, observe_noop: 448,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-discovery-terminal-'));
  try {
    const callbackPath = path.join(temporary, 'callback.wasm');
    execute('wat2wasm', ['tests/client/home-discovery-terminal-callback.wat',
      '-o', callbackPath]);
    const callbackModule = await WebAssembly.compile(await fs.readFile(callbackPath));
    const observations = [];
    for (const count of [1, 2, 3, 5, 8, 16, 24, 32, 64, 127]) {
      for (const winner of new Set([0, Math.floor(count / 2), count - 1])) {
        const counts = Array.from({ length: count }, (_, index) =>
          index === winner ? 9 : index * 7 % 9);
        const scenario = { mode: 'win', count, winner, counts };
        observations.push({ scenario,
          original: await observeOriginal(module, callbackModule, scenario) });
      }
    }
    for (const count of [1, 2, 3, 5, 8, 16]) {
      for (const reverse of [false, true]) {
        const order = Array.from({ length: count }, (_, index) =>
          reverse ? count - 1 - index : index);
        const scenario = { mode: 'close', count, order,
          counts: Array.from({ length: count }, (_, index) => index % 9) };
        observations.push({ scenario,
          original: await observeOriginal(module, callbackModule, scenario) });
      }
    }
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', sanitized ? '-O1' : '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-exceptions', '-fno-rtti', '-Iclient',
      ...(sanitized ? ['-g', '-fsanitize=address,undefined',
        '-fno-omit-frame-pointer'] : []),
      'tests/client/home-discovery-terminal-probe-driver.cpp',
      'client/net/home_discovery.cpp',
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const input = observations.map(({ scenario }) => [
      scenario.mode === 'win' ? 'W' : 'C', scenario.count, scenario.winner ?? 0,
      ...scenario.counts, ...scenario.order ?? [],
    ].join(' ')).join('\n') + '\n';
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], input).trimEnd().split('\n')
      .map(line => JSON.parse(line));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    const orderingMismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = output[index];
      const { logs: _logs, ...expected } = row.original;
      row.matches = row.scenario.mode === 'close'
        ? isDeepStrictEqual(expected, row.candidate)
        : row.original.selected === row.candidate.selected;
      if (!row.matches) mismatches.push(row);
      if (row.scenario.mode === 'win' && !isDeepStrictEqual(expected, row.candidate))
        orderingMismatches.push(row);
    }
    return { schema: 'client.home-discovery-terminal-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation, scenarios: observations.length,
      runtime: emscripten ? 'emscripten-node' : sanitized ? 'native-sanitized' : 'native',
      observations, mismatches, orderingMismatches,
      candidateSources: await Promise.all([
        'client/net/home_discovery.hpp', 'client/net/home_discovery.cpp',
        'tests/client/home-discovery-terminal-probe-driver.cpp',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      limitations: [
        'Original message, close, completion, sorting and socket destruction functions execute unchanged.',
        'Only exports are appended; the original null table slot receives a separate typed Wasm callback.',
        'Synthetic pool, probe and callback objects are analysis fixtures, not candidate memory layouts.',
        'The terminal callback copies descriptor order; its holder destructor deliberately uses original no-op448.',
        'Browser close/send effects are captured at their source-bound selectors, not executed on real sockets.',
        'Candidate selection and close/removal states are compared, not successful-terminal socket cleanup order.',
        'Win-case events/ordered in the driver are an explicit std::sort library-selection experiment, not client behavior.',
        'The current SDK std::sort tie ordering differs from the original; that experiment is not linked into the client.',
        'The JS host needs separate immediate-close and event-order tests.',
        'Catalog parsing/order, original request callback ownership and natural homepage equivalence remain unaccepted.',
      ] };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeHomeDiscoveryTerminal({
    emscripten: process.argv.includes('--emscripten'),
    sanitized: process.argv.includes('--sanitized'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n',
    { flag: 'wx' });
  console.log(`${report.scenarios} selection/close scenarios; ${report.mismatches.length} mismatches; ${report.orderingMismatches.length} rejected sort-experiment orderings`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
