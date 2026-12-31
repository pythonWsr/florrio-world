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
const sources = ['client/core/stored_account_startup.cpp',
  'client/core/stored_account.cpp', 'client/core/local_storage.cpp',
  'client/net/packet_reader.cpp'];
const candidateFiles = ['client/core/stored_account_startup.hpp',
  'client/core/stored_account.hpp', 'client/core/base64_record.hpp',
  'tests/client/stored-account-startup-probe-driver.cpp', ...sources];

function decoderFixtures() {
  const values = ['', 'A', 'AA', 'AAA', 'AAAA', 'YQ==', 'YQ',
    'YQ=ignored', 'YWJjZA', '-_8=', '+/8=', ' YWJj', '\0YWJj']
    .map(value => Buffer.from(value));
  for (let byte = 0; byte < 256; ++byte)
    values.push(Buffer.from([89, 87, byte, 74, 106]));
  let seed = 1;
  for (let size = 0; size < 64; ++size) {
    const bytes = Buffer.alloc(size * 17);
    for (let at = 0; at < bytes.length; ++at) {
      seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
      bytes[at] = seed >>> 24;
    }
    const encoded = bytes.toString('base64');
    values.push(Buffer.from(size & 1 ? encoded.replaceAll('+', '-')
      .replaceAll('/', '_').replaceAll('=', '') : encoded));
  }
  return values.map((value, index) => ({
    kind: 'decode', name: `decode-${index}`, encoded: value.toString('hex'),
  }));
}

function startupFixtures() {
  return [false, true].flatMap(available =>
    ['none', 'available', 'remove-legacy', 'read'].map(failure => ({
      kind: 'startup', available, failure,
      name: `absent-startup-${Number(available)}-${failure}`,
    })));
}

function execute(command, args, input, environment) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: environment, maxBuffer: 16 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

async function originalInstance(module, input = {}) {
  let e;
  const events = [];
  let failures = 1;
  const bytes = () => new Uint8Array(e.Nf.buffer);
  const view = () => new DataView(e.Nf.buffer);
  const get = at => view().getUint32(at, true);
  const allocate = length => {
    const at = e.Qf(Math.max(length, 16));
    assert(at > 0 && at + length <= bytes().length);
    bytes().fill(0, at, at + Math.max(length, 16));
    return at;
  };
  const text = at => {
    let end = at;
    while (bytes()[end]) ++end;
    return Buffer.from(bytes().subarray(at, end)).toString('utf8');
  };
  const effect = name => {
    events.push(name);
    if (input.failure === name && failures) {
      --failures;
      throw Error('declared-startup-failure');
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
          effect('available');
          return Number(!input.available);
        }
        if (selector === 4624956) {
          assert.equal(text(get(descriptor)), 'oauth2_token_DO_NOT_SHARE');
          effect('remove-legacy');
          return 0;
        }
        if (selector === 4625006) {
          assert.equal(text(get(descriptor)), 'oauth2_data_DO_NOT_SHARE');
          effect('read');
          return 0;
        }
      }
      throw Error(`Undeclared original import ${entry.module}.${entry.name}`);
    };
  }
  ({ exports: e } = await WebAssembly.instantiate(module, imports));
  return {
    decode(encoded) {
      const value = Buffer.from(encoded, 'hex');
      const source = allocate(value.length + 1), output = allocate(16);
      bytes().set(value, source);
      e.decode(output, source, value.length);
      const data = get(output + 12), length = get(output + 4);
      const decoded = Buffer.from(bytes().subarray(data, data + length)).toString('hex');
      e.Pf(data);
      e.Pf(source);
      e.Pf(output);
      return { decoded };
    },
    startup() {
      const attempts = [];
      for (let attempt = 0; attempt < 3; ++attempt) {
        events.length = 0;
        let failed = false;
        try { e.ensure(); }
        catch (caught) {
          assert.equal(caught.message, 'declared-startup-failure');
          failed = true;
        }
        attempts.push({ failed, present: bytes()[5650632],
          initialized: bytes()[5650640], events: structuredClone(events) });
      }
      return { attempts };
    },
  };
}

export async function probeStoredAccountStartup({
  emscripten = false, sanitized = false,
} = {}) {
  assert(!(emscripten && sanitized), 'Choose SDK or native sanitizer');
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, { decode: 1083, ensure: 665 });
  const module = await WebAssembly.compile(patched.bytes);
  const observations = [];
  const decoder = await originalInstance(module);
  for (const input of decoderFixtures())
    observations.push({ input, expected: decoder.decode(input.encoded) });
  for (const input of startupFixtures()) {
    const original = await originalInstance(module, input);
    observations.push({ input, expected: original.startup() });
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-account-startup-'));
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
      'tests/client/stored-account-startup-probe-driver.cpp', ...sources,
      ...(emscripten ? ['-fexceptions', '-sENVIRONMENT=node',
        '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ], undefined, environment);
    const input = observations.map(({ input: value }) =>
      value.kind === 'decode' ? `D +${value.encoded}` :
        `S ${Number(value.available)} ${value.failure}`).join('\n') + '\n';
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
      schema: 'client.stored-account-startup-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : sanitized ? 'native-sanitized' : 'native',
      compilerVersion: compilerVersion.split('\n')[0], sdk,
      candidateSources: await Promise.all(candidateFiles.map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      cases: observations.length,
      decoderCases: observations.filter(row => row.input.kind === 'decode').length,
      absentStartupCases: observations.filter(row => row.input.kind === 'startup').length,
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Original code and data are unchanged; only decode and absent-startup diagnostic exports are appended.',
        'The original decoder is ordinary Base64; synthetic encoded bytes include standard/URL-safe digits, padding, invalid bytes and readable-prefix termination.',
        'Original startup executes only when stored account data is absent; no present-account verification or opaque producer executes.',
        'Storage capability, missing reads, removals and declared one-shot failures are synthetic fixtures, not live browser effects.',
        'Present-account cleanup and resource lifetime are separate static-evidence/interface-contract tests with predetermined verifier verdicts, not verification equivalence.',
        'The required whole-record verifier has no default or production implementation; no validation algorithm, cryptographic protection or substitute is analyzed or supplied.',
        'SDK probes enable exceptions for failure continuations; production flags, browser integration, server acceptance and gameplay are unchanged.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeStoredAccountStartup({
    emscripten: process.argv.includes('--emscripten'),
    sanitized: process.argv.includes('--sanitized'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n',
    { flag: 'wx' });
  console.log(`${report.cases} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
