import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports, sections } from './original-runner.mjs';
import { Reader } from './wasm-inventory.mjs';
import { openTooltipQuantityOriginal, tooltipQuantitySources } from './tooltip-quantity-probe.mjs';
import { canonicalCommands, measuredTextDrawSources } from './measured-text-draw-probe.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const source = 'client/ui/petal_card_quantity_renderer.cpp';
const driver = 'tests/client/petal-card-quantity-renderer-probe-driver.cpp';
export const petalCardQuantityRendererSources = [
  source, 'client/ui/petal_card.cpp', 'client/ui/petal_card_title.cpp',
  'client/ui/petal_card_motion.cpp', 'client/ui/petal_card_quantity.cpp',
  'client/ui/rotated_text.cpp', ...measuredTextDrawSources, ...tooltipQuantitySources,
].filter((file, index, files) => files.indexOf(file) === index);
const slice = { function: 533, begin: 0x4bff8, end: 0x4c1d2 };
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
    if (index + 362 !== slice.function) continue;
    const body = new Reader(wasm, begin, begin + length);
    body.vector(item => [item.unsigned(), item.byte()]);
    locals = wasm.subarray(begin, body.offset);
    assert(slice.begin >= body.offset && slice.end < begin + length);
  }
  assert(locals);
  const originalSlice = wasm.subarray(slice.begin, slice.end);
  assert.equal(originalSlice.subarray(-4).toString('hex'), '1086030b');
  // Only the enclosing renderer's scratch-owner local needs setup.
  const setup = Buffer.from([0x20, 3, 0x21, 4]);
  const body = Buffer.concat([locals, setup, originalSlice, Buffer.from([0x0b])]);
  const replacements = new Map([
    [3, Buffer.concat([leb(count + 1), wasm.subarray(typesBegin, functions.end),
      leb(types[slice.function - 362])])],
    [10, Buffer.concat([leb(count + 1), wasm.subarray(bodiesBegin, code.end),
      leb(body.length), body])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(row => {
    const payload = replacements.get(row.id);
    return payload ? Buffer.concat([Buffer.from([row.id]), leb(payload.length), payload])
      : wasm.subarray(row.start, row.end);
  })]);
  const patched = addFunctionExports(appended, {
    observe_quantity_draw: 362 + count, observe_assign: 415, observe_measure: 389,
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
    kind: 'append-whole-original-quantity-motion-format-draw-restore-slice',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(identities.join('\n'))),
    preservedSections, slice: { ...slice, sha256: sha256(originalSlice) },
    observationSetup: setup.toString('hex'),
    instrumentedSha256: sha256(patched.bytes),
  } };
}

function bits(value, size = 4) {
  const bytes = Buffer.alloc(size);
  if (size === 4) {
    bytes.writeFloatLE(value);
    return bytes.readUInt32LE();
  }
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString();
}

function number(value, size = 4) {
  const bytes = Buffer.alloc(size);
  if (size === 4) {
    bytes.writeUInt32LE(value);
    return bytes.readFloatLE();
  }
  bytes.writeBigUInt64LE(BigInt(value));
  return bytes.readDoubleLE();
}

function scenarios() {
  const cases = [];
  const frame = changes => ({
    quantity: 1001, secondary: 0, side: bits(70), alpha: bits(0.75, 8),
    delta: bits(16, 8), ...changes,
  });
  const add = (name, changes = {}, frames = [frame()]) => cases.push({
    name, locale: 'en-US', cache: true, prime: false, drawCached: true,
    font: bits(16), ratio: bits(0.12), initial: hex('stale'), motion: bits(0),
    parent: [1, 0, 0, 1, 0, 0].map(value => bits(value)),
    synchronized: [11, 12, 13, 14, 15, 16].map(value => bits(value)),
    fill: [255, 255, 255], stroke: [0, 0, 0], grayscale: false, tint: [0, 0, 0, 0],
    mutate: false, ...changes, frames,
  });
  for (const locale of ['en-US', 'ja-JP', 'pt-BR', 'ru-RU', 'vi-VN', 'zh-CN', 'zh-TW'])
    for (const cache of [false, true])
      add(`locale-${locale}-${cache}`, { locale, cache }, [
        frame(), frame(), frame({ secondary: 2 }), frame({ quantity: 1, secondary: -1 }),
        frame({ quantity: -2147483648, secondary: 2147483647 }),
        frame({ quantity: 2147483647, secondary: 1001 }),
      ]);
  for (const motion of [-Infinity, -1, -0, 0, 0.0000999999901978299,
    0.00009999999747378752, 0.00010000000474974513, 0.5, 0.9999999403953552,
    1, 1.0000001192092896, Infinity, NaN])
    for (const delta of [-Infinity, -16, -0, 0, 1e-30, 16, 1000, Infinity, NaN])
      for (const quantity of [1, 2])
        add(`motion-${motion}-${delta}-${quantity}`, { motion: bits(motion) },
          [frame({ quantity, delta: bits(delta, 8) })]);
  for (const alpha of [-Infinity, -2, -0, 0, Number.MIN_VALUE, 0.75, 1, 2, Infinity, NaN])
    for (const motion of [0.5, 1])
      add(`alpha-${alpha}-${motion}`, { motion: bits(motion) },
        [frame({ alpha: bits(alpha, 8), delta: bits(0, 8) })]);
  for (const cache of [false, true])
    for (const prime of [false, true])
      for (const drawCached of [false, true])
        for (const initial of ['x1.0k', 'stale', '', 'x1.0k\0extra'])
          add(`cache-${cache}-${prime}-${drawCached}-${hex(initial)}`,
            { cache, prime, drawCached, initial: hex(initial) }, [frame(), frame()]);
  for (const side of [-Infinity, -70, -1, -0, 0, 1e-30, 70, 140, 1e30, Infinity, NaN])
    for (const font of [-16, -0, 0, 16, Infinity, NaN])
      add(`placement-${side}-${font}`, { font: bits(font) }, [frame({ side: bits(side) })]);
  for (const ratio of [-Infinity, -1, -0, 0, 0.12, 1, Infinity, NaN])
    add(`outline-${ratio}`, { ratio: bits(ratio) });
  for (const parent of [
    [2, -3, 0.25, 4, 11, -17], [-0, 0, -0, 0, -0, 0],
    ...Array.from({ length: 6 }, (_, channel) =>
      [Infinity, -Infinity, NaN].map(value =>
        [1, 2, 3, 4, 5, 6].map((item, index) => channel === index ? value : item))).flat(),
  ])
    add(`affine-${parent.map(value => bits(value))}`,
      { parent: parent.map(value => bits(value)) });
  for (const grayscale of [false, true])
    for (const tint of [[0, 0, 0, 0], [20, 40, 60, 128], [9, 10, 11, 255]])
      add(`palette-${grayscale}-${tint}`, {
        grayscale, tint, fill: [12, 123, 234], stroke: [245, 134, 23],
      });
  for (const template of ['', '{0}', 'before\0after{0}', '\0{0}',
    'x'.repeat(30) + '\u00e9{0}', 'x'.repeat(64) + '{0}', '100% {0}'])
    add(`template-${hex(template)}`, { templates: ['1000', template, template, template] },
      [frame(), frame({ secondary: 1001 })]);
  for (const cache of [false, true])
    add(`live-host-mutation-${cache}`, { cache, mutate: true }, [frame(), frame()]);
  add('continuous-retention', {}, Array.from({ length: 180 }, (_, index) =>
    frame({ quantity: index < 30 || index >= 150 ? 1 : 1001,
      secondary: index >= 60 && index < 90 ? 2 : 0 })));
  return cases;
}

async function open(module, item) {
  const calls = [];
  let original, card;
  original = await openTooltipQuantityOriginal(module, item.locale, {
    measurement: {
      cache: () => item.cache, nativeFontBounds: false,
      width: (text, font) => {
        const result = text.length * font * 0.5;
        calls.push([bits(font), bits(result, 8), original.get(4648944)]);
        if (item.mutate) {
          original.view().setFloat32(card + 4, 140, true);
          original.view().setInt32(card + 96, 7, true);
          original.view().setInt32(card + 100, 8, true);
        }
        return result;
      },
    },
  });
  const { e, heap, view, get, allocate, assign } = original;
  card = allocate(256);
  const canvas = allocate(256), scratch = allocate(688);
  heap()[6244104] = 1;
  for (const offset of [0, 12, 24, 36, 104, 116])
    view().setFloat32(6243872 + offset, 1, true);
  view().setFloat64(6243872 + 168, 1, true);
  view().setUint32(6244100, 9, true);
  heap()[4649505] = Number(item.cache);
  if (item.templates) original.updateTemplates(item.templates);
  assign(card + 124, Buffer.from(item.initial, 'hex'));
  view().setUint32(card + 148, item.font, true);
  view().setUint32(card + 144, item.ratio, true);
  heap()[card + 120] = Number(item.drawCached);
  view().setUint32(card + 152, item.motion, true);
  heap().set(item.fill, card + 136);
  heap().set(item.stroke, card + 139);
  heap()[canvas + 192] = Number(item.grayscale);
  heap().set(item.tint, canvas + 216);
  view().setUint32(canvas + 228, 77, true);
  if (item.prime) e.observe_measure(card + 104);
  const observe = frame => {
    view().setInt32(card + 96, frame.quantity, true);
    view().setInt32(card + 100, frame.secondary, true);
    view().setUint32(card + 4, frame.side, true);
    view().setBigUint64(canvas + 168, BigInt(frame.alpha), true);
    for (const [index, value] of item.parent.entries())
      view().setUint32(canvas + index * 4, value, true);
    for (const [index, value] of item.synchronized.entries())
      view().setUint32(canvas + 24 + index * 4, value, true);
    heap()[canvas + 48] = 1;
    const before = Buffer.from(heap().subarray(canvas, canvas + 178));
    view().setUint32(4648944, 0, true);
    calls.length = 0;
    e.observe_quantity_draw(card, canvas, number(frame.delta, 8), scratch);
    const alpha = view().getBigUint64(canvas + 168, true).toString();
    before.writeBigUInt64LE(BigInt(alpha), 168);
    assert.deepEqual(Buffer.from(heap().subarray(canvas, canvas + 178)), before);
    const allocated = (heap()[card + 135] & 128) !== 0;
    const at = allocated ? get(card + 124) : card + 124;
    const length = allocated ? get(card + 128) : heap()[card + 135];
    return [Buffer.from(heap().subarray(at, at + length)).toString('hex'),
      get(card + 148), heap()[card + 108], heap()[card + 120], get(card + 152), alpha,
      Buffer.from(heap().subarray(get(4648952), get(4648952) + get(4648944))).toString('hex'),
      structuredClone(calls), get(card + 4), view().getInt32(card + 96, true),
      view().getInt32(card + 100, true)];
  };
  return { observe, warnings: original.warnings };
}

function execute(command, args, env, stdin) {
  const result = spawnSync(command, args, { cwd: root, env,
    stdio: [stdin ?? 'ignore', 'pipe', 'pipe'], encoding: 'utf8',
    maxBuffer: 64 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function equalFloat(left, right) {
  return left === right || ((left & 0x7fffffff) > 0x7f800000 &&
    (right & 0x7fffffff) > 0x7f800000);
}

function equalDouble(left, right) {
  const nan = value => (BigInt(value) & 0x7fffffffffffffffn) > 0x7ff0000000000000n;
  return left === right || (nan(left) && nan(right));
}

function matches(left, right) {
  return left.length === right.length &&
    [0, 2, 3, 9, 10].every(index => left[index] === right[index]) &&
    [1, 4, 8].every(index => equalFloat(left[index], right[index])) &&
    equalDouble(left[5], right[5]) &&
    canonicalCommands(left[6]) === canonicalCommands(right[6]) &&
    left[7].length === right[7].length && left[7].every((call, index) => {
      const other = right[7][index];
      return equalFloat(call[0], other[0]) && equalDouble(call[1], other[1]) &&
        call[2] === other[2];
    });
}

export async function probePetalCardQuantityRenderer({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = instrument(wasm), module = await WebAssembly.compile(patched.bytes);
  const cases = scenarios(), observations = [], warnings = [];
  for (const item of cases) {
    const original = await open(module, item);
    for (const [frame, row] of item.frames.entries())
      observations.push({ name: item.name, frame, expected: original.observe(row) });
    if (original.warnings.length) warnings.push({ name: item.name, values: original.warnings });
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-card-quantity-renderer-'));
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
      '-Wno-unknown-attributes',
      '-fno-exceptions', '-fno-rtti', '-fno-fast-math', '-ffp-contract=off', '-Iclient',
      driver, ...petalCardQuantityRendererSources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const inputPath = path.join(temporary, 'cases.txt');
    await fs.writeFile(inputPath, cases.flatMap(item => [
      [item.locale.replaceAll('-', '_'), Number(item.cache), Number(item.prime),
        Number(item.drawCached), item.font, item.ratio, `+${item.initial}`, item.motion,
        Number(item.mutate), ...item.parent, ...item.synchronized,
        ...item.fill, ...item.stroke, Number(item.grayscale), ...item.tint,
        Number(!!item.templates), ...(item.templates ?? []).map(value => `+${hex(value)}`),
        item.frames.length].join(' '),
      ...item.frames.map(frame => [frame.quantity, frame.secondary, frame.side,
        frame.alpha, frame.delta].join(' ')),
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
      schema: 'client.petal-card-quantity-renderer-differential/1', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain, cases, observations, mismatches, warnings,
      candidateSources: await Promise.all([...petalCardQuantityRendererSources, driver,
        'client/ui/petal_card_quantity_renderer.hpp',
        'tools/client/recovery/petal-card-quantity-renderer-probe.mjs',
      ].map(async file => ({ path: file, sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'A contiguous original motion/visibility/format/rotation/draw/alpha-restore slice executes unchanged.',
        'The declared parent is non-raster; native font bounds and raster caches remain separate checks.',
        'Float/alpha bits compare exactly except equivalent NaN payloads; Canvas float NaNs are canonicalized.',
        'No Inventory page, server, authorization or gameplay supplies semantics or acceptance.',
      ],
    };
  } finally { await fs.rm(temporary, { recursive: true, force: true }); }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probePetalCardQuantityRenderer({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), `${JSON.stringify(report, null, 2)}\n`,
    { flag: 'wx' });
  console.log(`${report.observations.length} quantity draws; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
