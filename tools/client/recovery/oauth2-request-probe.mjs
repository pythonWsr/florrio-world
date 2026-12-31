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
const sources = ['client/net/oauth2_request.cpp',
  'client/net/identity_operation.cpp', 'client/net/packet_writer.cpp'];
const hex = value => Buffer.from(value).toString('hex');
const packed = (address, length) => BigInt(address) | BigInt(length) << 32n;

function execute(command, args, input) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
    maxBuffer: 16 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

async function observeOriginal(module, input) {
  let e;
  const bytes = () => new Uint8Array(e.Nf.buffer);
  const view = () => new DataView(e.Nf.buffer);
  const get = at => view().getUint32(at, true);
  const set = (at, value) => view().setUint32(at, value, true);
  const alloc = size => {
    const at = e.Qf(size);
    assert(at > 0);
    bytes().fill(0, at, at + size);
    return at;
  };
  const string = value => {
    const data = Buffer.from(`${value}\0`);
    const at = alloc(data.length);
    bytes().set(data, at);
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
      throw new Error(`Undeclared original import ${entry.module}.${entry.name}`);
    };
  }
  ({ exports: e } = await WebAssembly.instantiate(module, imports));
  const [provider, code, redirect, additional] = input.values.map(value =>
    [string(value), Buffer.byteLength(value)]);
  e.observe_pending(...[provider, code, redirect].map(value => packed(...value)));
  e.observe_assign(4655640, ...additional);
  bytes()[4655652] = Number(input.pending);
  // Bypass the separate lazy stored-account owner without executing it.
  bytes()[5650640] = 1;
  bytes()[5650632] = 0;
  bytes()[5650720] = 0;
  bytes()[4655592] = Number(input.guest);
  const connection = alloc(1424);
  set(connection + 1420, input.sequence);
  const owner = alloc(24904);
  set(owner, connection);
  bytes()[5440332] = Number(input.active);
  set(5441732, owner);
  e.observe_identity(owner + 24900);
  e.observe_identity(owner + 24900);
  const count = get(connection + 1408);
  const queue = get(connection + 1416);
  const commands = [];
  for (let index = 0; index < count; ++index) {
    const row = queue + index * 16;
    assert.equal(get(row), (input.sequence + index) >>> 0);
    assert.equal(bytes()[row + 12], 1);
    const writer = get(row + 4);
    const begin = get(writer + 12);
    const length = get(writer + 4);
    commands.push(Buffer.from(bytes().subarray(begin, begin + length)).toString('hex'));
  }
  return {
    submitted: Boolean(bytes()[owner + 24900]),
    sequence: get(connection + 1420), commands,
  };
}

export async function probeOAuth2Request({ emscripten = false } = {}) {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_pending: 2249, observe_assign: 415, observe_identity: 2347,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const fixtures = [];
  const ordinary = ['discord', 'fixture-code',
    'https://florr.io/?oauth2=discord', ''];
  for (const pending of [false, true]) {
    for (const active of [false, true]) {
      for (const guest of [false, true]) {
        for (const sequence of [0, 127, 0xfffffffe])
          fixtures.push({ pending, active, guest, sequence, values: ordinary });
      }
    }
  }
  for (const values of [
    ['', '', '', ''],
    ['appleid', '', 'https://oauth2.florr.io/callback?oauth2=appleid', ''],
    ['provider', 'code', 'redirect', 'additional-fourth-owned-field'],
    ['provider\0tail', 'code\0tail', 'redirect\0tail', 'extra\0tail'],
    ['\u4f9b\u5e94\u8005', '\u4ee3\u7801', '\u56de\u8c03', '\u9644\u52a0'],
    ['x'.repeat(80), 'c'.repeat(4096), 'r'.repeat(80), 'a'.repeat(80)],
  ]) fixtures.push({ pending: true, active: true, guest: false, sequence: 9, values });
  const observations = [];
  for (const input of fixtures)
    observations.push({ input, expected: await observeOriginal(module, input) });
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-oauth2-request-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-exceptions', '-fno-rtti', '-Iclient',
      'tests/client/oauth2-request-probe-driver.cpp', ...sources,
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [],
      observations.map(({ input }) => [
        Number(input.pending), Number(input.active), Number(input.guest),
        input.sequence, ...input.values.map(value => `+${hex(value)}`),
      ].join(' ')).join('\n') + '\n')
      .trimEnd().split('\n').map(line => JSON.parse(line));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = output[index];
      row.matches = isDeepStrictEqual(row.expected, row.candidate);
      if (!row.matches) mismatches.push(row);
    }
    return {
      schema: 'client.oauth2-request-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : 'native',
      candidateSources: await Promise.all(sources.map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'The unchanged original identity operation executes with synthetic native owners and no stored-account or Passkey branch.',
        'Stored-account initialization is marked complete and absent; no integrity routine or stored credential is exercised.',
        'Pending credentials are synthetic values, never a real code or token.',
        'Queue application bytes, sequence progression and submission latch are compared; physical framing and server acceptance are not.',
        'Bounded candidate-writer capacity failure is tested separately, not asserted equivalent to original allocation failure.',
        'Browser callback consumption, real authorization and complete homepage behavior remain outside this probe.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeOAuth2Request({ emscripten: process.argv.includes('--emscripten') });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
