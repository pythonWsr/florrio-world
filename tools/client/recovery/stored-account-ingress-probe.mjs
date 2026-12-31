import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { addFunctionExports } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = ['client/core/stored_account.cpp',
  'client/core/local_storage.cpp', 'client/net/stored_account_ingress.cpp',
  'client/net/packet_reader.cpp'];
const candidateFiles = ['client/core/stored_account.hpp',
  'client/net/stored_account_ingress.hpp',
  'tests/client/stored-account-ingress-probe-driver.cpp', ...sources];
const cstringBytes = value => Buffer.concat([Buffer.from(value), Buffer.from([0])]);

export function storedAccountIngressFixtures() {
  return [
    {}, { old: true }, { fail: true }, { fail: true, old: true },
    { mode: 2 }, { initialized: false },
    { initialized: false, skip: true }, { skip: true },
    { skip: true, old: true },
    { provider: 'fixture-provider', skip: true },
    { provider: 'fixture-provider', skip: true, old: true },
    { skip: true, truncate: 1 }, { skip: true, truncate: 6 },
    { truncate: 9 }, { truncate: 15 },
    { truncate: 41, scalar: '4031400504030201' },
    { scalar: '1' }, { scalar: '7ff0000000000000' },
    { scalar: '8000000000000000' }, { scalar: '7ff8000000001234' },
    { scalar: 'c031400000000000' }, { scalar: '0010000000000000' },
  ].map((overrides, index) => {
    const input = { name: `ingress-${index}`, provider: 'passkey',
      skip: false, old: false, fail: false, truncate: null,
      initialized: true, mode: 1, scalar: '4031400000000000', ...overrides };
    const scalar = Buffer.alloc(8);
    scalar.writeBigUInt64LE(BigInt(`0x${input.scalar}`));
    let payload = Buffer.concat([
      Buffer.from([28]), ...[input.provider, 'fixture-first', 'fixture-second']
        .map(cstringBytes), scalar, ...['fixture-aux', ''].map(cstringBytes),
    ]);
    if (input.truncate !== null) payload = payload.subarray(0, input.truncate);
    return { ...input, payload: payload.toString('hex') };
  });
}

function execute(command, args, input, environment) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: environment, maxBuffer: 16 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

async function observeOriginal(module, input) {
  let e;
  const events = [];
  const bytes = () => new Uint8Array(e.Nf.buffer);
  const view = () => new DataView(e.Nf.buffer);
  const get = at => view().getUint32(at, true);
  const put = (at, value) => view().setUint32(at, value, true);
  const allocate = length => {
    const at = e.Qf(length);
    assert(at > 0 && at + length <= bytes().length);
    bytes().fill(0, at, at + length);
    return at;
  };
  const cstring = at => {
    let end = at;
    while (bytes()[end]) ++end;
    return Buffer.from(bytes().subarray(at, end)).toString('utf8');
  };
  const own = value => {
    const source = cstringBytes(value), at = allocate(source.length);
    bytes().set(source, at);
    return at;
  };
  const stringValue = at => {
    const heap = bytes();
    const long = (heap[at + 11] & 128) !== 0;
    const begin = long ? get(at) : at;
    const length = long ? get(at + 4) : heap[at + 11];
    return Buffer.from(heap.subarray(begin, begin + length)).toString('hex');
  };
  const snapshot = () => ({
    present: bytes()[5650632],
    strings: [5650520, 5650532, 5650544, 5650556, 5650576].map(stringValue),
    scalar: view().getBigUint64(5650568, true).toString(16),
    mode: bytes()[5650720], pending: bytes()[4655652],
    initialized: bytes()[5650640],
  });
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
          events.push('capability');
          return 0;
        }
        if (selector === 4625006) {
          events.push({ get: cstring(get(descriptor)) });
          return 0;
        }
        if (selector === 4624956) {
          events.push({ remove: cstring(get(descriptor)) });
          if (input.fail) throw Error('synthetic-storage-failure');
          return 0;
        }
      }
      throw Error(`Undeclared import ${entry.module}.${entry.name}`);
    };
  }
  ({ exports: e } = await WebAssembly.instantiate(module, imports));
  bytes()[5650640] = Number(input.initialized);
  bytes()[5650720] = input.mode;
  e.pending(...['fixture-login', 'fixture-code', 'fixture-redirect'].map(value =>
    BigInt(own(value)) | BigInt(Buffer.byteLength(value)) << 32n));
  if (input.old) {
    const values = ['old-provider', 'old-first', 'old-second', 'old-aux'];
    const pointers = values.map(own);
    e.stored(5650520, pointers[0], values[0].length,
      pointers[1], values[1].length, pointers[2], values[2].length,
      7, pointers[3], values[3].length, own(''));
    bytes()[5650632] = 1;
  }
  const payload = Buffer.from(input.payload, 'hex');
  const begin = allocate(payload.length + 1), reader = allocate(16);
  bytes().set(payload, begin);
  put(reader, begin);
  put(reader + 4, payload.length);
  const before = snapshot();
  let error = null;
  try { e.ingress(0, reader, Number(input.skip)); }
  catch (caught) {
    assert.equal(caught.message, 'synthetic-storage-failure');
    error = caught.message;
  }
  return { before, after: snapshot(), cursor: get(reader + 8),
    bit: get(reader + 12), payloadBytes: payload.length, events, error };
}

export async function probeStoredAccountIngress({
  emscripten = false, sanitized = false,
} = {}) {
  assert(!(emscripten && sanitized), 'Choose SDK or native sanitizer');
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    ingress: 2418, stored: 2496, pending: 2249,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const observations = [];
  for (const input of storedAccountIngressFixtures())
    observations.push({ input, expected: await observeOriginal(module, input) });
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-stored-account-'));
  const environment = { ...process.env,
    EM_CACHE: path.join(root, 'build/client/emscripten-cache') };
  const compiler = emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++';
  try {
    const compilerVersion = execute(compiler, ['--version'], undefined, environment);
    const sdk = emscripten
      ? await verifyProbeSdk(compiler, compilerVersion, environment) : undefined;
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(compiler, [
      '-std=c++20', sanitized ? '-O1' : '-O2',
      '-Wall', '-Wextra', '-Werror', '-Iclient',
      ...(sanitized ? ['-g', '-fsanitize=address,undefined',
        '-fno-omit-frame-pointer'] : []),
      'tests/client/stored-account-ingress-probe-driver.cpp', ...sources,
      ...(emscripten ? ['-fexceptions', '-sENVIRONMENT=node',
        '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ], undefined, environment);
    const input = observations.map(({ input: value }) => [
      Number(value.initialized), Number(value.old), Number(value.fail),
      value.mode, Number(value.skip), `+${value.payload}`,
    ].join(' ')).join('\n') + '\n';
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], input, environment)
      .trimEnd().split('\n').map(line => JSON.parse(line));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = output[index];
      row.matches = isDeepStrictEqual(row.expected, row.candidate);
      if (!row.matches) mismatches.push(row);
    }
    return {
      schema: 'client.stored-account-ingress-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : sanitized ? 'native-sanitized' : 'native',
      compilerVersion: compilerVersion.split('\n')[0], sdk,
      candidateSources: await Promise.all(candidateFiles.map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      cases: observations.length, observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Original code and data are unchanged; only diagnostic exports are appended.',
        'Synthetic native owners, strings and storage effects are used; original startup, live providers and current server are not executed.',
        'Only passkey removal and skip-effects branches execute; no opaque persistence producer or protection is analyzed, invoked or substituted.',
        'The initializer fixture covers absent storage or a preconstructed synthetic owner; it does not implement persisted-account admission.',
        'Resources use an empty source in the original differential; nonempty-resource lifetime is a separate candidate contract test.',
        'The SDK probe enables exceptions to compare declared host failures; this does not change production build flags.',
        'No profile readiness, full authorization acceptance, browser integration, complete homepage or gameplay is established.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeStoredAccountIngress({
    emscripten: process.argv.includes('--emscripten'),
    sanitized: process.argv.includes('--sanitized'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n',
    { flag: 'wx' });
  console.log(`${report.cases} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
