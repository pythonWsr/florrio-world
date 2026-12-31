import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports, sections } from './original-runner.mjs';
import { Reader } from './wasm-inventory.mjs';
import { openTooltipQuantityOriginal, tooltipQuantitySources } from './tooltip-quantity-probe.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const source = 'client/ui/petal_card_quantity.cpp';
const driver = 'tests/client/petal-card-quantity-probe-driver.cpp';
const slices = [
  { role: 'format-and-update', begin: 0x4c110, end: 0x4c173 },
  { role: 'placement-operands', begin: 0x4c177, end: 0x4c198 },
];
const hex = value => Buffer.from(value).toString('hex');

function leb(value) {
  const result = [];
  do {
    const byte = value % 128;
    value = Math.floor(value / 128);
    result.push(byte | (value ? 128 : 0));
  } while (value);
  return Buffer.from(result);
}

function instrument(wasm) {
  const inventory = sections(wasm);
  const functions = inventory.find(row => row.id === 3);
  const code = inventory.find(row => row.id === 10);
  const typeReader = new Reader(wasm, functions.payload, functions.end);
  const count = typeReader.unsigned(), typesBegin = typeReader.offset;
  const types = Array.from({ length: count }, () => typeReader.unsigned());
  typeReader.done();
  const reader = new Reader(wasm, code.payload, code.end);
  assert.equal(reader.unsigned(), count);
  const bodiesBegin = reader.offset, identities = [];
  let locals;
  for (let index = 0; index < count; ++index) {
    const length = reader.unsigned(), begin = reader.offset;
    reader.take(length);
    identities.push(sha256(wasm.subarray(begin, begin + length)));
    if (index + 362 !== 533) continue;
    const body = new Reader(wasm, begin, begin + length);
    body.vector(item => [item.unsigned(), item.byte()]);
    locals = wasm.subarray(begin, body.offset);
    for (const slice of slices)
      assert(slice.begin >= body.offset && slice.end < begin + length);
  }
  reader.done();
  assert(locals);
  // Observation-only setup: declare scratch and the live quantity/side inputs
  // normally held in the enclosing renderer's locals.
  const setup = Buffer.from([
    0x20, 3, 0x21, 4,
    0x20, 0, 0x28, 2, 96, 0x21, 6,
    0x20, 0, 0x28, 2, 100, 0x21, 5,
    0x20, 0, 0x2a, 2, 4, 0x21, 18,
  ]);
  // Save the original placement operands without calling the drawing owner.
  const observe = Buffer.from([
    0x21, 19, 0x21, 20, 0x21, 21,
    0x20, 4, 0x20, 21, 0x38, 2, 0,
    0x20, 4, 0x20, 20, 0x38, 2, 4,
    0x20, 4, 0x20, 19, 0x38, 2, 8, 0x0b,
  ]);
  const bytes = slices.map(row => wasm.subarray(row.begin, row.end));
  assert.equal(bytes[0].subarray(-4).toString('hex'), '109b040b');
  assert.equal(bytes[1].subarray(-5).toString('hex'), '43db0fc93e');
  const body = Buffer.concat([locals, setup, ...bytes, observe]);
  const replacements = new Map([
    [3, Buffer.concat([leb(count + 1), wasm.subarray(typesBegin, functions.end),
      leb(types[533 - 362])])],
    [10, Buffer.concat([leb(count + 1), wasm.subarray(bodiesBegin, code.end),
      leb(body.length), body])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(row => {
    const payload = replacements.get(row.id);
    return payload ? Buffer.concat([Buffer.from([row.id]), leb(payload.length), payload])
      : wasm.subarray(row.start, row.end);
  })]);
  const patched = addFunctionExports(appended, {
    observe_label: 362 + count, observe_assign: 415,
    observe_quantity: 1264, observe_key: 399, observe_translate: 383,
  });
  assert(WebAssembly.validate(patched.bytes));
  const after = sections(patched.bytes);
  const preservedSections = inventory.filter(row => ![3, 7, 10].includes(row.id))
    .map(row => {
      const next = after.find(item => item.id === row.id);
      const digest = sha256(wasm.subarray(row.start, row.end));
      assert.equal(sha256(patched.bytes.subarray(next.start, next.end)), digest);
      return { section: row.id, sha256: digest };
    });
  const updated = after.find(row => row.id === 10);
  const verifier = new Reader(patched.bytes, updated.payload, updated.end);
  assert.equal(verifier.unsigned(), count + 1);
  for (const digest of identities)
    assert.equal(sha256(verifier.take(verifier.unsigned())), digest);
  assert.deepEqual(verifier.take(verifier.unsigned()), body);
  verifier.done();
  return { bytes: patched.bytes, transformation: {
    kind: 'append-original-petal-card-quantity-slices',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(identities.join('\n'))),
    preservedSections, slices: slices.map((row, index) => ({
      ...row, sha256: sha256(bytes[index]),
    })),
    observationSetup: setup.toString('hex'), observationSuffix: observe.toString('hex'),
    limitations: 'Explicit local/scratch inputs and result stores; no branch or original arithmetic is rewritten.',
    instrumentedSha256: sha256(patched.bytes),
  } };
}

function bits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
}

function scenarios() {
  const cases = [];
  const row = changes => ({
    quantity: 1, secondary: 0, side: bits(70), font: bits(16),
    cached: true, drawCached: true, initial: hex('stale'), ...changes,
  });
  for (const locale of ['en-US', 'ja-JP', 'pt-BR', 'ru-RU', 'vi-VN', 'zh-CN', 'zh-TW']) {
    const rows = [];
    for (const quantity of [-2147483648, -1000000, -1, 0, 1, 2, 9, 10, 99, 999,
      1000, 1001, 1049, 1050, 1051, 9949, 9950, 9999, 10000, 10001, 99999,
      100000, 999999, 1000000, 1000001, 99999999, 2147483646, 2147483647])
      for (const secondary of [-2147483648, -1, 0, 1, 2, 999, 1001, 1000000, 2147483647])
        rows.push(row({ quantity, secondary }));
    cases.push({ name: `embedded-${locale}`, locale, rows });
  }
  const cacheRows = [];
  for (const [quantity, secondary, result] of [
    [1, 0, 'x1'], [1001, 0, 'x1.0k'], [1, 1001, '1/1.0k'], [-1, 2, '-1/2'],
  ])
    for (const initial of [result, 'x'.repeat(result.length), '', `${result}\0extra`])
      for (const cached of [false, true])
        for (const drawCached of [false, true])
          cacheRows.push(row({ quantity, secondary, initial: hex(initial), cached, drawCached }));
  cases.push({ name: 'independent-cache-gates', locale: 'en-US', rows: cacheRows });
  const placementRows = [];
  for (const side of [-Infinity, -1e30, -140, -1, -0, 0, Number.MIN_VALUE,
    1, 16.000001, 69.99999, 70, 70.00001, 140, 1e30, Infinity, NaN])
    for (const font of [-Infinity, -0, 0, 16, Infinity, NaN])
      placementRows.push(row({ side: bits(side), font: bits(font), initial: hex('x1') }));
  cases.push({ name: 'placement-and-font-retention', locale: 'en-US', rows: placementRows });
  for (const template of [
    '', '{0}', 'before\0after{0}', '\0{0}', 'x'.repeat(30) + '\u00e9{0}',
    'x'.repeat(31) + '{0}', 'x'.repeat(64) + '{0}', '100% {0}',
  ])
    cases.push({ name: `prefix-${hex(template)}`, locale: 'en-US',
      rows: [-2147483648, 0, 1, 1001, 1000000, 2147483647].flatMap(
        (quantity, index) => [row({ quantity, secondary: 0,
          ...(index === 0 ? { templates: ['1000', template, template, template] } : {}) }),
        row({ quantity, secondary: 1001 })]) });
  cases.push({ name: 'cached-grouping-current-suffix', locale: 'en-US', rows: [
    row({ quantity: 12, secondary: 13, templates: ['10', 'A{0}', 'B{0}', 'C{0}'] }),
    row({ quantity: 12, secondary: 13, templates: ['100', 'X{0}', 'Y{0}', 'Z{0}'] }),
    row({ quantity: 1234, secondary: -1, templates: ['invalid', 'L{0}', 'M{0}', 'N{0}'] }),
    row({ quantity: 12, secondary: 13 }),
  ] });
  return cases;
}

async function open(module, locale) {
  const original = await openTooltipQuantityOriginal(module, locale);
  const { e, heap, view, get, allocate, assign } = original;
  const state = allocate(256), scratch = allocate(688);
  const observe = row => {
    if (row.templates) original.updateTemplates(row.templates);
    assign(state + 124, Buffer.from(row.initial, 'hex'));
    heap()[state + 108] = Number(row.cached);
    heap()[state + 120] = Number(row.drawCached);
    view().setUint32(state + 148, row.font, true);
    view().setUint32(state + 4, row.side, true);
    view().setInt32(state + 96, row.quantity, true);
    view().setInt32(state + 100, row.secondary, true);
    e.observe_label(state, 0, 0, scratch);
    const allocated = (heap()[state + 135] & 128) !== 0;
    const at = allocated ? get(state + 124) : state + 124;
    const length = allocated ? get(state + 128) : heap()[state + 135];
    return [Buffer.from(heap().subarray(at, at + length)).toString('hex'),
      heap()[state + 108], heap()[state + 120], get(state + 148),
      get(scratch), get(scratch + 4), get(scratch + 8)];
  };
  return { ...original, observe };
}

function execute(command, args, env, stdin) {
  const result = spawnSync(command, args, { cwd: root, env,
    stdio: [stdin ?? 'ignore', 'pipe', 'pipe'],
    encoding: 'utf8', maxBuffer: 16 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function matches(expected, candidate) {
  return expected.every((value, index) => value === candidate[index] ||
    (index >= 4 && (value & 0x7fffffff) > 0x7f800000 &&
      (candidate[index] & 0x7fffffff) > 0x7f800000));
}

export async function probePetalCardQuantity({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = instrument(wasm), module = await WebAssembly.compile(patched.bytes);
  const cases = scenarios(), observations = [], hostCalls = [];
  for (const item of cases) {
    const original = await open(module, item.locale);
    for (const [frame, row] of item.rows.entries())
      observations.push({ name: item.name, frame, expected: original.observe(row) });
    hostCalls.push({ name: item.name, calls: original.calls, warnings: original.warnings });
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-petal-card-quantity-'));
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
      driver, source, 'client/render/text_measurement.cpp', ...tooltipQuantitySources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const inputPath = path.join(temporary, 'cases.txt');
    await fs.writeFile(inputPath, cases.flatMap(item => [
      `${item.locale.replaceAll('-', '_')} ${item.rows.length}`,
      ...item.rows.map(row => [Number(!!row.templates), row.quantity, row.secondary,
        row.side, row.font, Number(row.cached), Number(row.drawCached), `+${row.initial}`,
        ...(row.templates ?? []).map(value => `+${hex(value)}`)].join(' ')),
    ]).join('\n') + '\n');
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
      row.matches = matches(row.expected, row.candidate);
      if (!row.matches) mismatches.push(index);
    }
    return {
      schema: 'client.petal-card-quantity-differential/1', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain, cases, observations, mismatches, hostCalls,
      candidateSources: await Promise.all([
        source, 'client/ui/petal_card_quantity.hpp', 'client/render/text_measurement.cpp',
        ...tooltipQuantitySources, driver, 'tools/client/recovery/petal-card-quantity-probe.mjs',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Original composition and placement operand slices execute, including whole original f1264/f539.',
        'The enclosing quantity visibility/alpha branch, live rereads, f987 transforms and drawing do not execute.',
        'Width and draw cache flags are declared independent inputs; final text bytes, flags and font compare.',
        'Placement float bits compare exactly except equivalent NaN payloads.',
        'No server source, external request, authorization or gameplay supplies semantics.',
      ],
    };
  } finally { await fs.rm(temporary, { recursive: true, force: true }); }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probePetalCardQuantity({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), `${JSON.stringify(report, null, 2)}\n`,
    { flag: 'wx' });
  console.log(`${report.observations.length} labels; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
