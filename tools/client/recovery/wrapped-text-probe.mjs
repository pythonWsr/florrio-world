import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports } from './original-runner.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
export const wrappedTextSources = [
  'client/ui/wrapped_text.cpp', 'client/core/byte_memory.cpp',
  'client/render/text_measurement.cpp', 'client/ui/checkbox.cpp',
  'client/render/canvas_commands.cpp', 'client/input/registry.cpp',
  'client/input/rectangle.cpp',
];

function execute(command, arguments_, input) {
  const result = spawnSync(command, arguments_, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 32 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function floatBits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
}

function fromFloatBits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(Number(value));
  return bytes.readFloatLE();
}

function fromDoubleBits(value) {
  const bytes = Buffer.alloc(8);
  bytes.writeBigUInt64LE(BigInt(value));
  return bytes.readDoubleLE();
}

function doubleBits(value) {
  const bytes = Buffer.alloc(8);
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString();
}

export async function openWrappedTextOriginal({ widthFactor = 0.5, widthBias = 0 } = {}) {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_wrap: 789,
    observe_string_assign: 415,
    observe_text_width: 389,
    observe_wrapped_draw: 848,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const imports = {}, measurements = [];
  let exports;
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      const memory = new Uint8Array(exports.Nf.buffer);
      if (entry.module === 'a' && entry.name === 'Ka') {
        const [destination, source, length] = args;
        memory.copyWithin(destination, source, source + length);
        return destination;
      }
      if (entry.module === 'a' && entry.name === 'c' && args[0] === 4614462) {
        const descriptor = args[2], view = new DataView(memory.buffer);
        const fontSize = view.getFloat64(descriptor, true);
        const pointer = view.getUint32(descriptor + 8, true);
        const length = view.getUint32(descriptor + 12, true);
        const bytes = Buffer.from(memory.subarray(pointer, pointer + length));
        const width = bytes.length * fontSize * widthFactor + widthBias;
        measurements.push({ hex: bytes.toString('hex'), fontSize, width });
        return width;
      }
      throw new Error(`Undeclared wrapping import ${entry.module}.${entry.name}(${args})`);
    };
  }
  exports = (await WebAssembly.instantiate(module, imports)).exports;
  const memory = new Uint8Array(exports.Nf.buffer), view = new DataView(memory.buffer);
  const get32 = at => view.getUint32(at, true);
  const put32 = (at, value) => view.setUint32(at, value >>> 0, true);
  const putFloat = (at, value) => view.setFloat32(at, value, true);
  const allocate = size => {
    const pointer = exports.Qf(Math.max(size, 16));
    assert(pointer > 0 && pointer + size <= memory.length);
    memory.fill(0, pointer, pointer + size);
    return pointer;
  };
  // Original-only evidence locators, never used by candidate code.
  const context = allocate(240);
  for (const offset of [0, 12, 24, 36, 104, 116]) putFloat(context + offset, 1);
  view.setFloat64(context + 168, 1, true);
  putFloat(context + 72, 16);
  put32(context + 228, 9);
  put32(4649508, context);
  memory[4649505] = 1;
  memory[4649482] = 1;
  memory[6244104] = 1;
  for (const offset of [0, 12, 24, 36, 104, 116]) putFloat(6243872 + offset, 1);
  view.setFloat64(6243872 + 168, 1, true);
  put32(6244100, 9);
  const assign = (owner, text) => {
    const bytes = typeof text === 'string' ? Buffer.from(text, 'utf8') : Buffer.from(text);
    const source = allocate(bytes.length + 1);
    memory.set(bytes, source);
    exports.observe_string_assign(owner + 4, source, bytes.length);
    putFloat(owner + 16, Number.NaN);
  };
  const make = (text, fontSize = 16) => {
    const owner = allocate(32);
    putFloat(owner, fontSize);
    assign(owner, text);
    return owner;
  };
  const nativeBytes = pointer => {
    const long = memory[pointer + 11] > 127;
    const length = long ? get32(pointer + 4) : memory[pointer + 11];
    const data = long ? get32(pointer) : pointer;
    return Buffer.from(memory.subarray(data, data + length));
  };
  const snapshot = owner => Array.from({ length: get32(owner + 20) }, (_, index) => {
    const descriptor = get32(owner + 28) + index * 48;
    return {
      hex: nativeBytes(descriptor + 20).toString('hex'),
      fontSize: view.getFloat32(descriptor + 44, true),
      outlineRatio: view.getFloat32(descriptor + 40, true),
      fill: Array.from(memory.subarray(descriptor + 32, descriptor + 35)),
      stroke: Array.from(memory.subarray(descriptor + 35, descriptor + 38)),
    };
  });
  const wrap = (owner, width) => {
    const start = measurements.length;
    exports.observe_wrap(owner, width);
    return { lines: snapshot(owner), measurements: measurements.slice(start) };
  };
  const measure = owner => {
    const start = measurements.length;
    let width = 0, height = 0;
    for (let index = 0; index < get32(owner + 20); ++index) {
      const descriptor = get32(owner + 28) + index * 48;
      const font = view.getFloat32(descriptor + 44, true);
      const outline = view.getFloat32(descriptor + 40, true);
      const stroke = Math.fround(font * outline);
      const doubled = Math.fround(stroke + stroke);
      const integer = Math.abs(doubled) < 2 ** 31 ? Math.trunc(doubled) : -(2 ** 31);
      const lineWidth = Math.fround(exports.observe_text_width(descriptor) + (integer << 1));
      if (width < lineWidth) width = lineWidth;
      height = Math.fround(height + Math.fround(font * 1.4));
    }
    return { extent: { width, height }, measurements: measurements.slice(start) };
  };
  const draw = (owner, {
    width = 1000, clip = [-10000, -10000, 20000, 20000],
    origin = [0, 0], allocated = [1000, 1000],
    transform = [1, 0, 0, 1, 0, 0], roundJoin = false, roundCap = false,
  } = {}) => {
    const drawing = allocate(240), placement = allocate(64);
    for (const offset of [0, 12, 104, 116]) putFloat(drawing + offset, 1);
    transform.forEach((value, index) => putFloat(drawing + index * 4, value));
    view.setFloat64(drawing + 168, 1, true);
    put32(drawing + 228, 77);
    put32(drawing + 52, Number(roundCap));
    memory[drawing + 56] = Number(roundJoin);
    putFloat(placement, width);
    put32(placement + 24, drawing);
    [...clip, ...origin, ...allocated].forEach((value, index) =>
      putFloat(placement + 28 + index * 4, value));
    const before = measurements.length;
    put32(4648944, 0);
    exports.observe_wrapped_draw(owner, placement);
    const raw = Buffer.from(memory.subarray(get32(4648952),
      get32(4648952) + get32(4648944)));
    return {
      lines: snapshot(owner), measurements: measurements.slice(before),
      commandsHex: raw.toString('hex'),
      commands: decodeCanvasCommands(raw).map(command => ({
        opcode: command.opcode, operands: command.operands.map(operand => operand.value),
      })),
    };
  };
  return { make, assign, wrap, measure, draw, snapshot, measurements,
    transformation: patched.transformation };
}

export function wrappedTextCases() {
  const values = [
    ['empty', ''], ['ascii-word', 'abcdefghijk'],
    ['ascii-spaces', '  alpha  beta gamma  '],
    ['newlines', '\nalpha\n\nbeta\n'],
    ['cr-tab', 'a\rb\tc d'], ['punctuation', 'alpha,beta-gamma.delta/epsilon'],
    ['cjk', '\u4e2d\u6587\u6587\u5b57\u4e16\u754c'],
    ['zero-width-space', 'alpha\u200bbeta\u200bgamma'],
    ['utf8-unbroken', '\u00e9\u00e0\u00e8\u00f6\u00fc'],
    ['supplementary', '\u{1f600}\u{1f642}\u{20000}\u{20001}'],
    ['embedded-nul', Buffer.from([97, 0, 98, 32, 99])],
    ['invalid-utf8', Buffer.from([0x61, 0xc0, 0xaf, 0x62, 0xed, 0xa0, 0x80, 0x63])],
  ];
  const cases = values.flatMap(([name, text]) => [0, 1, 8, 16, 24, 40, 80, 1000].map(width => ({
    name: `${name}-${width}`, hex: Buffer.from(text).toString('hex'), fontSize: 16, width,
  })));
  const boundaries = [
    0x0c82, 0x0cf3, 0x200b, 0x2e80, 0x2fe0, 0x2ff0, 0x3100, 0x3105,
    0x312d, 0x3190, 0xa000, 0xf900, 0xfb00, 0xfe30, 0xfe50, 0x20000,
    0x2a6d7, 0x2a700, 0x2b820, 0x2f800, 0x2fa20,
  ];
  for (const boundary of boundaries) {
    for (const offset of [-1, 0, 1]) {
      const scalar = boundary + offset, char = String.fromCodePoint(scalar);
      for (const width of [0, 30, 70]) cases.push({
        name: `boundary-${scalar.toString(16)}-${width}`,
        hex: Buffer.from(`ab${char}cd${char}ef`).toString('hex'), fontSize: 16, width,
      });
    }
  }
  for (const fontSize of [-16, 0, 4.166667, 8.333334, 18, 32]) {
    for (const width of [-10, 0, 2 ** -24, 10, 20, 40, 100]) cases.push({
      name: `font-${fontSize}-${width}`, hex: Buffer.from('a,b c-d.e').toString('hex'),
      fontSize: Math.fround(fontSize), width: Math.fround(width),
    });
  }
  return [
    ...cases.map(item => ({
      ...item, nextWidth: item.width === 0
        ? 2 ** -25
        : fromFloatBits(floatBits(item.width) + (item.width > 0 ? 1 : -1)),
    })),
    ...[2 ** -25, 2 ** -24, 2 ** -23, -(2 ** -24)].map(nextWidth => ({
      name: `epsilon-${nextWidth}`, hex: Buffer.from('a,b c-d.e').toString('hex'),
      fontSize: 16, width: 0, nextWidth,
    })),
  ];
}

export async function observeWrappedText() {
  const observations = [], transformations = [];
  for (const profile of [
    { widthFactor: 0.5, widthBias: 0 },
    { widthFactor: 0.5, widthBias: 2 ** -30 },
    { widthFactor: 0.35, widthBias: -0.25 },
  ]) {
    const original = await openWrappedTextOriginal(profile);
    transformations.push({ ...profile, ...original.transformation });
    for (const fixture of wrappedTextCases()) {
      const owner = original.make(Buffer.from(fixture.hex, 'hex'), fixture.fontSize);
      const initial = original.wrap(owner, fixture.width);
      const measured = original.measure(owner);
      const repeated = original.wrap(owner, fixture.width);
      const remeasured = original.measure(owner);
      const resized = original.wrap(owner, fixture.nextWidth);
      const resizedMeasured = original.measure(owner);
      assert.equal(repeated.measurements.length, 0);
      assert.equal(remeasured.measurements.length, 0);
      assert.deepEqual(repeated.lines, initial.lines);
      observations.push({
        ...profile, ...fixture, initial, measured, repeated, remeasured,
        resized, resizedMeasured,
      });
    }
  }
  return {
    schema: 'client.wrapped-text-observation/1',
    build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    transformations,
    authority: 'Original code and data unchanged; byte-length width-host fixture.',
    observations,
  };
}

function parseCandidate(line) {
  const tokens = line.trim().split(' ');
  let cursor = 0;
  const number = () => Number(tokens[cursor++]);
  const hex = () => {
    const value = tokens[cursor++];
    return value === '-' ? '' : value;
  };
  const state = () => {
    const lines = Array.from({ length: number() }, () => ({
      hex: hex(), fontSize: fromFloatBits(tokens[cursor++]),
      outlineRatio: Math.fround(0.12), fill: [255, 255, 255], stroke: [0, 0, 0],
    }));
    const measurements = Array.from({ length: number() }, () => ({
      hex: hex(), fontSize: fromFloatBits(tokens[cursor++]),
      width: fromDoubleBits(tokens[cursor++]),
    }));
    return { lines, measurements };
  };
  const measuredState = () => {
    const width = fromFloatBits(tokens[cursor++]), height = fromFloatBits(tokens[cursor++]);
    const measurements = Array.from({ length: number() }, () => ({
      hex: hex(), fontSize: fromFloatBits(tokens[cursor++]),
      width: fromDoubleBits(tokens[cursor++]),
    }));
    return { extent: { width, height }, measurements };
  };
  const initial = state(), measured = measuredState(), repeated = state(),
    remeasured = measuredState(), resized = state(), resizedMeasured = measuredState();
  assert.equal(cursor, tokens.length);
  return { initial, measured, repeated, remeasured, resized, resizedMeasured };
}

export async function probeWrappedText({ emscripten = false } = {}) {
  const observed = await observeWrappedText();
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-wrapped-text-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      ...(emscripten ? [
        '--cache', path.join(root, 'build/client/emscripten-cache'),
        '-sENVIRONMENT=node', '-sWASM_ASYNC_COMPILATION=0', '-sEXIT_RUNTIME=1',
      ] : []),
      '-Iclient', 'tests/client/wrapped-text-probe-driver.cpp',
      ...wrappedTextSources, '-o', executable,
    ]);
    const input = observed.observations.map(item =>
      [floatBits(item.fontSize), floatBits(item.width), floatBits(item.nextWidth),
        doubleBits(item.widthFactor),
        doubleBits(item.widthBias), item.hex || '-'].join(' ')).join('\n');
    const lines = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], `${input}\n`).trimEnd().split('\n');
    assert.equal(lines.length, observed.observations.length);
    const mismatches = [];
    const observations = lines.map((line, index) => {
      const original = observed.observations[index], candidate = parseCandidate(line);
      const expected = { initial: original.initial, measured: original.measured,
        repeated: original.repeated, remeasured: original.remeasured,
        resized: original.resized, resizedMeasured: original.resizedMeasured };
      const matches = isDeepStrictEqual(candidate, expected);
      const record = { index, ...original, candidate, matches };
      if (!matches) mismatches.push(record);
      return record;
    });
    return {
      ...observed, schema: 'client.wrapped-text-differential/1',
      candidateRuntime: emscripten ? 'emscripten-node' : 'native',
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all([
        ...wrappedTextSources, 'client/ui/wrapped_text.hpp',
        'tests/client/wrapped-text-probe-driver.cpp',
      ].map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Deterministic byte-length width fixture, not browser font acceptance.',
        'This component recovers wrapping only; markup syntax is not interpreted.',
        'The original owner and measurement context are constructed by an original-only probe.',
        'No browser frame, Ready action, gameplay entry or server operation is invoked.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  const report = await probeWrappedText();
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${report.observations.length} wrapping cases; ${report.mismatches.length} mismatches.`);
  console.log(output);
}
