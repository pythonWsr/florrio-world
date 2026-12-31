import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports } from './original-runner.mjs';
import { openTooltipQuantityOriginal, tooltipQuantitySources } from './tooltip-quantity-probe.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/grouped-quantity-probe-driver.cpp';
export const groupedQuantitySources = [
  'client/ui/grouped_quantity.cpp', ...tooltipQuantitySources.slice(1),
];
const hex = value => Buffer.from(value).toString('hex');
const templates = grouping => [grouping, '{0}', '{0}k', '{0}m', '{0}b'];
const bits = value => {
  const buffer = Buffer.alloc(8);
  buffer.writeDoubleLE(value);
  return buffer.readBigUInt64LE().toString();
};
const row = (quantity, changes = {}) => ({ bits: bits(quantity), capacity: 64, ...changes });

function scenarios() {
  const cases = [];
  const values = new Set([-Infinity, -Number.MAX_VALUE, -4294967295, -1001,
    -999, -1, -0.1, 0, Number.MIN_VALUE, 0.5, 1, 1.5, 4294967295,
    4294967296, 1e20, Number.MAX_VALUE, Infinity, NaN]);
  for (const base of [10, 16, 1000, 10000, 65536, 65537, 2147483648, 4294967295]) {
    for (const boundary of [base, base * base / 10, base * base,
      base * base * 10, base * base * base, base * base * base * 10])
      for (const delta of [-1, -0.5, 0, 0.5, 1]) values.add(boundary + delta);
  }
  const quantities = [...values, -0];
  for (const locale of ['en-US', 'ja-JP', 'pt-BR', 'ru-RU', 'vi-VN', 'zh-CN', 'zh-TW'])
    cases.push({ name: `embedded-${locale}`, locale, rows: quantities.map(value => row(value)) });
  for (const grouping of [
    '0', '000', '1', '2', '3', '10', '16', '1000', '10000', '65536', '65537',
    '2147483648', '4294967295', '4294967296', '18446744073709551615',
    '18446744073709551616', '9999999999999999999999999999999999999999',
    '000000000000000000000000000010tail', '10\0tail', '10\tmore',
    '', ' ', ' 10', '\t10', '+10', '-10', '1e3', '0x10', 'invalid',
  ]) {
    cases.push({ name: `grouping-${hex(grouping)}`, locale: 'en-US',
      rows: quantities.map((value, index) => row(value,
        index === 0 ? { templates: templates(grouping) } : {})) });
  }
  for (const capacity of [0, 1, 2, 3, 4, 31, 32, 63, 64, 65, 128, 4294967295])
    cases.push({ name: `capacity-${capacity}`, locale: 'en-US',
      rows: [-Infinity, -Number.MAX_VALUE, -1001, -0, 0, 1001, Number.MAX_VALUE,
        Infinity, NaN].map(value => row(value, { capacity })) });
  for (const template of [
    '', '{0}', 'before\0after{0}', '\0{0}', 'x'.repeat(62) + '\u00e9{0}',
    'x'.repeat(200) + '{0}', '{0}{0}', '100% {0}', '<c val="red">{0}</c>',
  ]) {
    cases.push({ name: `template-${hex(template)}`, locale: 'en-US',
      rows: [1, -1, 1001, -1001, 1000001, -1000001, 1000000001,
        Number.MAX_VALUE].map((value, index) => row(value, index === 0
        ? { templates: ['1000', template, template, template, template] } : {})) });
  }
  cases.push({ name: 'cached-grouping-live-suffix', locale: 'en-US', rows: [
    row(12, { templates: ['10', 'A{0}', 'B{0}', 'C{0}', 'D{0}'] }),
    row(12, { templates: ['100', 'L{0}', 'M{0}', 'N{0}', 'O{0}'] }),
    row(1234), row(-12),
  ] });
  cases.push({ name: 'deferred-initialization', locale: 'en-US', rows: [
    row(12, { capacity: 0, templates: templates('10') }),
    row(12, { capacity: 1 }),
    row(-12, { capacity: 2 }),
    row(12, { templates: templates('100') }),
    row(12, { templates: templates('10') }),
  ] });
  cases.push({ name: 'negative-zero-bits', locale: 'en-US', rows: [
    row(0, { bits: '9223372036854775808' }),
    row(0, { bits: '18444492273895866368' }),
    row(0, { bits: '9221120237041090561' }),
  ] });
  return cases;
}

function execute(command, args, env, input) {
  const result = spawnSync(command, args, { cwd: root, env,
    stdio: [input ?? 'ignore', 'pipe', 'pipe'],
    encoding: 'utf8', maxBuffer: 32 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function serialize(cases) {
  return cases.flatMap(item => [
    `${item.locale.replaceAll('-', '_')} ${item.rows.length}`,
    ...item.rows.map(value => [Number(!!value.templates), value.capacity, value.bits,
      ...(value.templates ?? []).map(text => `+${hex(text)}`)].join(' ')),
  ]).join('\n') + '\n';
}

export async function probeGroupedQuantity({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = addFunctionExports(wasm, {
    observe_assign: 415, observe_quantity: 637, observe_key: 399, observe_translate: 383,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const cases = scenarios(), observations = [], hostCalls = [];
  for (const item of cases) {
    const original = await openTooltipQuantityOriginal(module, item.locale, { includeGroup3: true });
    const output = original.allocate(512);
    for (const [index, value] of item.rows.entries()) {
      if (value.templates) original.updateTemplates(value.templates);
      const input = Buffer.alloc(8);
      input.writeBigUInt64LE(BigInt(value.bits));
      original.heap().fill(0xa5, output, output + 512);
      original.e.observe_quantity(output, value.capacity, input.readDoubleLE());
      observations.push({ name: item.name, frame: index, bits: value.bits,
        capacity: value.capacity, expected: Buffer.from(original.heap().subarray(
          output, output + Math.min(value.capacity, 384) + 8)).toString('hex') });
    }
    hostCalls.push({ name: item.name, calls: original.calls, warnings: original.warnings });
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-grouped-quantity-'));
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
      driver, ...groupedQuantitySources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const libc = JSON.parse(execute(sdk ? process.execPath : executable,
      sdk ? [executable, '--libc-probe'] : ['--libc-probe'], env));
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
    for (const [index, value] of observations.entries()) {
      value.candidate = candidate[index];
      value.matches = value.expected === value.candidate;
      if (!value.matches) mismatches.push(index);
    }
    // Keep raw differences visible: Darwin libc discards a negative NaN's sign.
    const hostLibcDifferences = mismatches.filter(index => {
      const value = observations[index];
      if (sdk || libc.negativeNan !== 'nan' ||
          value.name !== 'negative-zero-bits' || value.frame !== 1) return false;
      const expected = Buffer.from(value.expected, 'hex');
      return expected.subarray(0, 6).equals(Buffer.from('-nanb\0')) &&
        Buffer.concat([expected.subarray(1), Buffer.from([0xa5])])
          .equals(Buffer.from(value.candidate, 'hex'));
    }).map(index => ({ index, reason: 'host-libc-negative-NaN-sign',
      calibration: libc.negativeNan }));
    const unexplainedMismatches = mismatches.filter(index =>
      !hostLibcDifferences.some(value => value.index === index));
    return {
      schema: 'client.grouped-quantity-differential/1', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain, libc, cases, observations, mismatches,
      hostLibcDifferences, unexplainedMismatches, hostCalls,
      candidateSources: await Promise.all([...groupedQuantitySources, driver,
        'client/ui/grouped_quantity.hpp', 'tools/client/recovery/grouped-quantity-probe.mjs',
        'tools/client/recovery/tooltip-quantity-probe.mjs',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: unexplainedMismatches.length ? 'mismatched' : hostLibcDifferences.length
        ? 'local-differential-host-libc-difference' : 'local-differential-passed',
      limitations: [
        'Whole original f637 and its translation/parser/printf/fmod functions execute unchanged.',
        'Only exports are added; original code and data sections remain unchanged.',
        'Custom cases supply owned template string views in the initialized original locale table.',
        'Output bytes, NUL termination, untouched tail and zero-capacity behavior compare exactly.',
        'A calibrated native-libc negative-NaN spelling difference is retained, not normalized away.',
        'Card badge value ownership, drawing, surfaces and complete Inventory page remain unaccepted.',
        'No server source, external request, authorization or gameplay supplies semantics.',
      ],
    };
  } finally { await fs.rm(temporary, { recursive: true, force: true }); }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeGroupedQuantity({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), `${JSON.stringify(report, null, 2)}\n`,
    { flag: 'wx' });
  console.log(`${report.observations.length} outputs; ${report.mismatches.length} raw mismatches; ` +
    `${report.hostLibcDifferences.length} calibrated host-libc differences; ` +
    `${report.unexplainedMismatches.length} unexplained mismatches`);
  process.exitCode = report.unexplainedMismatches.length ? 1 : 0;
}
