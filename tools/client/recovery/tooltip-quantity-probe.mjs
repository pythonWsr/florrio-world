import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { openAccountTextOriginal } from './account-text-probe.mjs';
import { addFunctionExports } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/tooltip-quantity-probe-driver.cpp';
export const tooltipQuantitySources = [
  'client/ui/tooltip_quantity.cpp', 'client/core/localization.cpp',
  'client/core/localization_format.cpp', 'client/core/localization_data.cpp',
  'client/core/content_keys.cpp', 'client/core/numeric_format.cpp',
];
const keys = [
  ['Grouping', 81604770792n], ['Group0', 73014867065n],
  ['Group1', 73014866487n], ['Group2', 73014865552n],
];
const hex = value => Buffer.from(value).toString('hex');
const plain = grouping => [grouping, '{0}', '{0}k', '{0}m'];

function scenarios() {
  const cases = [];
  const boundaries = new Set([
    -2147483648, -2147483647, -1000000, -1, 0, 1, 2, 9, 10, 11, 99, 100,
    101, 999, 1000, 1001, 1049, 1050, 1051, 9949, 9950, 9999, 10000, 10001,
    99999, 100000, 999999, 1000000, 1000001, 99999999, 100000000, 100000001,
    2147483646, 2147483647,
  ]);
  for (const base of [10, 16, 1000, 10000, 46340, 46341, 65535, 65537, 70000]) {
    for (const boundary of [base, (Math.imul(base, base) | 0), Math.imul(base, 10)])
      for (const delta of [-1, 0, 1])
        if (Number.isInteger(boundary + delta) &&
            boundary + delta >= -2147483648 && boundary + delta <= 2147483647)
          boundaries.add(boundary + delta);
  }
  let seed = 0x52618cae;
  for (let index = 0; index < 128; ++index) {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    boundaries.add(seed | 0);
  }
  const quantities = [...boundaries];
  for (const locale of ['en-US', 'ja-JP', 'pt-BR', 'ru-RU', 'vi-VN', 'zh-CN', 'zh-TW'])
    cases.push({ name: `embedded-${locale}`, locale,
      rows: quantities.map(quantity => ({ quantity })) });
  for (const grouping of [
    '10', '16', '000010tail', '10\0tail', '10\tmore', '00000000000000000010',
    '', ' ', ' 10', '\t10', '+10', '-10', '1e3', '0x10', 'invalid',
    '4294967296', '999999999999999999999999999999999999999999',
    '46340', '46341', '65535', '65537', '70000',
    '2147483647', '2147483649', '4294967295',
  ]) {
    // The 0x prefix parses as zero and reaches division-by-zero for nonnegative
    // values. It is retained in the dedicated nonreturn cases below.
    if (grouping === '0x10') continue;
    cases.push({ name: `custom-${hex(grouping)}`, locale: 'en-US',
      rows: quantities.map((quantity, index) => ({
        quantity, ...(index === 0 ? { templates: plain(grouping) } : {}),
      })) });
  }
  for (const template of [
    'x'.repeat(30) + '{0}', 'x'.repeat(31) + '{0}', 'x'.repeat(32) + '{0}',
    'x'.repeat(30) + '\u00e9{0}', 'before\0after{0}',
    '<c val="red">{0}</c>', '{0:raw}',
  ]) {
    cases.push({ name: `bounded-${hex(template)}`, locale: 'en-US',
      rows: [-2147483648, 1, 1001, 10000, 1000000, 2147483647].map(
        (quantity, index) => ({ quantity, ...(index === 0
          ? { templates: ['1000', template, template, template] } : {}) })) });
  }
  cases.push({ name: 'cached-grouping-current-suffix', locale: 'en-US', rows: [
    { quantity: 12, templates: ['10', 'A{0}', 'B{0}', 'C{0}'] },
    { quantity: 12, templates: ['100', 'X{0}', 'Y{0}', 'Z{0}'] },
    { quantity: 1234, templates: ['invalid', 'L{0}', 'M{0}', 'N{0}'] },
    { quantity: 12 },
  ] });
  return cases;
}

export async function openTooltipQuantityOriginal(
  module, locale, { measurement = null, includeGroup3 = false } = {},
) {
  const original = await openAccountTextOriginal(module, locale,
    { captureStderr: true, measurement });
  const { e, heap, view, get, allocate } = original;
  const scratch = allocate(8), output = allocate(32);
  const identifiers = (includeGroup3
    ? [...keys, ['Group3', 73014865166n]] : keys).map(([, value]) => e.observe_key(value));
  e.observe_translate(scratch, identifiers[0], 0n, 1);
  assert.equal(heap()[6485068], 1);
  const table = get(6485064);
  assert(table > 0 && table + Math.max(...identifiers) * 12 + 12 <= heap().length);
  const update = templates => {
    for (const [index, text] of templates.entries()) {
      const value = Buffer.from(text);
      const at = allocate(value.length || 1);
      heap().set(value, at);
      const entry = table + identifiers[index] * 12;
      view().setUint32(entry, at, true);
      view().setUint32(entry + 4, value.length, true);
      heap()[entry + 8] = 1;
    }
  };
  const observe = row => {
    if (row.templates) update(row.templates);
    heap().fill(0xa5, output, output + 32);
    e.observe_quantity(output, row.quantity);
    return Buffer.from(heap().subarray(output, output + 32)).toString('hex');
  };
  return { ...original, observe, updateTemplates: update };
}

function execute(command, args, env, stdin) {
  const result = spawnSync(command, args, { cwd: root, env,
    stdio: [stdin ?? 'ignore', 'pipe', 'pipe'],
    encoding: 'utf8', maxBuffer: 16 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function serialize(cases) {
  return cases.flatMap(item => [
    `${item.locale.replaceAll('-', '_')} ${item.rows.length}`,
    ...item.rows.map(row => [Number(!!row.templates), row.quantity,
      ...(row.templates ?? []).map(value => `+${hex(value)}`)].join(' ')),
  ]).join('\n') + '\n';
}

export async function probeTooltipQuantity({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = addFunctionExports(wasm, {
    observe_assign: 415, observe_quantity: 1264, observe_key: 399,
    observe_translate: 383,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const cases = scenarios(), observations = [], hostCalls = [];
  for (const item of cases) {
    const original = await openTooltipQuantityOriginal(module, item.locale);
    for (const [index, row] of item.rows.entries())
      observations.push({ name: item.name, frame: index, quantity: row.quantity,
        expected: original.observe(row) });
    hostCalls.push({ name: item.name, calls: original.calls, warnings: original.warnings });
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-tooltip-quantity-'));
  try {
    const env = { ...process.env };
    if (sdk) {
      env.EM_CACHE ??= path.join(root, 'build/client/emscripten-cache');
      env.EM_FROZEN_CACHE ??= '1';
    }
    const compiler = sdk ?? process.env.CXX ?? 'c++';
    const compilerVersion = execute(compiler, ['--version'], env).trim();
    const toolchain = sdk ? await verifyProbeSdk(compiler, compilerVersion, env) : null;
    const executable = path.join(temporary, sdk ? 'candidate.cjs' : 'candidate');
    execute(compiler, ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
      '-fno-exceptions', '-fno-rtti', '-fno-fast-math', '-ffp-contract=off', '-Iclient',
      driver, ...tooltipQuantitySources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const inputPath = path.join(temporary, 'cases.txt');
    await fs.writeFile(inputPath, serialize(cases));
    const input = await fs.open(inputPath, 'r');
    let candidate;
    try {
      candidate = execute(sdk ? process.execPath : executable, sdk ? [executable] : [],
        env, input.fd).trimEnd().split('\n').map(JSON.parse);
    } finally { await input.close(); }
    assert.equal(candidate.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = candidate[index];
      row.matches = row.expected === row.candidate;
      if (!row.matches) mismatches.push(index);
    }
    const fatal = [];
    for (const [grouping, quantity] of [
      ['0', 0], ['000', 1], ['0x10', 10], ['65536', 65536],
      ['2147483648', 0],
    ]) {
      const original = await openTooltipQuantityOriginal(module, 'en-US');
      assert.throws(() => original.observe({ quantity, templates: plain(grouping) }),
        WebAssembly.RuntimeError, `Expected division trap for grouping ${grouping}`);
      const item = { locale: 'en-US', rows: [{ quantity, templates: plain(grouping) }] };
      const result = spawnSync(sdk ? process.execPath : executable,
        sdk ? [executable] : [], { cwd: root, env, input: serialize([item]),
          encoding: 'utf8', maxBuffer: 1024 * 1024 });
      assert(!result.error, result.error?.message);
      assert(result.signal || result.status !== 0);
      assert.equal(result.stdout, '');
      if (sdk) assert.match(result.stderr, /RuntimeError: unreachable/);
      fatal.push({ grouping, quantity, original: 'wasm-integer-division-trap',
        candidate: { signal: result.signal, status: result.status } });
    }
    return {
      schema: 'client.tooltip-quantity-differential/1', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain, cases, observations, mismatches, fatal, hostCalls,
      candidateSources: await Promise.all([...tooltipQuantitySources, driver,
        'client/ui/tooltip_quantity.hpp', 'tools/client/recovery/tooltip-quantity-probe.mjs',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Whole original f1264 and its original translation/parser/printf functions execute unchanged.',
        'Custom cases supply owned template string views in the initialized original locale table.',
        'All 32 output bytes compare, including NUL termination and untouched sentinel bytes.',
        'Natural startup, language restart, card/tooltip drawing and page ownership remain unaccepted.',
        'No server source, external request, authorization or gameplay supplies semantics.',
      ],
    };
  } finally { await fs.rm(temporary, { recursive: true, force: true }); }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeTooltipQuantity({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), `${JSON.stringify(report, null, 2)}\n`,
    { flag: 'wx' });
  console.log(`${report.observations.length} outputs; ${report.mismatches.length} mismatches; ` +
    `${report.fatal.length} matching nonreturn cases`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
