import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports } from './original-runner.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/measured-text-draw-probe-driver.cpp';
export const measuredTextDrawSources = [
  'client/ui/checkbox.cpp', 'client/render/text_measurement.cpp',
  'client/input/registry.cpp', 'client/input/rectangle.cpp',
  'client/render/canvas_commands.cpp',
];

export function floatBits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
}

function doubleBits(value) {
  const bytes = Buffer.alloc(8);
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString();
}

function float(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(value);
  return bytes.readFloatLE();
}

function double(value) {
  const bytes = Buffer.alloc(8);
  bytes.writeBigUInt64LE(BigInt(value));
  return bytes.readDoubleLE();
}

function scenarios() {
  const cases = [];
  const add = (name, changes = {}) => cases.push({
    name, cache: true, native: false, primeWidth: false, primeBounds: false,
    repeats: 1, join: false, cap: false, pending: true, mode: 0,
    font: floatBits(14), ratio: floatBits(0.12), factor: doubleBits(0.5),
    transform: [1, 0, 0, 1, 7, 13].map(floatBits),
    fill: [255, 255, 255], stroke: [0, 0, 0], grayscale: false, tint: [0, 0, 0, 0],
    text: Buffer.from('Basic').toString('hex'), ...changes,
  });
  for (const cache of [false, true])
    for (const native of [false, true])
      for (const primeWidth of [false, true])
        for (const primeBounds of [false, true])
          for (const ratio of [-1, -0, 0, 0.12, 1, NaN])
            add(`gates-${cache}-${native}-${primeWidth}-${primeBounds}-${ratio}`,
              { cache, native, primeWidth, primeBounds, ratio: floatBits(ratio), repeats: 3 });
  for (const font of [-Infinity, -16, -1, -0, 0, 1e-20, 0.5, 6, 13.999999,
    14, 16, 16.000002, 100000, Infinity, NaN])
    for (const ratio of [-Infinity, -1e20, -0, 0, 0.12, 1, 1e20, Infinity, NaN])
      for (const native of [false, true])
        add(`numeric-${font}-${ratio}-${native}`, {
          font: floatBits(font), ratio: floatBits(ratio), native, cache: false });
  for (const factor of [-Infinity, -1, -0, 0, 1e-20, 0.5, 1e20, Infinity, NaN])
    for (const pending of [false, true])
      add(`width-${factor}-${pending}`, { factor: doubleBits(factor), mode: 1, pending,
        ratio: floatBits(0) });
  for (const text of ['', '\0', 'before\0after', '\u73a9\u5bb6\ud83c\udf38', 'x'.repeat(256)])
    for (const cache of [false, true])
      for (const native of [false, true])
        add(`text-${Buffer.from(text).toString('hex')}-${cache}-${native}`, {
          text: Buffer.from(text).toString('hex'), cache, native });
  for (const join of [false, true])
    for (const cap of [false, true])
      for (const grayscale of [false, true])
        for (const tint of [[0, 0, 0, 0], [20, 40, 60, 128], [9, 10, 11, 255]])
          add(`style-${join}-${cap}-${grayscale}-${tint.join('-')}`, {
            join, cap, grayscale, tint, native: true,
            fill: [12, 123, 234], stroke: [245, 134, 23] });
  return cases;
}

function rotatedScenarios() {
  const base = scenarios();
  const cases = base.map(item => ({
    ...item, center: [27, -27].map(floatBits), rotation: floatBits(Math.PI / 8),
    widthStep: doubleBits(0),
    synchronized: [11, 12, 13, 14, 15, 16].map(floatBits),
  }));
  const add = (name, changes) => cases.push({ ...cases[0], name, ...changes });
  for (const cache of [false, true])
    for (const rotation of [
      -Infinity, -1e30, -Math.PI, -Math.PI / 8, -1.1920928955078125e-7,
      -0, 0, 1e-40, 1.1920928244535389e-7, 1.1920928955078125e-7,
      1.1920930376163597e-7, Math.PI / 16, Math.PI / 8, Math.PI, 1e30,
      Infinity, NaN,
    ])
      add(`rotation-threshold-${cache}-${rotation}`, {
        cache, rotation: floatBits(rotation), repeats: 2,
      });
  for (const parent of [
    [2, -3, 0.25, 4, 11, -17], [-0, 0, -0, 0, -0, 0],
    ...Array.from({ length: 6 }, (_, channel) =>
      [Infinity, -Infinity, NaN].map(value =>
        [1, 2, 3, 4, 5, 6].map((item, index) => index === channel ? value : item))).flat(),
  ])
    for (const rotation of [0, Math.PI / 8])
      add(`affine-${parent.map(floatBits)}-${rotation}`, {
        transform: parent.map(floatBits), rotation: floatBits(rotation),
      });
  for (const value of [-Infinity, -1e30, -0, 0, 1e-40, 1e30, Infinity, NaN])
    for (const rotation of [0, Math.PI / 8])
      add(`center-${value}-${rotation}`, {
        center: [value, -value].map(floatBits), rotation: floatBits(rotation),
      });
  for (const [name, synchronized] of [
    ['equal', [1, 0, 0, 1, 9.5, -36.79999923706055]],
    ['signed-zero', [1, -0, 0, 1, 9.5, -36.79999923706055]],
  ])
    add(`synchronized-${name}`, {
      rotation: floatBits(0), ratio: floatBits(0), synchronized: synchronized.map(floatBits),
      transform: [1, 0, 0, 1, 0, 0].map(floatBits),
    });
  for (const cache of [false, true])
    for (const primeWidth of [false, true])
      for (const rotation of [0, Math.PI / 8])
        for (const step of [-0.125, 0.25, 10])
          add(`changing-width-${cache}-${primeWidth}-${rotation}-${step}`, {
            cache, primeWidth, rotation: floatBits(rotation),
            widthStep: doubleBits(step), repeats: 3,
          });
  return cases;
}

// Original-only locations remain in this analysis tool, never in client code.
export async function openMeasuredTextDrawOriginal(module, item) {
  let e;
  const imports = {}, events = [];
  let boundsSequence = 0, widthSequence = 0;
  const heap = () => new Uint8Array(e.Nf.buffer);
  const view = () => new DataView(e.Nf.buffer);
  const get = at => view().getUint32(at, true);
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      assert.equal(entry.module, 'a');
      if (entry.name === 'Ka') {
        const [destination, source, length] = args;
        assert(destination >= 0 && source >= 0 && length >= 0);
        assert(destination + length <= heap().length && source + length <= heap().length);
        heap().copyWithin(destination, source, source + length);
        return destination;
      }
      if (entry.name === 'a') {
        if (args[0] === 4614591) return Number(item.cache);
        if (args[0] === 4632542) return Number(item.native);
        if (args[0] === 4614332) {
          const at = args[2], font = view().getFloat64(at, true);
          const sequence = ++boundsSequence;
          const top = Math.fround(Math.fround(font * Math.fround(-0.8)) +
            Math.fround(sequence * 0.125));
          const bottom = Math.fround(Math.fround(font * Math.fround(0.2)) +
            Math.fround(sequence * 0.25));
          view().setFloat32(get(at + 8), top, true);
          view().setFloat32(get(at + 12), bottom, true);
          events.push(['b', floatBits(font), floatBits(top), floatBits(bottom), get(4648944)]);
          return 0;
        }
      }
      if (entry.name === 'c' && args[0] === 4614462) {
        const at = args[2], font = view().getFloat64(at, true), length = get(at + 12);
        const factor = double(item.factor);
        let width = item.mode ? factor : length * font * factor;
        if (item.widthStep && double(item.widthStep) !== 0)
          width += double(item.widthStep) * ++widthSequence;
        events.push(['w', floatBits(font), doubleBits(width), 0, get(4648944)]);
        return width;
      }
      throw new Error(`Undeclared text draw import ${entry.name}(${args})`);
    };
  }
  ({ exports: e } = await WebAssembly.instantiate(module, imports));
  const allocate = size => {
    const at = e.Qf(Math.max(size, 16));
    assert(at > 0 && at + size <= heap().length);
    heap().fill(0, at, at + size);
    return at;
  };
  const assign = (at, value) => {
    const input = Buffer.from(value, 'hex'), source = allocate(input.length + 1);
    heap().set(input, source);
    e.observe_assign(at, source, input.length);
    e.Pf(source);
  };
  heap()[6244104] = 1;
  for (const offset of [0, 12, 24, 36, 104, 116])
    view().setFloat32(6243872 + offset, 1, true);
  view().setFloat64(6243872 + 168, 1, true);
  view().setUint32(6244100, 9, true);
  heap()[4649505] = Number(item.cache);
  const text = allocate(64), canvas = allocate(256), scratch = allocate(16);
  assign(text + 20, item.text);
  view().setUint32(text + 44, item.font, true);
  view().setUint32(text + 40, item.ratio, true);
  heap().set(item.fill, text + 32);
  heap().set(item.stroke, text + 35);
  for (const [index, value] of item.transform.entries())
    view().setUint32(canvas + index * 4, value, true);
  for (const [index, value] of [11, 12, 13, 14, 15, 16].entries())
    view().setFloat32(canvas + 24 + index * 4, value, true);
  if (item.synchronized)
    for (const [index, value] of item.synchronized.entries())
      view().setUint32(canvas + 24 + index * 4, value, true);
  heap()[canvas + 48] = Number(item.pending);
  heap()[canvas + 56] = Number(item.join);
  view().setUint32(canvas + 52, Number(item.cap), true);
  view().setFloat64(canvas + 168, 1, true);
  heap()[canvas + 192] = Number(item.grayscale);
  heap().set(item.tint, canvas + 216);
  view().setUint32(canvas + 228, 77, true);
  if (item.primeWidth) e.observe_measure(text);
  if (item.primeBounds) e.observe_bounds(scratch, float(item.font));
  const observe = () => {
    const before = Buffer.from(heap().subarray(canvas, canvas + 178));
    if (item.center) before[48] = 1;
    view().setUint32(4648944, 0, true);
    events.length = 0;
    if (item.center)
      e.observe_draw(text, canvas, ...item.center.map(float), float(item.rotation));
    else e.observe_draw(text, canvas);
    assert.deepEqual(Buffer.from(heap().subarray(canvas, canvas + 178)), before,
      'Original restores its saved drawing state');
    const begin = get(4648952), length = get(4648944);
    return [Buffer.from(heap().subarray(begin, begin + length)).toString('hex'),
      heap()[text + 4], structuredClone(events)];
  };
  return { observe };
}

export function canonicalCommands(hex, binaryText = false) {
  if (binaryText) return hex;
  const bytes = Buffer.from(hex, 'hex');
  for (const command of decodeCanvasCommands(bytes))
    for (const operand of command.operands)
      if (operand.type === 'f' && Number.isNaN(operand.value))
        bytes.writeUInt32LE(0x7fc00000, operand.offset);
  return bytes.toString('hex');
}

function equal(left, right) {
  if (Array.isArray(left))
    return Array.isArray(right) && left.length === right.length &&
      left.every((value, index) => equal(value, right[index]));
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
    stdio: [stdin ?? 'ignore', 'pipe', 'pipe'], encoding: 'utf8',
    maxBuffer: 64 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function probeMeasuredTextDraw({
  sdk = null, sanitize = false, rotated = false,
} = {}) {
  assert(!(sdk && sanitize));
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = addFunctionExports(wasm, {
    observe_draw: rotated ? 987 : 401,
    observe_measure: 389, observe_assign: 415, observe_bounds: 915,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const cases = rotated ? rotatedScenarios() : scenarios();
  const observations = [];
  for (const item of cases) {
    const original = await openMeasuredTextDrawOriginal(module, item);
    for (let repeat = 0; repeat < item.repeats; ++repeat)
      observations.push({ name: item.name, repeat,
        binaryText: Buffer.from(item.text, 'hex').includes(0),
        expected: original.observe() });
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-measured-text-draw-'));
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
    const sources = [...measuredTextDrawSources,
      ...(rotated ? ['client/ui/rotated_text.cpp'] : [])];
    execute(compiler, ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
      '-Wno-unknown-attributes',
      ...(rotated ? ['-DROTATED_MEASURED_TEXT_PROBE'] : []),
      '-fno-exceptions', '-fno-rtti', '-fno-fast-math', '-ffp-contract=off', '-Iclient',
      driver, ...sources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const inputPath = path.join(temporary, 'cases.txt');
    await fs.writeFile(inputPath, cases.map(item => [
      Number(item.cache), Number(item.native), Number(item.primeWidth),
      Number(item.primeBounds), item.repeats, Number(item.join), Number(item.cap),
      Number(item.pending), item.mode, item.font, item.ratio, item.factor,
      ...item.transform, ...item.fill, ...item.stroke, Number(item.grayscale),
      ...item.tint,
      ...(rotated ? [item.widthStep, ...item.center, item.rotation, ...item.synchronized] : []),
      `+${item.text}`,
    ].join(' ')).join('\n') + '\n');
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
      row.matches = canonicalCommands(row.expected[0], row.binaryText) ===
        canonicalCommands(row.candidate[0], row.binaryText) &&
        equal(row.expected.slice(1), row.candidate.slice(1));
      if (!row.matches) mismatches.push(index);
    }
    return {
      schema: rotated ? 'client.rotated-text-differential/1'
        : 'client.measured-text-draw-differential/1', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain, cases, observations, mismatches,
      candidateSources: await Promise.all([
        ...sources, 'client/ui/checkbox.hpp',
        ...(rotated ? ['client/ui/rotated_text.hpp'] : []),
        'client/render/canvas_commands.hpp', 'client/render/text_measurement.hpp',
        'client/input/registry.hpp', 'client/input/rectangle.hpp', driver,
        'tools/client/recovery/measured-text-draw-probe.mjs',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        ...(rotated ? ['Whole original f987 executes without code/data changes, including its strict 2^-23 rotation threshold, repeated measurement, f401 drawing and exact parent-affine restoration.'] : []),
        'Whole original f401 and f389/f915/string/color/Canvas writers execute with no rewritten function bodies.',
        'Declared native/fallback bounds and width hosts share values and record invocation order at exact Canvas byte positions.',
        'Initial width/bounds caches, join/cap gates and pending affine are explicit fixtures, not natural page ownership.',
        'Float command operands and measurement bits compare exactly except equivalent NaN payloads; binary-text command bytes compare without decoding.',
        'The original saved drawing-state bytes restore exactly after every draw.',
        'No browser pixel equivalence, raster surface lifetime, page lifecycle, server source, authorization or gameplay is asserted.',
      ],
    };
  } finally { await fs.rm(temporary, { recursive: true, force: true }); }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeMeasuredTextDraw({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
    rotated: process.argv.includes('--rotated'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), `${JSON.stringify(report, null, 2)}\n`,
    { flag: 'wx' });
  console.log(`${report.observations.length} draws; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
