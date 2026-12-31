import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports } from './original-runner.mjs';
import { openAccountTextOriginal } from './account-text-probe.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';
import { verifyUtf8procSources } from './text-normalization-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = [
  'client/ui/inventory_search.cpp', 'client/core/text_normalization.cpp',
  'client/core/localization.cpp', 'client/core/localization_format.cpp',
  'client/core/localization_data.cpp', 'client/core/content_keys.cpp',
  'client/core/numeric_format.cpp',
];
const locales = ['en-US', 'ja-JP', 'pt-BR', 'ru-RU', 'vi-VN', 'zh-CN', 'zh-TW'];
const descriptorCount = 119 * 10;

function execute(command, args, env, input) {
  const run = spawnSync(command, args, {
    cwd: root, env, input, encoding: 'utf8', maxBuffer: 32 * 1024 * 1024,
  });
  assert.equal(run.status, 0, run.stderr || run.error?.message);
  assert.equal(run.stderr, '');
  return run.stdout;
}

function rawQueries() {
  return [
    '', ' ', ' \t\r\n\f', '\v', 'BASIC', 'b a s i c', 'UnIqUe RoSe',
    'mjolnir', 'Mj\u00f6lnir', 'FRAGMENT', 'cr\u00e8me', 'i', 'I',
    '\u0130', '\u00df', 'SS', '\u212a', '\u212b', '\uff32\uff2f\uff33\uff25',
    'mythic', 'super', 'eternal', 'common', 'square', 'flower', 'rose',
    'le', 'fragmentfragment', 'roseuniquerose', 'a\0b', '\0',
    '\u200b\u00ad\u200d', '\u00a0', '\u3000', '\u0301', '\r\n',
    '\u30ed\u30fc\u30ba', '\u73ab\u7470', '\u65b9', '\u043a\u0430\u043c\u0435\u043d\u044c',
    '\u0111\u00e1', '\ud83d\ude00', '!', '<', '>', '/', ':', '-',
    Buffer.from([255]), Buffer.from([0xed, 0xa0, 0x80]),
    'x'.repeat(128),
  ].map(value => Buffer.from(value));
}

export async function probeInventorySearch({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const vendor = await verifyUtf8procSources();
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  const js = await fs.readFile(path.join(root, 'reference/52618cae/client.js'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_assign: 415, observe_search: 557, observe_normalize: 760,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const observations = [];
  const inputs = [];
  for (const locale of locales) {
    const original = await openAccountTextOriginal(module, locale, { captureStderr: true });
    const { e, heap, view, get, allocate, assign } = original;
    assert.equal(heap()[444627], 0, 'The original joins names with NUL, not space');
    assert(heap().subarray(5669920, 5684200).every(byte => byte === 0),
      'Original constructors initialize this cache to the observed zero state');
    const descriptor = allocate(2), normalized = allocate(4);
    const normalize = bytes => {
      const at = allocate(bytes.length);
      heap().set(bytes, at);
      view().setUint32(normalized, 0, true);
      const length = e.observe_normalize(at, bytes.length, normalized);
      e.Pf(at);
      if (length < 0) return Buffer.alloc(0);
      const output = get(normalized);
      // This is the five-byte predicate confirmed in the root query preparation;
      // the whole root is not executed by this isolated f557 probe.
      const value = Buffer.from(heap().subarray(output, output + length))
        .filter(byte => ![9, 10, 12, 13, 32].includes(byte));
      e.Pf(output);
      return value;
    };
    const search = (type, rarity) => {
      view().setUint16(descriptor, type | rarity << 8, true);
      return Boolean(e.observe_search(descriptor));
    };
    assign(5669052, '');
    const callsBeforeEmpty = original.calls.length;
    for (let type = 0; type <= 118; ++type)
      for (let rarity = 0; rarity < 10; ++rarity) assert(search(type, rarity));
    assert.equal(original.calls.length, callsBeforeEmpty);
    assert(heap().subarray(5669920, 5684200).every(byte => byte === 0));
    assign(5669052, '!');
    const texts = [];
    for (let type = 0; type <= 118; ++type) {
      for (let rarity = 0; rarity < 10; ++rarity) {
        search(type, rarity);
        const at = 5669920 + type * 120 + rarity * 12;
        const allocated = (heap()[at + 11] & 128) !== 0;
        const begin = allocated ? get(at) : at;
        const length = allocated ? get(at + 4) : heap()[at + 11];
        texts.push(Buffer.from(heap().subarray(begin, begin + length)).toString('hex'));
      }
    }
    const queries = rawQueries();
    // Include byte substrings across each localized descriptor's assembled text.
    // They are explicit query inputs, not expected-value construction.
    for (const index of [0, 10, 19, 49, 50, 59, 939, 940, 949, 1189]) {
      const text = Buffer.from(texts[index], 'hex');
      queries.push(text.subarray(0, 8), text.subarray(Math.max(0, text.length - 8)));
    }
    const normalizedQueries = [];
    let matches = '';
    for (const query of queries) {
      const value = normalize(query);
      normalizedQueries.push(value.toString('hex'));
      assign(5669052, value);
      for (let type = 0; type <= 118; ++type)
        for (let rarity = 0; rarity < 10; ++rarity)
          matches += Number(search(type, rarity));
    }
    observations.push({
      locale, queryInputs: queries.map(query => query.toString('hex')),
      expected: { texts, queries: normalizedQueries, matches },
      originalWarnings: original.warnings, originalHostCalls: original.calls,
    });
    inputs.push(`${locale.replaceAll('-', '_')} ${queries.length}\n${
      queries.map(query => query.toString('hex') || '-').join('\n')}\n`);
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-inventory-search-'));
  const driver = 'tests/client/inventory-search-probe-driver.cpp';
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
      driver, ...sources, object, ...sanitizer,
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const output = execute(sdk ? process.execPath : executable,
      sdk ? [executable] : [], env, inputs.join(''))
      .trimEnd().split('\n').map(line => JSON.parse(line));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    let mismatchCount = 0;
    for (const [index, observation] of observations.entries()) {
      const candidate = output[index];
      assert.equal(candidate.texts.length, descriptorCount);
      assert.equal(candidate.matches.length, observation.expected.matches.length);
      observation.candidate = candidate;
      for (const field of ['texts', 'queries', 'matches']) {
        const expected = observation.expected[field];
        for (let item = 0; item < expected.length; ++item)
          if (expected[item] !== candidate[field][item]) {
            ++mismatchCount;
            if (mismatches.length < 32)
              mismatches.push({ locale: observation.locale, field, index: item,
                expected: expected[item], candidate: candidate[field][item] });
          }
      }
    }
    return {
      schema: 'client.inventory-search-differential/1', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA, transformation: patched.transformation,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion: version, toolchain, vendor,
      sanitizerPolicy: sanitize ? {
        cpp: 'address,undefined',
        unchangedUpstreamC: 'address,undefined except pointer-overflow during NULL sizing pass',
      } : null,
      descriptorCount,
      caseCount: observations.reduce((count, row) => count + descriptorCount +
        row.expected.queries.length + row.expected.matches.length, 0),
      observations, mismatchCount, mismatches,
      candidateSources: await Promise.all([
        ...sources, 'client/ui/inventory_search.hpp', driver,
        'tools/client/recovery/inventory-search-probe.mjs',
        'tools/client/recovery/account-text-probe.mjs',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: mismatchCount ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Whole f557 executes unchanged with each descriptor and a declared normalized query.',
        'Query preparation uses original f760 plus the statically confirmed five-byte erasure predicate; the complete root is not executed.',
        'The raw zero cache agrees with original constructor initialization; unrelated global constructors do not execute.',
        'Original stderr is captured, not reproduced as a candidate logging interface.',
        'Inventory page lifecycle, ownership reconciliation, cell measurement, rendering and input remain separate.',
        'No current server implementation, live credentials, external request or gameplay is used.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeInventorySearch({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`${report.caseCount} cases; ${report.mismatchCount} mismatches`);
  process.exitCode = report.mismatchCount ? 1 : 0;
}
