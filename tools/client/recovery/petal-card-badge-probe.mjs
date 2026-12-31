import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports, sections } from './original-runner.mjs';
import { openTooltipQuantityOriginal } from './tooltip-quantity-probe.mjs';
import { Reader } from './wasm-inventory.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/petal-card-badge-probe-driver.cpp';
export const petalCardBadgeSources = [
  'client/ui/petal_card_badge.cpp', 'client/ui/grouped_quantity.cpp',
  'client/render/text_measurement.cpp', 'client/core/localization.cpp',
  'client/core/localization_format.cpp', 'client/core/localization_data.cpp',
  'client/core/content_keys.cpp', 'client/core/numeric_format.cpp',
];
const slice = { function: 533, begin: 0x4bb76, end: 0x4bcd3 };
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
  assert(locals);
  const selected = wasm.subarray(slice.begin, slice.end);
  assert.equal(selected.subarray(0, 2).toString('hex'), '0240');
  assert.equal(selected.at(-1), 0x0b);
  // Only the surrounding scratch-owner binding and final width observation
  // are added. All selected instructions and their original callees are intact.
  const prefix = Buffer.from([0x20, 3, 0x21, 4]);
  const suffix = Buffer.from([0x20, 4, 0x20, 19, 0x38, 2, 0, 0x0b]);
  const body = Buffer.concat([locals, prefix, selected, suffix]);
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
    observe_badge: 362 + count, observe_assign: 415, observe_measure: 389,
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
    kind: 'append-contiguous-original-petal-card-badge-preparation-slice',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(identities.join('\n'))),
    preservedSections, slice: { ...slice, sha256: sha256(selected) },
    prefix: 'bind the existing scratch-owner local to supplied parameter 3',
    suffix: 'observe the fitted badge width in scratch, then end the function',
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
    enabled: true, quantity: 1, ratio: bits(0.12), mode: 0, value: bits(0.5, 8),
    invalidate: false, ...changes,
  });
  const add = (name, changes = {}, frames = [frame(), frame()]) => cases.push({
    name, locale: 'en-US', cache: true, prime: false, draw: true,
    initial: '', font: bits(14), ...changes, frames,
  });
  const quantities = [0, 1, 9, 10, 99, 999, 1000, 1001, 9999, 10000, 999999,
    1000000, 1000001, 1000000000, 2147483647, 2147483648, 4294967295];
  for (const locale of ['en-US', 'ja-JP', 'pt-BR', 'ru-RU', 'vi-VN', 'zh-CN', 'zh-TW'])
    for (const cache of [false, true])
      add(`embedded-${locale}-${cache}`, { locale, cache },
        quantities.flatMap(quantity => [frame({ quantity }), frame({ quantity })]));
  for (const cache of [false, true])
    for (const prime of [false, true])
      for (const draw of [false, true])
        for (const initial of ['', '1', 'old', 'before\0after', 'x'.repeat(256)])
          add(`cache-${cache}-${prime}-${draw}-${hex(initial)}`,
            { cache, prime, draw, initial: hex(initial) }, [
              frame({ enabled: false }), frame(), frame(),
              frame({ enabled: false }), frame({ enabled: false, invalidate: true }),
            ]);
  for (const font of [-Infinity, -1, -0, 0, 6, 14, 28, Infinity, NaN])
    for (const cache of [false, true])
      for (const prime of [false, true])
        add(`font-${font}-${cache}-${prime}`,
          { cache, prime, font: bits(font), initial: hex('1') });
  for (const width of [-Infinity, -1, -0, 0, 43.999996185302734, 44,
    44.000003814697266, 100, 1e20, Infinity, NaN])
    for (const cache of [false, true])
      for (const prime of [false, true])
        add(`width-${width}-${cache}-${prime}`, { cache, prime, initial: hex('1') },
          Array.from({ length: 3 }, () => frame({ mode: 1,
            value: bits(width, 8), ratio: bits(0) })));
  for (const ratio of [-Infinity, -1e20, -1, -0.12, -0, 0, 0.12, 1,
    2 ** 30, 1e20, Infinity, NaN])
    for (const cache of [false, true])
      add(`outline-${ratio}-${cache}`, { cache }, [
        frame({ ratio: bits(ratio) }), frame({ ratio: bits(ratio) }),
        frame({ ratio: bits(ratio), invalidate: true }),
      ]);
  const plain = grouping => [grouping, '{0}', '{0}k', '{0}m', '{0}b'];
  for (const grouping of ['0', '1', '10', '16', '10000', '65537', '70000',
    '4294967296', '18446744073709551615', '18446744073709551616',
    '00010tail', '10\0tail', ' 10', '+10', '-10', 'invalid'])
    add(`grouping-${hex(grouping)}`, {}, quantities.map((quantity, index) =>
      frame({ quantity, ...(index === 0 ? { templates: plain(grouping) } : {}) })));
  for (const template of ['', '{0}', '1', 'before\0after{0}',
    '\0{0}', 'x'.repeat(62) + '\u00e9{0}', 'x'.repeat(70), '\u73a9\u5bb6{0}'])
    for (const cache of [false, true])
      add(`template-${hex(template)}-${cache}`, { cache, prime: true }, [
        frame({ templates: ['1000', template, template, template, template] }),
        frame({ quantity: 1000 }), frame({ enabled: false }),
        frame({ templates: plain('10') }),
      ]);
  add('deferred-grouping-initialization', {}, [
    frame({ enabled: false, templates: plain('10') }),
    frame({ quantity: 12, templates: plain('100') }),
    frame({ quantity: 12, templates: plain('10') }),
  ]);
  add('cached-grouping-live-template', {}, [
    frame({ quantity: 12, templates: plain('10') }),
    frame({ quantity: 12, templates: ['100', 'L{0}', 'M{0}', 'N{0}', 'P{0}'] }),
    frame({ quantity: 1234 }),
  ]);
  add('nul-prefix-equality', { initial: hex('before'), prime: true }, [
    frame({ ratio: bits(0),
      templates: ['1000', 'before\0after{0}', '{0}k', '{0}m', '{0}b'] }),
    frame({ quantity: 2, ratio: bits(0) }),
  ]);
  return cases;
}

async function open(module, item) {
  let current = item.frames[0];
  const calls = [];
  const original = await openTooltipQuantityOriginal(module, item.locale, {
    includeGroup3: true,
    measurement: {
      cache: () => item.cache,
      width: (text, font) => {
        const factor = number(current.value, 8);
        const width = current.mode ? factor : text.length * font * factor;
        calls.push([bits(font), bits(width, 8)]);
        return width;
      },
    },
  });
  const { e, heap, view, get, allocate, assign } = original;
  const card = allocate(256), scratch = allocate(688);
  heap()[6244104] = 1;
  for (const offset of [0, 12, 24, 36, 104, 116])
    view().setFloat32(6243872 + offset, 1, true);
  view().setFloat64(6243872 + 168, 1, true);
  view().setUint32(6244100, 9, true);
  heap()[4649505] = Number(item.cache);
  assign(card + 176, Buffer.from(item.initial, 'hex'));
  view().setUint32(card + 200, item.font, true);
  heap()[card + 172] = Number(item.draw);
  if (item.prime) e.observe_measure(card + 156);
  const observe = frame => {
    current = frame;
    if (frame.templates) original.updateTemplates(frame.templates);
    heap()[card + 16] = Number(frame.enabled);
    view().setUint32(card + 12, frame.quantity, true);
    view().setUint32(card + 196, frame.ratio, true);
    if (frame.invalidate) {
      heap()[card + 160] = 0;
      heap()[card + 172] = 0;
    }
    calls.length = 0;
    e.observe_badge(card, 0, 0, scratch);
    const allocated = (heap()[card + 187] & 128) !== 0;
    const begin = allocated ? get(card + 176) : card + 176;
    const length = allocated ? get(card + 180) : heap()[card + 187];
    return [Buffer.from(heap().subarray(begin, begin + length)).toString('hex'),
      get(card + 200), heap()[card + 160], heap()[card + 172], get(scratch),
      structuredClone(calls)];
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
    encoding: 'utf8', maxBuffer: 16 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function probePetalCardBadge({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = instrument(wasm), module = await WebAssembly.compile(patched.bytes);
  const cases = scenarios(), observations = [], warnings = [];
  for (const item of cases) {
    const original = await open(module, item);
    for (const [index, frame] of item.frames.entries())
      observations.push({ name: item.name, frame: index, expected: original.observe(frame) });
    if (original.warnings.length) warnings.push({ name: item.name, values: original.warnings });
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-petal-card-badge-'));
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
      driver, ...petalCardBadgeSources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const inputPath = path.join(temporary, 'cases.txt');
    await fs.writeFile(inputPath, cases.flatMap(item => [
      [item.locale.replaceAll('-', '_'), item.frames.length, Number(item.cache),
        Number(item.prime), Number(item.draw), item.font, `+${item.initial}`].join(' '),
      ...item.frames.map(frame => [Number(frame.enabled), frame.quantity, frame.ratio,
        frame.mode, frame.value, Number(!!frame.templates), Number(frame.invalidate),
        ...(frame.templates ?? []).map(value => `+${hex(value)}`)].join(' ')),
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
      row.matches = row.expected[0] === row.candidate[0] &&
        equal(row.expected.slice(1), row.candidate.slice(1));
      if (!row.matches) mismatches.push(index);
    }
    return {
      schema: 'client.petal-card-badge-differential/1', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain, cases, observations, mismatches, warnings,
      candidateSources: await Promise.all([
        ...petalCardBadgeSources, 'client/ui/petal_card_badge.hpp',
        'client/render/text_measurement.hpp', driver,
        'tools/client/recovery/petal-card-badge-probe.mjs',
        'tools/client/recovery/tooltip-quantity-probe.mjs',
        'tools/client/recovery/account-text-probe.mjs',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'The unchanged contiguous original badge text update/reset/fitting slice executes with original formatter/string/measurement callees.',
        'The enclosing visible-alpha gate, transform, rarity-colored path, text drawing and affine restore are outside this slice.',
        'Badge enabled/value and initial text/font are explicit fixtures, not recovered page setters or constructor defaults.',
        'Both targets share a typed synthetic width host, not browser font pixels or raster caches.',
        'Custom translations replace a selected locale table while retaining English fallback; cached grouping remains owned by each runtime.',
        'Float/double bits compare exactly except NaN payloads; string bytes, both cache gates and ordered width calls compare.',
        'No server implementation, external request, authorization or gameplay supplies semantics.',
      ],
    };
  } finally { await fs.rm(temporary, { recursive: true, force: true }); }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probePetalCardBadge({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), `${JSON.stringify(report, null, 2)}\n`,
    { flag: 'wx' });
  console.log(`${report.observations.length} badge preparations; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
