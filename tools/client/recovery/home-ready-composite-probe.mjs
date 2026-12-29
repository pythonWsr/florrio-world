import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports, sections } from './original-runner.mjs';
import { Reader } from './wasm-inventory.mjs';
import { makeWorld } from './world-probe.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const original = Object.freeze({
  ready: 5648816,
  profileGuard: 5662552,
  profileInitialized: 5662553,
  profilePresent: 5662544,
  profileAuthorized: 5662554,
  nickname: 5650760,
  nicknameLength: 5650771,
  guestOverrideFirst: 5662361,
  guestOverrideSecond: 5662362,
  level: 5662388,
  biomeMask: 5661164,
  selectedBiome: 5661168,
  lockPresent: 5661296,
  lockDeadline: 5661288,
  owner: 5440336,
  ownerActive: 5440332,
  measurementContext: 6243872,
  measurementContextInitialized: 6244104,
  nativeBoundsInitialized: 4649482,
  cacheMeasurements: 4649505,
  commandSize: 4648944,
  commandData: 4648952,
});

function leb(value) {
  const output = [];
  do {
    const next = value % 128;
    value = Math.floor(value / 128);
    output.push(next | (value ? 128 : 0));
  } while (value);
  return Buffer.from(output);
}

function appendConstructor(wasm) {
  const inventory = sections(wasm);
  const section = id => {
    const result = inventory.find(item => item.id === id);
    assert(result);
    return result;
  };
  const functions = section(3), code = section(10);
  const functionReader = new Reader(wasm, functions.payload, functions.end);
  const count = functionReader.unsigned(), functionEntries = functionReader.offset;
  const codeReader = new Reader(wasm, code.payload, code.end);
  assert.equal(codeReader.unsigned(), count);
  const bodiesBegin = codeReader.offset, bodyHashes = [];
  let locals;
  for (let index = 0; index < count; ++index) {
    const length = codeReader.unsigned(), start = codeReader.offset;
    codeReader.take(length);
    bodyHashes.push(sha256(wasm.subarray(start, start + length)));
    if (index + 362 === 2238) {
      assert.equal(start, 2112269);
      assert.equal(start + length, 2187688);
      const reader = new Reader(wasm, start, start + length);
      assert.deepEqual(reader.vector(item => [item.unsigned(), item.byte()]),
        [[78, 0x7f], [25, 0x7d], [7, 0x7c], [3, 0x7e]]);
      locals = wasm.subarray(start, reader.offset);
    }
  }
  codeReader.done();
  assert(locals);
  const begin = 0x20d8f2, end = 0x20fd44;
  const instructions = wasm.subarray(begin, end);
  assert.equal(instructions.subarray(0, 2).toString('hex'), '2300');
  assert.equal(instructions.subarray(-2).toString('hex'), '2400');
  const body = Buffer.concat([locals, instructions, Buffer.from([0x0b])]);
  const replacements = new Map([
    [3, Buffer.concat([leb(count + 1),
      wasm.subarray(functionEntries, functions.end), leb(21)])],
    [10, Buffer.concat([leb(count + 1), wasm.subarray(bodiesBegin, code.end),
      leb(body.length), body])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(item => {
    const payload = replacements.get(item.id);
    return payload ? Buffer.concat([Buffer.from([item.id]), leb(payload.length), payload])
      : wasm.subarray(item.start, item.end);
  })]);
  const patched = addFunctionExports(appended, {
    observe_readyConstruct: 362 + count,
    observe_readyDraw: 3674,
    observe_readyMeasure: 2012,
    observe_primaryMeasure: 2011,
    observe_nicknameUpdate: 2010,
    observe_lockedUpdate: 1442,
    observe_readyInvalidate: 3672,
    observe_biomeChoicesVisible: 2009,
    observe_constructWorld: 1514,
    observe_consumeWorld: 1568,
  });
  const after = sections(patched.bytes);
  const preservedSections = inventory.filter(item => ![3, 7, 10].includes(item.id))
    .map(item => {
      const next = after.find(candidate => candidate.id === item.id);
      const digest = sha256(wasm.subarray(item.start, item.end));
      assert.equal(sha256(patched.bytes.subarray(next.start, next.end)), digest);
      return { section: item.id, sha256: digest };
    });
  const nextCode = after.find(item => item.id === 10);
  const reader = new Reader(patched.bytes, nextCode.payload, nextCode.end);
  assert.equal(reader.unsigned(), count + 1);
  for (const expected of bodyHashes) {
    assert.equal(sha256(reader.take(reader.unsigned())), expected);
  }
  return { bytes: patched.bytes, transformation: {
    kind: 'append-unchanged-ready-constructor-slice-and-test-exports',
    originalFunctionBodiesUnchanged: true,
    originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(bodyHashes.join('\n'))),
    constructor: { function: 2238, begin, end,
      instructionsSha256: sha256(instructions), bodySha256: sha256(body),
      stackAllocation: 4112, parameterType: 21 },
    instrumentedSha256: sha256(patched.bytes), preservedSections,
    exports: patched.transformation.exports,
  } };
}

export function normalizeHomeReadyCommands(commands, surface = 77) {
  const contexts = new Map();
  const context = id => {
    if (!contexts.has(id)) contexts.set(id, {
      style: {
        transform: [1, 0, 0, 1, 0, 0], fill: [0, 0, 0], stroke: [0, 0, 0],
        alpha: 1, fontSize: 10, textAlign: 0, lineWidth: 1,
      },
      saved: [], path: [],
    });
    return contexts.get(id);
  };
  const output = [];
  for (const { opcode, operands } of commands) {
    const [id, ...values] = operands;
    const current = context(id);
    let style = current.style;
    if (opcode === 3) current.saved.push(structuredClone(style));
    else if (opcode === 4) {
      assert(current.saved.length, `Unbalanced Canvas restore for surface ${id}`);
      current.style = current.saved.pop();
    } else if (opcode === 5) style.transform = [1, 0, 0, 1, 0, 0];
    else if (opcode === 6) style.transform = values;
    else if (opcode === 14) current.path = [];
    else if (opcode === 21) style.fill = values;
    else if (opcode === 22) style.stroke = values;
    else if (opcode === 25) style.alpha = values[0];
    else if (opcode === 30) current.path.push({
      transform: [...style.transform], rect: values.slice(0, 4), radii: values.slice(4),
    });
    else if (opcode === 33) style.lineWidth = values[0];
    else if (opcode === 42) style.fontSize = values[0];
    else if (opcode === 43) style.textAlign = values[0];
    else if (opcode === 8 && id === surface) {
      for (const shape of current.path) output.push({
        kind: 'rounded_rect', ...shape, color: [...style.fill], alpha: style.alpha,
      });
    } else if ((opcode === 40 || opcode === 41) && id === surface) {
      const draw = {
        kind: opcode === 40 ? 'fill_text' : 'stroke_text',
        transform: [...style.transform], at: values.slice(0, 2), text: values[2],
        fontSize: style.fontSize, textAlign: style.textAlign,
        color: [...(opcode === 40 ? style.fill : style.stroke)], alpha: style.alpha,
      };
      if (opcode === 41) draw.lineWidth = style.lineWidth;
      output.push(draw);
    }
  }
  for (const [id, current] of contexts) {
    assert.equal(current.saved.length, 0, `Unbalanced Canvas save for surface ${id}`);
  }
  return output;
}

export async function openHomeReadyCompositeOriginal() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = appendConstructor(wasm);
  const measurements = [];
  const state = await makeWorld(await WebAssembly.compile(patched.bytes), {
    hostImport({ module, name, args, exports }) {
      if (module === 'a' && name === 'c' && args[0] === 4614462) {
        const view = new DataView(exports.Nf.buffer), descriptor = args[2];
        const fontSize = view.getFloat64(descriptor, true);
        const pointer = view.getUint32(descriptor + 8, true);
        const length = view.getUint32(descriptor + 12, true);
        const text = Buffer.from(new Uint8Array(exports.Nf.buffer, pointer, length))
          .toString('utf8');
        const width = [...text].length * fontSize * 0.5;
        measurements.push({ text, fontSize, width });
        return width;
      }
      return undefined;
    },
  });
  const { e, alloc, get, put, view } = state;
  const bytes = new Uint8Array(e.Nf.buffer);
  const number = (at, value) => view().setFloat32(at, value, true);
  const initializeContext = (at, surface) => {
    for (const offset of [0, 12, 104, 116]) number(at + offset, 1);
    bytes[at + 48] = 1;
    view().setFloat64(at + 168, 1, true);
    put(at + 228, surface);
  };
  bytes[original.cacheMeasurements] = 1;
  bytes[original.nativeBoundsInitialized] = 1;
  bytes[original.measurementContextInitialized] = 1;
  initializeContext(original.measurementContext, 9);
  e.observe_readyConstruct(0, 0, 0, 0);
  assert.equal(bytes[5650512], 1);
  const context = alloc(240), constraints = alloc(64), measured = alloc(24);
  initializeContext(context, 77);
  put(constraints + 24, context);
  for (const [index, value] of [-10000, -10000, 20000, 20000].entries()) {
    number(constraints + 28 + index * 4, value);
  }
  const nativeString = pointer => {
    const long = bytes[pointer + 11] > 127;
    const length = long ? get(pointer + 4) : bytes[pointer + 11];
    return Buffer.from(bytes.slice(long ? get(pointer) : pointer,
      (long ? get(pointer) : pointer) + length)).toString('utf8');
  };
  const readFloats = (pointer, count) => Array.from({ length: count }, (_, index) =>
    view().getFloat32(pointer + index * 4, true));
  const configure = ({ mask = 31, locked = false, guestLimited = false } = {}) => {
    bytes[original.profileGuard] = 1;
    bytes[original.profileInitialized] = 1;
    bytes[original.profilePresent] = 1;
    bytes[original.profileAuthorized] = 1;
    bytes.fill(0, original.nickname, original.nickname + 12);
    if (!guestLimited) {
      bytes[original.nickname] = 65;
      bytes[original.nicknameLength] = 1;
    }
    bytes[original.guestOverrideFirst] = 0;
    bytes[original.guestOverrideSecond] = 0;
    put(original.level, 10);
    bytes[original.biomeMask] = mask;
    put(original.selectedBiome, 1);
    bytes[original.lockPresent] = 1;
    view().setFloat64(original.lockDeadline, locked ? 101 : 100, true);
    bytes[original.ownerActive] = 1;
    bytes[original.owner + 12] = 1;
    put(original.owner + 1396, state.renderer);
    view().setFloat64(state.renderer + 536, 100, true);
  };
  const draw = (options = {}) => {
    configure(options);
    bytes.fill(0, context, context + 240);
    initializeContext(context, 77);
    const constraintValues = options.constraints ?? [640, 608, 640, 608];
    constraintValues.forEach((value, index) => number(constraints + index * 4, value));
    const beforeMeasurement = measurements.length, beforeImports = state.calls.length;
    e.observe_readyInvalidate(original.ready);
    e.observe_readyMeasure(measured, original.ready + 8, constraints);
    put(original.commandSize, 0);
    e.observe_readyDraw(original.ready, constraints);
    const raw = Buffer.from(bytes.slice(get(original.commandData),
      get(original.commandData) + get(original.commandSize)));
    const commands = decodeCanvasCommands(raw).map(command => ({
      opcode: command.opcode, operands: command.operands.map(operand => operand.value),
    }));
    return {
      options, measured: readFloats(measured, 6),
      nickname: nativeString(original.ready + 40),
      lockedText: nativeString(original.ready + 1136),
      commands, commandsHex: raw.toString('hex'), commandsSha256: sha256(raw),
      drawCommands: normalizeHomeReadyCommands(commands),
      measurements: measurements.slice(beforeMeasurement),
      imports: state.calls.slice(beforeImports),
      layout: {
        composite: readFloats(original.ready + 1424, 66),
        primary: readFloats(original.ready + 780, 46),
      },
    };
  };
  return { draw, transformation: patched.transformation, imports: state.calls, measurements };
}

export async function probeHomeReadyComposite() {
  const runtime = await openHomeReadyCompositeOriginal();
  const observations = [];
  for (const mask of [0, 2, 31]) {
    for (const locked of [false, true]) {
      for (const guestLimited of [false, true]) {
        observations.push(runtime.draw({ mask, locked, guestLimited }));
      }
    }
  }
  return {
    schema: 'client.home-ready-composite-original/1',
    build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    transformation: runtime.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    observations,
    imports: runtime.imports,
    measurements: runtime.measurements,
    limitations: [
      'The original constructor block is called with zero-initialized locals outside natural startup.',
      'Account, active owner, time backing and profile fields are explicit controlled inputs.',
      'Text width is a declared half-font-per-codepoint host metric, not browser font acceptance.',
      'No Ready action or gameplay entry is invoked.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 || (args.length === 2 && args[0] === '--out' && args[1]));
  const report = await probeHomeReadyComposite();
  if (args.length) {
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`);
    console.log(output);
  } else {
    console.log(JSON.stringify(report, null, 2));
  }
}
