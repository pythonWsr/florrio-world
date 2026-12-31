import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';

import { addFunctionExports } from './original-runner.mjs';
import { openAccountTextOriginal } from './account-text-probe.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';
import { verifyUtf8procSources } from './text-normalization-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
export const inventoryTypeOrderSources = [
  'client/ui/inventory_type_order.cpp', 'client/core/text_normalization.cpp',
  'client/core/localization.cpp', 'client/core/localization_format.cpp',
  'client/core/localization_data.cpp', 'client/core/content_keys.cpp',
  'client/core/numeric_format.cpp',
];
const locales = ['en-US', 'ja-JP', 'pt-BR', 'ru-RU', 'vi-VN', 'zh-CN', 'zh-TW'];

function execute(command, args, env) {
  const run = spawnSync(command, args, {
    cwd: root, env, encoding: 'utf8', maxBuffer: 32 * 1024 * 1024,
  });
  assert.equal(run.status, 0, run.stderr || run.error?.message);
  assert.equal(run.stderr, '');
  return run.stdout;
}

export async function probeInventoryTypeOrder({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const vendor = await verifyUtf8procSources();
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  const js = await fs.readFile(path.join(root, 'reference/52618cae/client.js'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_assign: 415, observe_translate: 383, observe_key: 399,
    observe_inventory_order: 462, observe_inventory_compare: 782,
    observe_normalize: 760,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const observations = [];
  for (const locale of locales) {
    const original = await openAccountTextOriginal(module, locale, { captureStderr: true });
    const { e, heap, view, get, allocate } = original;
    const result = allocate(8), argument = allocate(16), normalized = allocate(4);
    const key = Buffer.from('UI/Petal/SortName');
    const keyAt = allocate(key.length);
    heap().set(key, keyAt);
    const keyId = e.observe_key(BigInt(keyAt) | BigInt(key.length) << 32n);
    const translate = (type, rarity = 0) => {
      view().setUint16(argument, type | rarity << 8, true);
      heap()[argument + 8] = 15;
      e.observe_translate(result, keyId, BigInt(argument) | 1n << 32n, 1);
      return Buffer.from(heap().subarray(get(result), get(result) + get(result + 4)));
    };
    const normalize = text => {
      const at = allocate(text.length);
      heap().set(text, at);
      view().setUint32(normalized, 0, true);
      const length = e.observe_normalize(at, text.length, normalized);
      e.Pf(at);
      if (length < 0) return '';
      const output = get(normalized);
      const value = Buffer.from(heap().subarray(output, output + length)).toString('hex');
      e.Pf(output);
      return value;
    };
    e.observe_inventory_order();
    const order = [...heap().subarray(5721066, 5721066 + heap()[5721065])];
    assert.equal(order.length, 118);
    assert.equal(heap()[5721048], 0);
    const names = Array.from({ length: 118 }, (_, index) => {
      const text = translate(index + 1);
      return { text: text.toString('hex'), key: normalize(text) };
    });
    const uniqueMjolnir = translate(94, 9).toString('hex');
    const pairs = [];
    for (let type = 1; type <= 118; ++type) pairs.push([type, type]);
    for (let index = 1; index < order.length; ++index)
      pairs.push([order[index - 1], order[index]], [order[index], order[index - 1]]);
    let seed = 0x52618cae;
    const random = () => (seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0);
    for (let sample = 0; sample < 128; ++sample)
      pairs.push([1 + random() % 118, 1 + random() % 118]);
    const comparisons = pairs.map(([first, second]) => ({
      first, second, less: Boolean(e.observe_inventory_compare(first, second)),
    }));
    const cachedCalls = original.calls.length;
    e.observe_inventory_order();
    assert.equal(original.calls.length, cachedCalls, 'Clean original cache must do no host work');
    assert.deepEqual([...heap().subarray(5721066, 5721184)], order);
    heap()[5721048] = 1;
    e.observe_inventory_order();
    assert.equal(heap()[5721048], 0);
    assert.deepEqual([...heap().subarray(5721066, 5721184)], order);
    observations.push({
      locale, expected: { order, names, uniqueMjolnir }, comparisons,
      originalWarnings: original.warnings, originalHostCalls: original.calls,
    });
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-inventory-type-order-'));
  const driver = 'tests/client/inventory-type-order-probe-driver.cpp';
  try {
    const env = { ...process.env };
    if (sdk) {
      env.EM_CACHE ??= path.join(root, 'build/client/emscripten-cache');
      env.EM_FROZEN_CACHE ??= '1';
    }
    const compiler = sdk ?? process.env.CXX ?? 'c++';
    const version = execute(compiler, ['--version'], env).trim();
    const toolchain = sdk ? await verifyProbeSdk(compiler, version, env) : null;
    const sanitizer = sanitize
      ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : [];
    const object = path.join(temporary, 'utf8proc.o');
    execute(sdk ?? process.env.CC ?? 'cc', [
      '-x', 'c', '-std=c99', '-O1', '-Wall', '-Wextra', '-Werror',
      '-DUTF8PROC_STATIC', ...sanitizer,
      ...(sanitize ? ['-fno-sanitize=pointer-overflow'] : []),
      '-c', 'client/third_party/utf8proc/utf8proc.c', '-o', object,
    ], env);
    const executable = path.join(temporary, sdk ? 'candidate.cjs' : 'candidate');
    execute(compiler, ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
      '-fno-exceptions', '-fno-rtti', '-DUTF8PROC_STATIC', '-Iclient',
      driver, ...inventoryTypeOrderSources, object, ...sanitizer,
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const output = execute(sdk ? process.execPath : executable,
      sdk ? [executable] : [], env).trimEnd().split('\n').map(line => JSON.parse(line));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, observation] of observations.entries()) {
      const { comparisons: matrix, ...candidate } = output[index];
      assert.equal(matrix.length, 118 * 118);
      observation.candidate = candidate;
      observation.matches = isDeepStrictEqual(observation.expected, candidate);
      if (!observation.matches) mismatches.push({ locale: observation.locale, kind: 'names-order' });
      for (const row of observation.comparisons) {
        row.candidate = matrix[(row.first - 1) * 118 + row.second - 1] === '1';
        if (row.less !== row.candidate)
          mismatches.push({ locale: observation.locale, kind: 'comparison', ...row });
      }
    }
    return {
      schema: 'client.inventory-type-order-differential/1', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion: version, toolchain, vendor,
      sanitizerPolicy: sanitize ? {
        cpp: 'address,undefined',
        unchangedUpstreamC: 'address,undefined except pointer-overflow during NULL sizing pass',
      } : null,
      caseCount: observations.reduce((count, row) =>
        count + row.expected.names.length + row.comparisons.length + 2, 0),
      observations, mismatches,
      candidateSources: await Promise.all([
        ...inventoryTypeOrderSources, 'client/ui/inventory_type_order.hpp', driver,
        'tools/client/recovery/inventory-type-order-probe.mjs',
        'tools/client/recovery/account-text-probe.mjs',
      ].map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Original functions execute unchanged with explicit browser-locale imports and captured stderr.',
        'Only key translation, normalization, sorting, comparator samples and dirty/cache behavior are observed.',
        'The candidate computes immutable per-type keys once per rebuild; original diagnostic repetition counts are not reproduced.',
        'No live locale switching, Inventory page lifecycle, search, rendering, input, network or authorization is accepted.',
        'No current server implementation supplies recovered inputs or behavior.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeInventoryTypeOrder({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`${report.caseCount} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
