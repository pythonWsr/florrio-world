import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';

import { addFunctionExports } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = [
  'client/net/oauth2_account_request.cpp', 'client/net/oauth2_request.cpp',
  'client/net/identity_operation.cpp', 'client/net/packet_writer.cpp',
];
const hex = value => Buffer.from(value).toString('hex');
const packed = (address, length) => BigInt(address) | BigInt(length) << 32n;

function execute(command, args, environment, input) {
  const result = spawnSync(command, args, {
    cwd: root, env: environment, input, encoding: 'utf8',
    maxBuffer: 16 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

async function observeOriginal(module, input) {
  let runtime;
  const bytes = () => new Uint8Array(runtime.Nf.buffer);
  const view = () => new DataView(runtime.Nf.buffer);
  const get = at => view().getUint32(at, true);
  const set = (at, value) => view().setUint32(at, value, true);
  const allocate = size => {
    const at = runtime.Qf(size);
    assert(at > 0);
    bytes().fill(0, at, at + size);
    return at;
  };
  const string = value => {
    const data = Buffer.from(`${value}\0`);
    const at = allocate(data.length);
    bytes().set(data, at);
    return [at, Buffer.byteLength(value)];
  };
  const imports = {};
  for (const item of WebAssembly.Module.imports(module)) {
    imports[item.module] ??= {};
    imports[item.module][item.name] = (...args) => {
      if (item.module === 'a' && item.name === 'Ka') {
        bytes().copyWithin(args[0], args[1], args[1] + args[2]);
        return;
      }
      throw new Error(`Undeclared original import ${item.module}.${item.name}`);
    };
  }
  ({ exports: runtime } = await WebAssembly.instantiate(module, imports));
  const [provider, credential, additional, loginProvider, code, redirect, extra] =
    input.values.map(string);
  const empty = string('');
  runtime.observe_account(5650520, ...provider, ...credential, ...additional,
    0, ...empty, empty[0]);
  view().setBigUint64(5650568, BigInt(input.scalarBits), true);
  runtime.observe_pending(...[loginProvider, code, redirect].map(value => packed(...value)));
  runtime.observe_assign(4655640, ...extra);
  bytes()[5650640] = 1;
  bytes()[5650632] = Number(input.stored);
  bytes()[4655652] = Number(input.pending);
  bytes()[5650720] = 0;
  bytes()[4655592] = Number(input.guest);
  const connection = allocate(1424);
  set(connection + 1420, input.sequence);
  const owner = allocate(24904);
  set(owner, connection);
  bytes()[5440332] = Number(input.active);
  set(5441732, owner);
  runtime.observe_identity(owner + 24900);
  runtime.observe_identity(owner + 24900);
  const count = get(connection + 1408), queue = get(connection + 1416);
  const commands = [];
  for (let index = 0; index < count; ++index) {
    const row = queue + index * 16;
    assert.equal(get(row), (input.sequence + index) >>> 0);
    assert.equal(bytes()[row + 12], 1);
    const writer = get(row + 4), begin = get(writer + 12), length = get(writer + 4);
    commands.push(Buffer.from(bytes().subarray(begin, begin + length)).toString('hex'));
  }
  return {
    submitted: Boolean(bytes()[owner + 24900]),
    sequence: get(connection + 1420), commands,
  };
}

export async function probeOAuth2AccountRequest({
  emscripten = false, sanitize = false,
} = {}) {
  assert(!(emscripten && sanitize));
  const original = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(original), ORIGINAL_SHA);
  const patched = addFunctionExports(original, {
    observe_account: 2496, observe_pending: 2249,
    observe_assign: 415, observe_identity: 2347,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const fixtures = [];
  const ordinary = ['discord', 'synthetic-account', 'synthetic-credential',
    'appleid', 'synthetic-code', 'synthetic-redirect', 'synthetic-additional'];
  for (const stored of [false, true])
    for (const pending of [false, true])
      for (const active of [false, true])
        for (const guest of [false, true])
          for (const sequence of [0, 127, 0xfffffffe, 0xffffffff])
            fixtures.push({ stored, pending, active, guest, sequence,
              scalarBits: '0x4032800000000000', values: ordinary });
  for (const scalarBits of [
    '0x0000000000000000', '0x8000000000000000',
    '0x0000000000000001', '0x8000000000000001',
    '0x0010000000000000', '0x8010000000000000',
    '0x7fefffffffffffff', '0xffefffffffffffff',
    '0x7ff0000000000000', '0xfff0000000000000',
    '0x7ff8000012345678', '0xfff8000012345678',
    '0x7ff0000012345678', '0xfff0000012345678',
  ]) {
    for (const values of [
      ordinary,
      ['', '', '', '', '', '', ''],
      ['passkey', '', 'opaque', 'discord', '', '', ''],
      ['provider\0tail', 'first\0tail', 'second\0tail',
        'provider\0tail', 'code\0tail', 'redirect\0tail', 'extra\0tail'],
      ['\u4f9b\u5e94\u8005', '\u8d26\u53f7', '\u51ed\u636e',
        '\u56de\u8c03', '\u4ee3\u7801', '\u5730\u5740', '\u9644\u52a0'],
      ['p'.repeat(80), 'c'.repeat(4096), 'a'.repeat(80),
        'provider', 'code', 'redirect', 'additional'],
    ]) fixtures.push({ stored: true, pending: true, active: true, guest: false,
      sequence: 0xfffffffe, scalarBits, values });
  }
  const observations = [];
  for (const input of fixtures)
    observations.push({ input, expected: await observeOriginal(module, input) });
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-oauth2-account-request-'));
  try {
    const environment = {
      ...process.env,
      EM_CACHE: process.env.EM_CACHE ?? path.join(root, 'build/client/emscripten-cache'),
      EM_FROZEN_CACHE: '1',
    };
    const compiler = emscripten
      ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++';
    const compilerVersion = execute(compiler, ['--version'], environment);
    const sdk = emscripten
      ? await verifyProbeSdk(compiler, compilerVersion, environment) : undefined;
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(compiler, [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-exceptions', '-fno-rtti', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient',
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      'tests/client/oauth2-account-request-probe-driver.cpp', ...sources,
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ], environment);
    const candidates = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], environment,
      observations.map(({ input }) => [
        Number(input.stored), Number(input.pending), Number(input.active),
        Number(input.guest), input.sequence, BigInt(input.scalarBits).toString(),
        ...input.values.map(value => `+${hex(value)}`),
      ].join(' ')).join('\n') + '\n')
      .trimEnd().split('\n').map(line => JSON.parse(line));
    assert.equal(candidates.length, observations.length);
    const mismatches = [];
    observations.forEach((row, index) => {
      row.candidate = candidates[index];
      row.matches = isDeepStrictEqual(row.expected, row.candidate);
      if (!row.matches) mismatches.push(row);
    });
    return {
      schema: 'client.oauth2-account-request-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : sanitize ? 'native-sanitized' : 'native',
      compilerVersion, sdk,
      candidateSources: await Promise.all(sources.map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'The whole unchanged original account constructor and identity function execute with synthetic credentials and native owners.',
        'The independent lazy stored-account loader is marked initialized; no stored record or integrity-protection routine is inspected or exercised.',
        'The retained scalar bits are installed after construction to preserve every IEEE payload through the JS/Wasm boundary.',
        'Only provider has an established domain interpretation; the remaining serialized data is deliberately opaque.',
        'Application bytes, reliable queue sequence wrap, ordering and latch compare; allocation failure, physical framing, real authorization and server acceptance do not.',
        'This writer remains unwired until original stored-account ownership and startup are recovered.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeOAuth2AccountRequest({
    emscripten: process.argv.includes('--emscripten'),
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
