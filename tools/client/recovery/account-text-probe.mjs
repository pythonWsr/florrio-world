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
export const accountTextSources = [
  'client/ui/account_text.cpp', 'client/render/text_measurement.cpp',
  'client/core/localization.cpp', 'client/core/localization_format.cpp',
  'client/core/localization_data.cpp', 'client/core/content_keys.cpp',
  'client/core/numeric_format.cpp',
];
const providers = [
  ['display_name', 2042], ['account_id_label', 2041], ['account_id', 2040],
  ['support_pin', 1453], ['support_pin_instructions1', 2039],
  ['support_pin_instructions2', 2038],
];
const keyAnchors = [
  [421416, 'UI/Login/SupportPINInstructions2'],
  [422386, 'UI/Login/SupportPINInstructions1'],
  [392096, 'UI/Login/Connecting'], [417218, 'UI/Login/AccountID'],
  [395394, 'UI/Login/GuestName'], [416061, 'UI/Login/SupportPIN'],
  [384278, 'UI/Login/SupportPINHidden'],
];
const hex = value => Buffer.from(value).toString('hex');
const bytes = value => Buffer.isBuffer(value) ? value : Buffer.from(value);

function execute(command, args, input) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
    maxBuffer: 32 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function openAccountTextOriginal(module, locale,
  { captureStderr = false, measurement = null } = {}) {
  let e;
  const imports = {}, calls = [], warnings = [];
  const heap = () => new Uint8Array(e.Nf.buffer);
  const view = () => new DataView(e.Nf.buffer);
  const get = at => view().getUint32(at, true);
  const allocate = size => {
    const at = e.Qf(Math.max(1, size));
    assert(at > 0 && at + size <= heap().length);
    heap().fill(0, at, at + size);
    return at;
  };
  const string = value => {
    const input = Buffer.concat([bytes(value), Buffer.from([0])]);
    const at = allocate(input.length);
    heap().set(input, at);
    return at;
  };
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      calls.push([entry.module, entry.name, ...args]);
      if (entry.module === 'a' && entry.name === 'Ka') {
        heap().copyWithin(args[0], args[1], args[1] + args[2]);
        return 0;
      }
      if (captureStderr && entry.module === 'a' && entry.name === 'La') {
        const [fd, vectors, count, written] = args;
        assert.equal(fd, 2, 'Only original diagnostic stderr is declared');
        assert(vectors >= 0 && vectors + count * 8 <= heap().length);
        assert(written >= 0 && written + 4 <= heap().length);
        let total = 0;
        for (let index = 0; index < count; ++index) {
          const begin = get(vectors + index * 8);
          const length = get(vectors + index * 8 + 4);
          assert(begin + length <= heap().length);
          warnings.push(Buffer.from(heap().subarray(begin, begin + length)).toString());
          total += length;
        }
        view().setUint32(written, total, true);
        return 0;
      }
      if (entry.module === 'a' && entry.name === 'a') {
        if (args[0] === 4632807) return 1;
        if (args[0] === 4632952) return string(locale);
        if (args[0] === 4633018) return 0;
        if (measurement && args[0] === 4614591) return Number(measurement.cache());
        if (measurement && args[0] === 4632542 &&
            measurement.nativeFontBounds !== undefined)
          return Number(measurement.nativeFontBounds);
      }
      if (measurement && entry.module === 'a' && entry.name === 'c' &&
          args[0] === 4614462) {
        const at = args[2];
        assert(at >= 0 && at + 16 <= heap().length);
        const font = view().getFloat64(at, true);
        const begin = get(at + 8), length = get(at + 12);
        assert(begin + length <= heap().length);
        return measurement.width(Buffer.from(heap().subarray(begin, begin + length)), font);
      }
      throw new Error(`Undeclared original import ${entry.module}.${entry.name}: ${args}`);
    };
  }
  ({ exports: e } = await WebAssembly.instantiate(module, imports));
  for (const [at, key] of keyAnchors)
    assert.equal(Buffer.from(heap().subarray(at, at + key.length)).toString(), key);
  // Bypass only the lazy profile reset; profile values below are declared inputs.
  heap()[5662552] = 1;
  heap()[5662553] = 1;
  const text = allocate(64);
  const assign = (at, value) => {
    const source = string(value);
    e.observe_assign(at, source, bytes(value).length);
    e.Pf(source);
  };
  const observe = input => {
    heap()[5662544] = Number(input.present);
    heap()[4656689] = Number(input.revealed);
    for (const [at, value] of [
      [5650736, input.handle], [5650748, input.pin], [5650760, input.nickname],
    ]) assign(at, value);
    assign(text + 20, input.initial);
    view().setUint32(text + 44, input.font, true);
    heap()[text + 4] = Number(input.cached);
    heap()[text + 16] = Number(input.cached);
    e[`observe_${providers[input.kind][0]}`](text);
    const allocated = (heap()[text + 31] & 128) !== 0;
    const begin = allocated ? get(text + 20) : text + 20;
    const length = allocated ? get(text + 24) : heap()[text + 31];
    assert.equal(heap()[text + 4], heap()[text + 16],
      'Both original text caches follow the same invalidation gates');
    return {
      text: Buffer.from(heap().subarray(begin, begin + length)).toString('hex'),
      font: get(text + 44), cached: Boolean(heap()[text + 4]),
    };
  };
  return { observe, calls, warnings, e, heap, view, get, allocate, assign };
}

export async function probeAccountText({ emscripten = false, sanitize = false } = {}) {
  assert(!(emscripten && sanitize));
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_assign: 415,
    ...Object.fromEntries(providers.map(([name, fn]) => [`observe_${name}`, fn])),
  });
  const module = await WebAssembly.compile(patched.bytes);
  const observations = [], hostCalls = [];
  for (const locale of ['en-US', 'ja-JP', 'pt-BR', 'ru-RU', 'vi-VN', 'zh-CN', 'zh-TW']) {
    const original = await openAccountTextOriginal(module, locale);
    const profiles = [
      { name: 'absent', present: false },
      { name: 'empty-profile' },
      { name: 'ordinary', handle: 'test-account', pin: 'test-pin', nickname: 'Test' },
      { name: 'inline-limit', handle: 'h'.repeat(10), pin: 'p'.repeat(10), nickname: 'n'.repeat(10) },
      { name: 'allocated-limit', handle: 'h'.repeat(11), pin: 'p'.repeat(11), nickname: 'n'.repeat(11) },
      { name: 'long', handle: 'h'.repeat(128), pin: 'p'.repeat(128), nickname: 'n'.repeat(128) },
      { name: 'unicode', handle: '\u73a9\u5bb6\ud83c\udf38', pin: '\u4ee3\u7801\ud83c\udf38',
        nickname: '\u540d\u79f0\ud83c\udf38' },
      { name: 'nul-prefix', handle: 'h\0x', pin: '\0pin', nickname: '\0name' },
      { name: 'binary', handle: Buffer.from([255, 128, 65]),
        pin: Buffer.from([255, 128, 66]), nickname: Buffer.from([255, 128, 67]) },
    ];
    for (const profile of profiles) {
      for (const revealed of [false, true]) {
        for (let kind = 0; kind < providers.length; ++kind) {
          const input = { locale, profile: profile.name, kind, present: true,
            handle: '', pin: '', nickname: '', revealed,
            initial: '', font: 0x41800000, cached: true, ...profile };
          delete input.name;
          const baseline = original.observe(input);
          for (const initial of [
            { name: 'empty-cached', value: '', font: 0x41800000 },
            { name: 'equal-cached', value: Buffer.from(baseline.text, 'hex'), font: 0x41800000 },
            { name: 'equal-other-font', value: Buffer.from(baseline.text, 'hex'), font: 0x41c00000 },
            { name: 'same-length-different', value: Buffer.alloc(baseline.text.length / 2, 120),
              font: 0x41800000 },
          ]) {
            const variation = { ...input, initial: initial.value, font: initial.font };
            observations.push({
              input: { ...variation, variant: initial.name,
                handle: hex(input.handle), pin: hex(input.pin), nickname: hex(input.nickname),
                initial: hex(initial.value) },
              expected: original.observe(variation),
            });
          }
        }
      }
    }
    hostCalls.push({ locale, calls: original.calls });
  }

  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-account-text-'));
  const driver = 'tests/client/account-text-probe-driver.cpp';
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', sanitize ? '-O1' : '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-fast-math', '-ffp-contract=off', '-Iclient', driver, ...accountTextSources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], observations.map(({ input }) => [
        input.locale.replaceAll('-', '_'), input.kind,
        Number(input.present), Number(input.revealed),
        Number(input.cached), input.font,
        ...[input.handle, input.pin, input.nickname, input.initial].map(value => `+${value}`),
      ].join(' ')).join('\n') + '\n').trimEnd().split('\n').map(line => JSON.parse(line));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = output[index];
      row.matches = isDeepStrictEqual(row.expected, row.candidate);
      if (!row.matches) mismatches.push(row);
    }
    return {
      schema: 'client.account-text-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      keyAnchors, providers, hostCalls, observations, mismatches,
      candidateSources: await Promise.all([
        ...accountTextSources, 'client/ui/account_text.hpp', driver,
      ].map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Only the six unchanged text-provider functions execute; natural Account startup and page rendering do not.',
        'Profile presence, strings, reveal state and initial text caches are explicit synthetic inputs.',
        'Native width and render-cache invalidation gates agree; no rendered-document cache is recreated.',
        'The reveal action, clipping, page lifecycle, geometry and browser font pixels remain unaccepted.',
        'No live credential, external request, Ready action, gameplay or integrity routine is exercised.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeAccountText({
    emscripten: process.argv.includes('--emscripten'),
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
