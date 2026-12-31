import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports, sections } from './original-runner.mjs';
import { Reader } from './wasm-inventory.mjs';
import { openTooltipQuantityOriginal } from './tooltip-quantity-probe.mjs';
import { petalCardBadgeSources } from './petal-card-badge-probe.mjs';
import { canonicalCommands, measuredTextDrawSources } from './measured-text-draw-probe.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/petal-card-badge-renderer-probe-driver.cpp';
export const petalCardBadgeRendererSources = [
  'client/ui/petal_card_badge_renderer.cpp', 'client/ui/petal_card_motion.cpp',
  'client/ui/rarity_palette.cpp',
  ...petalCardBadgeSources, ...measuredTextDrawSources,
].filter((file, index, files) => files.indexOf(file) === index);
const slice = { function: 533, begin: 0x4b8fb, end: 0x4bff8 };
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
  reader.done();
  const selected = wasm.subarray(slice.begin, slice.end);
  assert(locals);
  assert.equal(selected.subarray(0, 9).toString('hex'), '44000000000000f03f');
  assert.equal(selected.subarray(-4).toString('hex'), '3a00300b');
  const setup = Buffer.from([0x20, 3, 0x21, 4]);
  const body = Buffer.concat([locals, setup, selected, Buffer.from([0x0b])]);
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
    observe_badge_draw: 362 + count, observe_assign: 415, observe_measure: 389,
    observe_key: 399, observe_translate: 383,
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
    kind: 'append-whole-original-badge-motion-preparation-path-text-restore-slice',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(identities.join('\n'))),
    preservedSections, slice: { ...slice, sha256: sha256(selected) },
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
    enabled: true, quantity: 1001, side: bits(70), delta: bits(16, 8),
    mode: 0, factor: bits(0.5, 8), step: bits(0, 8), invalidate: false, ...changes,
  });
  const add = (name, changes = {}, frames = [frame(), frame()]) => cases.push({
    name, locale: 'en-US', cache: true, prime: false, draw: true,
    font: bits(14), motion: bits(0), ratio: bits(0.12), initial: '',
    parent: [1, 0, 0, 1, 0, 0].map(value => bits(value)),
    synchronized: [11, 12, 13, 14, 15, 16].map(value => bits(value)),
    fill: [255, 255, 255], stroke: [0, 0, 0], rarity: 0,
    grayscale: false, tint: [0, 0, 0, 0], cap: false, join: false, dirty: true,
    ...changes, frames,
  });
  for (const locale of ['en-US', 'ja-JP', 'pt-BR', 'ru-RU', 'vi-VN', 'zh-CN', 'zh-TW'])
    for (const cache of [false, true])
      add(`locale-${locale}-${cache}`, { locale, cache }, [
        ...[0, 1, 999, 1000, 1001, 1000000, 2147483648, 4294967295]
          .map(quantity => frame({ quantity })),
        frame({ enabled: false }), frame({ enabled: false }),
      ]);
  for (const motion of [-Infinity, -1, -0, 0, 0.00009999999747378752,
    0.00010000000474974513, 0.5, 1, Infinity, NaN])
    for (const delta of [-Infinity, -16, -0, 0, 1e-30, 16, 1000, Infinity, NaN])
      for (const enabled of [false, true])
        add(`motion-${motion}-${delta}-${enabled}`, { motion: bits(motion) },
          [frame({ enabled, delta: bits(delta, 8) })]);
  for (const cache of [false, true])
    for (const prime of [false, true])
      for (const draw of [false, true])
        for (const initial of ['', '1.0k', 'old', 'before\0after', 'x'.repeat(128)])
          add(`cache-${cache}-${prime}-${draw}-${hex(initial)}`,
            { cache, prime, draw, initial: hex(initial), motion: bits(0.5) },
            [frame({ enabled: false }), frame(), frame({ invalidate: true })]);
  for (const side of [-Infinity, -70, -0, 0, 1e-30, 70, 140, 1e30, Infinity, NaN])
    for (const font of [-14, -0, 0, 14, Infinity, NaN])
      add(`placement-${side}-${font}`, { font: bits(font) }, [frame({ side: bits(side) })]);
  for (const ratio of [-Infinity, -1e20, -1, -0, 0, 0.12, 1, 1e20, Infinity, NaN])
    for (const cache of [false, true])
      add(`outline-${ratio}-${cache}`, { ratio: bits(ratio), cache });
  for (const width of [-Infinity, -1, -0, 0, 43.999996185302734, 44,
    44.000003814697266, 100, 1e20, Infinity, NaN])
    for (const cache of [false, true])
      for (const step of [0, 0.25])
        add(`width-${width}-${cache}-${step}`, { cache, ratio: bits(0) },
          [frame({ mode: 1, factor: bits(width, 8), step: bits(step, 8) }),
            frame({ mode: 1, factor: bits(width, 8), step: bits(step, 8) })]);
  for (const parent of [
    [2, -3, 0.25, 4, 11, -17], [-0, 0, -0, 0, -0, 0],
    ...Array.from({ length: 6 }, (_, channel) =>
      [Infinity, -Infinity, NaN].map(value =>
        [1, 2, 3, 4, 5, 6].map((item, index) => channel === index ? value : item))).flat(),
  ])
    add(`affine-${parent.map(value => bits(value))}`, { parent: parent.map(value => bits(value)) });
  for (const rarity of Array.from({ length: 10 }, (_, index) => index))
    for (const cap of [false, true])
      for (const join of [false, true])
        for (const grayscale of [false, true])
          add(`palette-${rarity}-${cap}-${join}-${grayscale}`, {
            rarity, cap, join, grayscale, tint: [20, 40, 60, 128],
            fill: [12, 123, 234], stroke: [245, 134, 23],
          });
  for (const template of ['', '{0}', 'before\0after{0}', '\0{0}',
    'x'.repeat(62) + '\u00e9{0}', 'x'.repeat(70), '\u73a9\u5bb6{0}'])
    for (const cache of [false, true])
      add(`template-${hex(template)}-${cache}`, { cache }, [
        frame({ templates: ['1000', template, template, template, template] }),
        frame(), frame({ enabled: false }),
      ]);
  for (const dirty of [false, true])
    for (const signedZero of [false, true])
      add(`synchronized-${dirty}-${signedZero}`, {
        dirty, motion: bits(1), ratio: bits(0),
        synchronized: [1, signedZero ? -0 : 0, 0, 1, 0, -32.08333206176758]
          .map(value => bits(value)),
      }, [frame({ delta: bits(0, 8) })]);
  add('continuous-retention', {}, Array.from({ length: 180 }, (_, index) =>
    frame({ enabled: index >= 30 && index < 150, quantity: index < 90 ? 1 : 1001 })));
  return cases;
}

async function open(module, item) {
  let current = item.frames[0], sequence = 0;
  const calls = [];
  let original;
  original = await openTooltipQuantityOriginal(module, item.locale, {
    includeGroup3: true,
    measurement: {
      cache: () => item.cache, nativeFontBounds: false,
      width: (text, font) => {
        const factor = number(current.factor, 8), step = number(current.step, 8);
        let result = current.mode ? factor : text.length * font * factor;
        if (step !== 0) result += step * ++sequence;
        calls.push([bits(font), bits(result, 8), original.get(4648944)]);
        return result;
      },
    },
  });
  const { e, heap, view, get, allocate, assign } = original;
  const card = allocate(256), canvas = allocate(256), scratch = allocate(688);
  heap()[6244104] = 1;
  for (const offset of [0, 12, 24, 36, 104, 116])
    view().setFloat32(6243872 + offset, 1, true);
  view().setFloat64(6243872 + 168, 1, true);
  view().setUint32(6244100, 9, true);
  heap()[4649505] = Number(item.cache);
  assign(card + 176, Buffer.from(item.initial, 'hex'));
  view().setUint32(card + 200, item.font, true);
  view().setUint32(card + 196, item.ratio, true);
  view().setUint32(card + 204, item.motion, true);
  heap()[card + 172] = Number(item.draw);
  heap()[card + 9] = item.rarity;
  item.rarityColor = Array.from(heap().subarray(
    4423008 + item.rarity * 3, 4423011 + item.rarity * 3));
  heap().set(item.fill, card + 188);
  heap().set(item.stroke, card + 191);
  heap()[canvas + 192] = Number(item.grayscale);
  heap().set(item.tint, canvas + 216);
  view().setUint32(canvas + 228, 77, true);
  for (const [index, value] of item.parent.entries())
    view().setUint32(canvas + index * 4, value, true);
  for (const [index, value] of item.synchronized.entries())
    view().setUint32(canvas + 24 + index * 4, value, true);
  heap()[canvas + 48] = Number(item.dirty);
  view().setUint32(canvas + 52, Number(item.cap), true);
  heap()[canvas + 56] = Number(item.join);
  view().setFloat32(canvas + 60, 3, true);
  heap().set([7, 8, 9], canvas + 67);
  if (item.prime) e.observe_measure(card + 156);
  const observe = frame => {
    current = frame;
    if (frame.templates) original.updateTemplates(frame.templates);
    heap()[card + 16] = Number(frame.enabled);
    view().setUint32(card + 12, frame.quantity, true);
    view().setUint32(card + 4, frame.side, true);
    if (frame.invalidate) {
      heap()[card + 160] = 0;
      heap()[card + 172] = 0;
    }
    const parent = Buffer.from(heap().subarray(canvas, canvas + 24));
    view().setUint32(4648944, 0, true);
    calls.length = 0;
    e.observe_badge_draw(card, canvas, number(frame.delta, 8), scratch);
    assert.deepEqual(Buffer.from(heap().subarray(canvas, canvas + 24)), parent);
    const allocated = (heap()[card + 187] & 128) !== 0;
    const at = allocated ? get(card + 176) : card + 176;
    const length = allocated ? get(card + 180) : heap()[card + 187];
    return [Buffer.from(heap().subarray(at, at + length)).toString('hex'),
      get(card + 200), heap()[card + 160], heap()[card + 172], get(card + 204),
      Buffer.from(heap().subarray(get(4648952), get(4648952) + get(4648944))).toString('hex'),
      structuredClone(calls), Array.from({ length: 6 }, (_, index) => get(canvas + 24 + index * 4)),
      get(canvas + 52), heap()[canvas + 56], heap()[canvas + 48], get(canvas + 60),
      Array.from(heap().subarray(canvas + 67, canvas + 70))];
  };
  return { observe, warnings: original.warnings };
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
  return [0, 2, 3, 8, 9, 10].every(index => left[index] === right[index]) &&
    [1, 4, 11].every(index => equalFloat(left[index], right[index])) &&
    canonicalCommands(left[5]) === canonicalCommands(right[5]) &&
    left[6].length === right[6].length && left[6].every((call, index) => {
      const other = right[6][index];
      return equalFloat(call[0], other[0]) && equalDouble(call[1], other[1]) &&
        call[2] === other[2];
    }) && left[7].every((value, index) => equalFloat(value, right[7][index])) &&
    left[12].every((value, index) => value === right[12][index]);
}

function execute(command, args, env, stdin) {
  const result = spawnSync(command, args, { cwd: root, env,
    stdio: [stdin ?? 'ignore', 'pipe', 'pipe'], encoding: 'utf8',
    maxBuffer: 64 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function probePetalCardBadgeRenderer({ sdk = null, sanitize = false } = {}) {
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
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-card-badge-renderer-'));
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
      driver, ...petalCardBadgeRendererSources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const inputPath = path.join(temporary, 'cases.txt');
    await fs.writeFile(inputPath, cases.flatMap(item => [
      [item.locale.replaceAll('-', '_'), Number(item.cache), Number(item.prime),
        Number(item.draw), item.font, item.motion, item.ratio, `+${item.initial}`,
        ...item.parent, ...item.synchronized, ...item.fill, ...item.stroke,
        item.rarity, Number(item.grayscale), ...item.tint,
        Number(item.cap), Number(item.join), Number(item.dirty), item.frames.length].join(' '),
      ...item.frames.map(frame => [Number(frame.enabled), frame.quantity, frame.side,
        frame.delta, frame.mode, frame.factor, frame.step, Number(frame.invalidate),
        Number(!!frame.templates), ...(frame.templates ?? []).map(value => `+${hex(value)}`)].join(' ')),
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
      schema: 'client.petal-card-badge-renderer-differential/1', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain, cases, observations, mismatches, warnings,
      candidateSources: await Promise.all([...petalCardBadgeRendererSources, driver,
        'client/ui/petal_card_badge_renderer.hpp',
        'client/ui/rarity_palette.hpp',
        'tools/client/recovery/petal-card-badge-renderer-probe.mjs',
      ].map(async file => ({ path: file, sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'The contiguous original badge motion, visibility, affine, preparation, colored path, f401 text and restore slice executes unchanged.',
        'Original function bodies and data sections remain unchanged; rarity RGB fixtures are read from the original table entries 0 through 9.',
        'Text, motion, badge flag/value, rarity selection and parent paint ownership are explicit typed fixtures, not recovered upstream setters.',
        'Fallback bounds and synthetic measured widths verify command order and bits, not browser pixels or raster cache lifetime.',
        'NaN payloads are equivalent; all other float bits, commands, width call positions and persistent paint/cache state compare.',
        'No Inventory page, server implementation, authorization or gameplay supplies semantics or acceptance.',
      ],
    };
  } finally { await fs.rm(temporary, { recursive: true, force: true }); }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probePetalCardBadgeRenderer({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), `${JSON.stringify(report, null, 2)}\n`,
    { flag: 'wx' });
  console.log(`${report.cases.length} scenarios / ${report.observations.length} badge draws; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
