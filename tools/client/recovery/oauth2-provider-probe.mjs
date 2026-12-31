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
const sources = ['client/core/oauth2_provider.cpp'];
const hex = value => Buffer.from(value).toString('hex');
const prefix = value => value.split('\0')[0];
const providerFields = [
  [[418572, 18], [393434, 40], [383983, 36], [398610, 32], null, [385204, 14]],
  [[399496, 22], [393393, 40], [383946, 36], [399463, 32], [399415, 47], [385213, 5]],
];

function execute(command, args, input) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
    maxBuffer: 16 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

async function original(module, fields, apple) {
  let e;
  let state;
  const calls = [];
  const encoded = [];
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
    const end = bytes().indexOf(0, at);
    assert(end >= at);
    return Buffer.from(bytes().subarray(at, end)).toString('utf8');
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
      if (entry.module === 'a' && entry.name === 'Ga') {
        bytes().fill(0x35, args[0], args[0] + args[1]);
        return 0;
      }
      if (entry.module === 'a' && entry.name === 'La') {
        let written = 0;
        for (let index = 0; index < args[2]; ++index)
          written += get(args[1] + index * 8 + 4);
        view().setUint32(args[3], written, true);
        return 0;
      }
      if (entry.module === 'a' && entry.name === 'a') {
        if (args[0] === 4632807) return 0;
        if (args[0] === 4624894) {
          assert.equal(cstring(get(args[2])), 'cp6_oauth2_state');
          state = cstring(get(args[2] + 4));
          return 0;
        }
        if (args[0] === 4614152) {
          const raw = cstring(get(args[2]));
          calls.push(hex(raw));
          const value = encodeURIComponent(raw);
          encoded.push(value);
          return string(value);
        }
      }
      throw new Error(`Undeclared original import ${entry.module}.${entry.name}: ${args}`);
    };
  }
  ({ exports: e } = await WebAssembly.instantiate(module, imports));
  const defaults = providerFields.map(row => row.map(field => field === null ? '' :
    Buffer.from(bytes().subarray(field[0], field[0] + field[1])).toString('utf8')));
  const values = fields ?? defaults[Number(apple)];
  const provider = alloc(112);
  e.observe_provider(provider,
    ...[values[0], values[1], values[2], values[3], values[5]].flatMap(value =>
      [string(value), Buffer.byteLength(value)]));
  e.observe_assign(provider + 52, string(values[4]), Buffer.byteLength(values[4]));
  const output = alloc(12);
  (apple ? e.observe_apple : e.observe_authorization)(output, provider, 0);
  assert.equal(typeof state, 'string', 'Original state is only an opaque input to composition');
  assert.equal(calls.length, 4);
  const allocated = bytes()[output + 11] & 128;
  const begin = allocated ? get(output) : output;
  const length = allocated ? get(output + 4) : bytes()[output + 11];
  return { defaults, values, state, encoded, expected: {
    url: Buffer.from(bytes().subarray(begin, begin + length)).toString('hex'), calls,
  } };
}

export async function probeOAuth2Provider({ emscripten = false } = {}) {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_provider: 1273, observe_assign: 415,
    observe_authorization: 1082, observe_apple: 1576,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const fixtures = [];
  for (const apple of [false, true]) fixtures.push({ apple, values: null });
  const base = ['client id+&', 'https://provider.invalid/authorize',
    'https://provider.invalid/token', 'https://florr.io/?oauth2=fixture',
    '', 'fixture scope'];
  const variations = [
    {},
    { 0: '' }, { 0: 'x'.repeat(80) },
    { 0: '\u72b6\u6001 +&' }, { 0: 'first\0ignored' },
    { 3: 'https://florr.io/?oauth2=fixture&empty=' },
    { 4: 'https://alternate.invalid/callback?oauth2=fixture' },
    { 4: '\0nonempty-native-value' },
    { 5: '' }, { 5: '\0native-scope' },
    { 5: 'email identify +&' }, { 5: 'x'.repeat(80) },
    { 1: 'https://provider.invalid/authorize?existing=yes' },
  ];
  for (const apple of [false, true]) {
    for (const variation of variations)
      fixtures.push({ apple, values: Object.assign([...base], variation) });
  }
  const observations = [];
  for (const input of fixtures)
    observations.push({ input, ...await original(module, input.values, input.apple) });
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-oauth2-provider-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-exceptions', '-fno-rtti', '-Iclient',
      'tests/client/oauth2-provider-probe-driver.cpp', ...sources,
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [],
      observations.map(row => [Number(row.input.apple),
        ...[...row.values, row.state, ...row.encoded].map(value => `+${hex(value)}`)]
        .join(' ')).join('\n') + '\n')
      .trimEnd().split('\n').map(line => JSON.parse(line));
    const defaults = observations[0].defaults.map((row, index) =>
      [index ? 'appleid' : 'discord', ...row].map(hex));
    const dataMatches = isDeepStrictEqual(output.shift(), defaults);
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = output[index];
      row.matches = isDeepStrictEqual(row.expected, row.candidate);
      if (!row.matches) mismatches.push(row);
      assert.deepEqual(row.expected.calls, [
        row.values[0], row.values[4] || row.values[3], row.values[5], row.state,
      ].map(value => hex(prefix(value))));
    }
    return {
      schema: 'client.oauth2-provider-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : 'native',
      dataMatches, providerData: defaults, observations, mismatches,
      candidateSources: await Promise.all(sources.map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      result: dataMatches && !mismatches.length ? 'local-differential-passed' : 'mismatched',
      limitations: [
        'Original provider construction and URL assembly execute unchanged outside natural startup.',
        'The original generated state is treated only as opaque input; its producer is neither analyzed nor implemented.',
        'Candidate encoding results are injected from encodeURIComponent; native UTF-8 boundaries are a separate acceptance task.',
        'Only provider data, selected callback, encode order, URL composition and scoped Apple suffix are compared.',
        'Provider-cache clearing, storage ownership, logging order and real navigation are not accepted.',
        'No real credential, external request, integrity result or identity submission is exercised.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeOAuth2Provider({ emscripten: process.argv.includes('--emscripten') });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches; provider data ${report.dataMatches}`);
  process.exitCode = report.result === 'mismatched' ? 1 : 0;
}
