import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { openAccountTextOriginal } from './account-text-probe.mjs';
import { addFunctionExports, sections } from './original-runner.mjs';
import { petalCardTitleSources } from './petal-card-title-probe.mjs';
import { canonicalCommands, measuredTextDrawSources } from './measured-text-draw-probe.mjs';
import { Reader } from './wasm-inventory.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/petal-card-title-state-probe-driver.cpp';
const slices = [
  { function: 533, begin: 0x4b555, end: 0x4b8cb },
  { function: 533, begin: 0x4b8d2, end: 0x4b8fb },
];

function leb(value) {
  const result = [];
  do {
    const byte = value % 128;
    value = Math.floor(value / 128);
    result.push(byte | (value ? 128 : 0));
  } while (value);
  return Buffer.from(result);
}

function instrument(wasm, draw) {
  const selectedSlices = draw
    ? [{ function: 533, begin: 0x4b555, end: 0x4b8fb }] : slices;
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
    for (const slice of selectedSlices)
      assert(slice.begin >= body.offset && slice.end < begin + length);
  }
  reader.done();
  assert(locals);
  const selected = selectedSlices.map(row => wasm.subarray(row.begin, row.end));
  assert.equal(selected[0].subarray(0, 2).toString('hex'), '0240');
  assert.equal(selected.at(-1).subarray(-1).toString('hex'), '0b');
  // Parameter 3 supplies the existing scratch owner. Observation replaces only
  // the excluded draw call, then the original affine restore executes unchanged.
  const prefix = Buffer.from([0x20, 3, 0x21, 4]);
  const suffix = Buffer.concat([
    Buffer.from([0x20, 4, 0x41, 1, 0x3a, 0]), leb(592),
    ...[18, 20].map((local, index) => Buffer.concat([
      Buffer.from([0x20, 4, 0x20, local, 0x38, 0]), leb(596 + index * 4),
    ])),
    ...[0, 8, 16].map(offset => Buffer.concat([
      Buffer.from([0x20, 4, 0x20, 1, 0x29, 0]), leb(offset),
      Buffer.from([0x37, 0]), leb(604 + offset),
    ])),
  ]);
  const body = Buffer.concat([locals, prefix,
    ...(draw ? selected : [selected[0], suffix, selected[1]]),
    Buffer.from([0x0b])]);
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
    observe_title: 362 + count, observe_assign: 415, observe_measure: 389,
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
    kind: draw ? 'append-original-petal-card-title-with-drawing-slice'
      : 'append-original-petal-card-title-preparation-and-affine-restore-slices',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(identities.join('\n'))),
    preservedSections,
    slices: selectedSlices.map((row, index) =>
      ({ ...row, sha256: sha256(selected[index]) })),
    prefix: 'set original scratch-owner local from the supplied parameter',
    suffix: draw ? 'none' : 'observe placement instead of drawing, then execute unchanged affine restore',
    excluded: draw ? 'none within the selected slice' : 'original f401 draw call and its two argument pushes',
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

function scenarios(draw) {
  const cases = [];
  const frame = changes => ({
    type: 1, rarity: 0, show: true, side: bits(70), ratio: bits(0.12),
    mode: 0, value: bits(0.5, 8), parent: [1, 0, 0, 1, 0, 0].map(value => bits(value)),
    synchronized: [0, 0, 0, 0, 0, 0],
    ...changes,
  });
  const add = (name, changes = {}, frames = [frame()]) => cases.push({
    name, locale: 'en-US', cache: true, prime: false, draw: true, dirty: true,
    font: bits(14), initial: '', ...changes, frames,
  });
  for (const locale of ['en-US', 'ja-JP', 'pt-BR', 'ru-RU', 'vi-VN', 'zh-CN', 'zh-TW'])
    for (const type of [1, 4, 15, 37, 66, 110, 118])
      for (const rarity of [0, 1, 7, 8, 9])
        add(`embedded-${locale}-${type}-${rarity}`, { locale }, [
          frame({ type, rarity }), frame({ type, rarity }),
        ]);
  for (const cache of [false, true])
    for (const prime of [false, true])
      for (const draw of [false, true])
        for (const dirty of [false, true])
          for (const show of [false, true])
            for (const type of [0, 1])
              add(`gates-${cache}-${prime}-${draw}-${dirty}-${show}-${type}`,
                { cache, prime, draw, dirty, initial: '4261736963' },
                [frame({ type, show }), frame()]);
  for (const cache of [false, true])
    for (const side of [-Infinity, -70, -1, -0, 0, 1, 35, 69.99999, 70, 70.00001,
      140, 1e20, Infinity, NaN])
      for (const ratio of [-Infinity, -1, -0, 0, 0.12, 0.5, 1, 1e20, Infinity, NaN])
        add(`placement-${cache}-${side}-${ratio}`, { cache },
          [frame({ side: bits(side), ratio: bits(ratio) })]);
  for (const parent of [
    [2, -3, 0.25, 4, 11, -17], [-0, 0, -0, 0, -0, 0],
    [1e20, -1e20, 1e-30, -1e-30, 1e10, -1e10],
    ...Array.from({ length: 6 }, (_, channel) =>
      [Infinity, -Infinity, NaN].map(value =>
        [1, 2, 3, 4, 5, 6].map((item, index) => channel === index ? value : item))).flat(),
  ])
    add(`affine-${parent.map(value => bits(value)).join('-')}`, {},
      [frame({ parent: parent.map(value => bits(value)) })]);
  for (const value of [-Infinity, -1, -0, 0, 59.499996185302734, 59.5,
    59.500003814697266, 1e20, Infinity, NaN])
    for (const dirty of [false, true])
      for (const prime of [false, true])
        add(`width-${value}-${dirty}-${prime}`, { dirty, prime, initial: '78' },
          [frame({ mode: 1, value: bits(value, 8), ratio: bits(0) })]);
  for (const font of [-Infinity, -1, -0, 0, 6, 14, 28, Infinity, NaN])
    for (const dirty of [false, true])
      for (const cache of [false, true])
        add(`stored-font-${font}-${dirty}-${cache}`, { font: bits(font), dirty, cache });
  for (const template of ['', 'X', 'Basic', 'x'.repeat(100), 'before\0after',
    '{0}', '{0:rarity}', '{0:type}', '\u73a9\u5bb6\ud83c\udf38', '{0} + {0}'])
    for (const cache of [false, true])
      for (const initial of ['', template])
        add(`custom-${Buffer.from(template).toString('hex')}-${cache}-${initial.length}`,
          { cache, prime: true, initial: Buffer.from(initial).toString('hex') }, [
            frame({ template: Buffer.from(template).toString('hex') }),
            frame({ side: bits(140), template: Buffer.from('changed').toString('hex') }),
          ]);
  if (draw) {
    const synchronized = [1, 0, 0, 1, -17.5,
      Math.fround(17 + Math.fround(14 * -1.4) * 0.5)].map(value => bits(value));
    for (const [name, changes] of [
      ['equal', {}],
      ['negative-zero', { 1: bits(-0) }],
      ['different-translation', { 4: bits(-17.49999) }],
    ])
      add(`synchronized-${name}`, { dirty: false, initial: '4261736963' },
        [frame({ ratio: bits(0), synchronized: Object.assign([...synchronized], changes) })]);
  }
  return cases;
}

async function open(module, item, draw) {
  let current = item.frames[0];
  const calls = [];
  const original = await openAccountTextOriginal(module, item.locale, {
    captureStderr: true,
    measurement: {
      cache: () => item.cache,
      ...(draw ? { nativeFontBounds: false } : {}),
      width: (text, font) => {
        const value = number(current.value, 8);
        const width = current.mode ? value : text.length * font * value;
        calls.push([bits(font), bits(width, 8)]);
        return width;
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
  assign(card + 64, Buffer.from(item.initial, 'hex'));
  view().setUint32(card + 88, item.font, true);
  heap()[card + 48] = 0;
  heap()[card + 60] = Number(item.draw);
  heap()[card + 28] = Number(item.dirty);
  heap().fill(255, card + 76, card + 79);
  view().setFloat64(canvas + 168, 1, true);
  view().setUint32(canvas + 228, 77, true);
  if (item.prime) e.observe_measure(card + 44);
  const update = template => {
    const key = e.observe_key(55834970481n);
    e.observe_translate(scratch, e.observe_key(81604770792n), 0n, 1);
    assert.equal(heap()[6485068], 1);
    const table = get(6485064), value = Buffer.from(template, 'hex');
    const at = allocate(value.length || 1);
    heap().set(value, at);
    view().setUint32(table + key * 12, at, true);
    view().setUint32(table + key * 12 + 4, value.length, true);
    heap()[table + key * 12 + 8] = 1;
  };
  const observe = frame => {
    current = frame;
    if (frame.template !== undefined) update(frame.template);
    heap()[card] = Number(frame.show);
    heap()[card + 8] = frame.type;
    heap()[card + 9] = frame.rarity;
    view().setUint32(card + 4, frame.side, true);
    view().setUint32(card + 84, frame.ratio, true);
    for (const [index, value] of frame.parent.entries())
      view().setUint32(canvas + index * 4, value, true);
    if (draw)
      for (const [index, value] of frame.synchronized.entries())
        view().setUint32(canvas + 24 + index * 4, value, true);
    heap()[scratch + 592] = 0;
    view().setUint32(4648944, 0, true);
    calls.length = 0;
    e.observe_title(card, canvas, 0, scratch);
    for (const [index, value] of frame.parent.entries())
      assert.equal(get(canvas + index * 4), value, 'Original restores the parent affine exactly');
    const allocated = (heap()[card + 75] & 128) !== 0;
    const begin = allocated ? get(card + 64) : card + 64;
    const length = allocated ? get(card + 68) : heap()[card + 75];
    return [
      Buffer.from(heap().subarray(begin, begin + length)).toString('hex'),
      get(card + 88), heap()[card + 48], heap()[card + 60], heap()[card + 28],
      draw ? Buffer.from(heap().subarray(get(4648952),
        get(4648952) + get(4648944))).toString('hex') :
      heap()[scratch + 592] ? Array.from({ length: 8 },
        (_, index) => get(scratch + 596 + index * 4)) : null,
      structuredClone(calls),
    ];
  };
  return { observe, warnings: original.warnings };
}

function equal(left, right) {
  if (Array.isArray(left))
    return Array.isArray(right) && left.length === right.length &&
      left.every((item, index) => equal(item, right[index]));
  if (left === right) return true;
  if (typeof left === 'number' && typeof right === 'number')
    return (left & 0x7fffffff) > 0x7f800000 && (right & 0x7fffffff) > 0x7f800000;
  if (typeof left === 'string' && typeof right === 'string' &&
      /^\d+$/.test(left) && /^\d+$/.test(right)) {
    const nan = value => (BigInt(value) & 0x7fffffffffffffffn) > 0x7ff0000000000000n;
    return nan(left) && nan(right);
  }
  return false;
}

function execute(command, args, env, stdin) {
  const result = spawnSync(command, args, { cwd: root, env,
    stdio: [stdin ?? 'ignore', 'pipe', 'pipe'],
    encoding: 'utf8', maxBuffer: 32 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function probePetalCardTitleState({
  sdk = null, sanitize = false, draw = false,
} = {}) {
  assert(!(sdk && sanitize));
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = instrument(wasm, draw), module = await WebAssembly.compile(patched.bytes);
  const cases = scenarios(draw), observations = [], warnings = [];
  for (const item of cases) {
    const original = await open(module, item, draw);
    for (const [index, frame] of item.frames.entries())
      observations.push({ name: item.name, frame: index, expected: original.observe(frame) });
    if (original.warnings.length) warnings.push({ name: item.name, values: original.warnings });
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-petal-card-title-state-'));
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
    const sources = draw ? [...new Set([
      ...petalCardTitleSources, ...measuredTextDrawSources,
      'client/ui/petal_card_title_renderer.cpp',
    ])] : petalCardTitleSources;
    execute(compiler, ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
      ...(draw ? ['-Wno-unknown-attributes', '-DPETAL_CARD_TITLE_DRAW_PROBE'] : []),
      '-fno-exceptions', '-fno-rtti', '-fno-fast-math', '-ffp-contract=off', '-Iclient',
      driver, ...sources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const inputPath = path.join(temporary, 'cases.txt');
    await fs.writeFile(inputPath, cases.flatMap(item => [
      [item.locale.replaceAll('-', '_'), item.frames.length, Number(item.cache),
        Number(item.prime), Number(item.draw), Number(item.dirty), item.font,
        `+${item.initial}`].join(' '),
      ...item.frames.map(frame => [frame.type, frame.rarity, Number(frame.show),
        frame.side, frame.ratio, frame.mode, frame.value,
        Number(frame.template !== undefined), ...frame.parent,
        ...(draw ? frame.synchronized : []),
        ...(frame.template !== undefined ? [`+${frame.template}`] : [])].join(' ')),
    ]).join('\n') + '\n');
    const input = await fs.open(inputPath, 'r');
    let candidate;
    try {
      candidate = execute(sdk ? process.execPath : executable,
        sdk ? [executable] : [], env, input.fd).trimEnd().split('\n').map(JSON.parse);
    } finally { await input.close(); }
    assert.equal(candidate.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = candidate[index];
      row.matches = row.expected[0] === row.candidate[0] && (draw
        ? equal(row.expected.slice(1, 5), row.candidate.slice(1, 5)) &&
          canonicalCommands(row.expected[5]) === canonicalCommands(row.candidate[5]) &&
          equal(row.expected[6], row.candidate[6])
        : equal(row.expected.slice(1), row.candidate.slice(1)));
      if (!row.matches) mismatches.push(index);
    }
    return {
      schema: draw ? 'client.petal-card-title-renderer-differential/1'
        : 'client.petal-card-title-state-differential/1', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain, cases, observations, mismatches, warnings,
      candidateSources: await Promise.all([
        ...sources, 'client/ui/petal_card_title.hpp', driver,
        ...(draw ? ['client/ui/petal_card_title_renderer.hpp',
          'client/ui/checkbox.hpp', 'client/render/canvas_commands.hpp',
          'client/input/registry.hpp', 'client/input/rectangle.hpp',
          'tools/client/recovery/measured-text-draw-probe.mjs'] : []),
        'client/render/text_measurement.hpp',
        'tools/client/recovery/account-text-probe.mjs',
        'tools/client/recovery/petal-card-title-probe.mjs',
        'tools/client/recovery/petal-card-title-state-probe.mjs',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        draw ? 'The unchanged contiguous original title slice includes f401 drawing and affine restoration.'
          : 'Exact original title visibility/dirty/translation/fitting/placement and affine restore slices execute; f401 drawing is excluded.',
        'Original string ownership, locale initialization, translation and f389 measurement execute unchanged.',
        'A typed synthetic width host is shared by both targets; real browser font pixels and raster caches remain unaccepted.',
        ...(draw ? ['Drawing uses fallback bounds and a non-raster parent context with explicit synchronized-affine fixtures, including bit-equal and signed-zero differences.'] : []),
        'Dirty, descriptor, show-title, initial text/font and independent cache gates are explicit input fixtures, not recovered constructor defaults.',
        'Custom templates replace only the selected original locale entry; English fallback is retained on both targets.',
        'Float/double bits compare exactly except equivalent NaN payloads; measurement order and untouched parent affines are checked.',
        'No server source, external request, authorization or gameplay supplies semantics.',
      ],
    };
  } finally { await fs.rm(temporary, { recursive: true, force: true }); }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probePetalCardTitleState({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
    draw: process.argv.includes('--draw'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), `${JSON.stringify(report, null, 2)}\n`,
    { flag: 'wx' });
  console.log(`${report.observations.length} title states; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
