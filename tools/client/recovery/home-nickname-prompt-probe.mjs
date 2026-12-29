import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports, sections } from './original-runner.mjs';
import { Reader } from './wasm-inventory.mjs';
import { makeWorld } from './world-probe.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';
import { normalizeHomeReadyCommands } from './home-ready-composite-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const original = Object.freeze({
  prompt: 5326336,
  initialized: 5328008,
  input: 5324600,
  inputText: 5325256,
  errorAt: 5325440,
  errorText: 5325448,
  errorPresent: 5325464,
  now: 6236048,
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

function instrument(wasm) {
  const inventory = sections(wasm);
  const section = id => {
    const result = inventory.find(item => item.id === id);
    assert(result);
    return result;
  };
  const functions = section(3), code = section(10);
  const functionReader = new Reader(wasm, functions.payload, functions.end);
  const count = functionReader.unsigned(), functionEntries = functionReader.offset;
  const reader = new Reader(wasm, code.payload, code.end);
  assert.equal(reader.unsigned(), count);
  const bodiesBegin = reader.offset, hashes = [], locals = new Map();
  for (let index = 0; index < count; ++index) {
    const length = reader.unsigned(), start = reader.offset;
    reader.take(length);
    hashes.push(sha256(wasm.subarray(start, start + length)));
    if ([1633, 2238].includes(index + 362)) {
      const body = new Reader(wasm, start, start + length);
      const declarations = body.vector(item => [item.unsigned(), item.byte()]);
      if (index + 362 === 1633) {
        assert.equal(start, 1470943);
        assert.deepEqual(declarations, [[26, 0x7f], [3, 0x7e]]);
      } else {
        assert.equal(start, 2112269);
        assert.deepEqual(declarations,
          [[78, 0x7f], [25, 0x7d], [7, 0x7c], [3, 0x7e]]);
      }
      locals.set(index + 362, wasm.subarray(start, body.offset));
    }
  }
  reader.done();
  const slices = [
    { function: 1633, type: 11, begin: 0x16924d, end: 0x16935b },
    { function: 2238, type: 21, begin: 0x20b8e6, end: 0x20d8de },
  ];
  const bodies = slices.map(slice => {
    const instructions = wasm.subarray(slice.begin, slice.end);
    return Buffer.concat([locals.get(slice.function), instructions, Buffer.from([0x0b])]);
  });
  const replacements = new Map([
    [3, Buffer.concat([leb(count + bodies.length),
      wasm.subarray(functionEntries, functions.end), ...slices.map(item => leb(item.type))])],
    [10, Buffer.concat([leb(count + bodies.length), wasm.subarray(bodiesBegin, code.end),
      ...bodies.flatMap(body => [leb(body.length), body])])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(item => {
    const payload = replacements.get(item.id);
    return payload ? Buffer.concat([Buffer.from([item.id]), leb(payload.length), payload])
      : wasm.subarray(item.start, item.end);
  })]);
  const patched = addFunctionExports(appended, {
    observe_nicknameCharsets: 362 + count,
    observe_nicknameConstruct: 363 + count,
    observe_nicknameDraw: 3664,
    observe_nicknameMeasure: 2005,
    observe_nicknameInvalidate: 3661,
    observe_nicknameErrorUpdate: 1999,
    observe_inputValue: 463,
    observe_inputRemove: 5242,
    observe_stringAssign: 415,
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
  const verifier = new Reader(patched.bytes, nextCode.payload, nextCode.end);
  assert.equal(verifier.unsigned(), count + bodies.length);
  for (const expected of hashes) {
    assert.equal(sha256(verifier.take(verifier.unsigned())), expected);
  }
  return { bytes: patched.bytes, transformation: {
    kind: 'append-unchanged-nickname-constructor-and-charset-slices',
    originalFunctionBodiesUnchanged: true,
    originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(hashes.join('\n'))),
    slices: slices.map((slice, index) => ({
      ...slice,
      instructionsSha256: sha256(wasm.subarray(slice.begin, slice.end)),
      bodySha256: sha256(bodies[index]),
    })),
    instrumentedSha256: sha256(patched.bytes),
    preservedSections, exports: patched.transformation.exports,
  } };
}

export function normalizeHomeNicknameRectangles(commands, surface = 77) {
  const contexts = new Map(), output = [];
  for (const { opcode, operands: [id, ...values] } of commands) {
    if (!contexts.has(id)) contexts.set(id, {
      style: { transform: [1, 0, 0, 1, 0, 0], fill: [0, 0, 0],
        stroke: [0, 0, 0], alpha: 1, lineWidth: 1 },
      saved: [],
    });
    const context = contexts.get(id), style = context.style;
    if (opcode === 3) context.saved.push(structuredClone(style));
    else if (opcode === 4) {
      assert(context.saved.length, `Unbalanced Canvas restore for surface ${id}`);
      context.style = context.saved.pop();
    } else if (opcode === 5) style.transform = [1, 0, 0, 1, 0, 0];
    else if (opcode === 6) style.transform = values;
    else if (opcode === 21) style.fill = values;
    else if (opcode === 22) style.stroke = values;
    else if (opcode === 25) style.alpha = values[0];
    else if (opcode === 33) style.lineWidth = values[0];
    else if ((opcode === 19 || opcode === 20) && id === surface) {
      const command = {
        kind: opcode === 19 ? 'fill_rect' : 'stroke_rect',
        transform: [...style.transform], rect: values,
        color: [...(opcode === 19 ? style.fill : style.stroke)], alpha: style.alpha,
      };
      if (opcode === 20) command.lineWidth = style.lineWidth;
      output.push(command);
    }
  }
  for (const [id, context] of contexts) {
    assert.equal(context.saved.length, 0, `Unbalanced Canvas save for surface ${id}`);
  }
  return output;
}

export async function openHomeNicknamePromptOriginal() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = instrument(wasm), measurements = [];
  const inputs = new Map(), inputEvents = [];
  const cstring = (exports, pointer) => {
    const memory = new Uint8Array(exports.Nf.buffer);
    let end = pointer;
    while (end < memory.length && memory[end]) ++end;
    assert(end < memory.length);
    return Buffer.from(memory.subarray(pointer, end)).toString('utf8');
  };
  // This is the unchanged argument alignment rule of original JS Rc, line 33.
  const asmArguments = (exports, signature, descriptor) => {
    const memory = new Uint8Array(exports.Nf.buffer);
    const view = new DataView(exports.Nf.buffer), output = [];
    let word = descriptor >>> 2;
    for (let type; (type = memory[signature++]); ++word) {
      assert(type === 105 || type === 100, `Unobserved asm-const signature ${type}`);
      word += (type !== 105) & word;
      output.push(type === 105 ? view.getInt32(word * 4, true)
        : view.getFloat64(word++ * 4, true));
    }
    return output;
  };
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
      if (module !== 'a' || !['a', 'c', 'd'].includes(name)) return undefined;
      const [selector, signature, descriptor] = args;
      const values = asmArguments(exports, signature, descriptor);
      const event = { selector, signature: cstring(exports, signature), values };
      const input = () => {
        const value = inputs.get(values[0]);
        assert(value, `Unknown virtual input ${values[0]}`);
        return value;
      };
      if (selector === 4620760) {
        const handle = inputs.size;
        const value = cstring(exports, values[0]);
        inputs.set(handle, { handle, value, focused: false, selection: [0, 0] });
        inputEvents.push({ ...event, operation: 'create', handle, value });
        return handle;
      }
      if (selector === 4621192) {
        const [handle, x, y, width, height, fontSize, color, focused, padding,
          maxLength, heightRelative, centered, enabled] = values;
        Object.assign(input(), {
          focused: Boolean(focused),
          layout: { x, y, width, height, fontSize, color, padding, maxLength,
            heightRelative: Boolean(heightRelative), centered: Boolean(centered),
            enabled: Boolean(enabled) },
        });
        inputEvents.push({ ...event, operation: 'update', handle });
        return 0;
      }
      if (selector === 4622629) {
        const current = input().value, previous = cstring(exports, values[1]);
        inputEvents.push({ ...event, operation: 'poll', value: current,
          changed: current !== previous });
        if (current === previous) return 0;
        const text = Buffer.from(`${current}\0`), pointer = exports.Qf(text.length);
        assert(pointer > 0);
        new Uint8Array(exports.Nf.buffer).set(text, pointer);
        return pointer;
      }
      if (selector === 4622025) {
        input().value = cstring(exports, values[1]);
        inputEvents.push({ ...event, operation: 'set-value', value: input().value });
        return 0;
      }
      if (selector === 4622086) {
        const view = new DataView(exports.Nf.buffer);
        input().selection.forEach((value, index) =>
          view.setInt32(values[index + 1], value, true));
        inputEvents.push({ ...event, operation: 'get-selection' });
        return 0;
      }
      if (selector === 4622312) {
        input().selection = values.slice(1);
        inputEvents.push({ ...event, operation: 'set-selection' });
        return 0;
      }
      if ([4620695, 4620727, 4622740].includes(selector)) {
        input().focused = selector !== 4620695;
        inputEvents.push({ ...event, operation: input().focused ? 'focus' : 'blur' });
        return 0;
      }
      if (selector === 4621882) {
        input();
        inputs.delete(values[0]);
        inputEvents.push({ ...event, operation: 'remove' });
        return 0;
      }
      if ([4620506, 4620570, 4620634].includes(selector)) {
        inputEvents.push({ ...event, operation: 'cursor' });
        return 0;
      }
      if ([4626125, 4626467].includes(selector)) {
        inputEvents.push({ ...event, operation: selector === 4626125
          ? 'mobile-user-agent' : 'apple-user-agent', result: false });
        return 0;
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
  const string = pointer => {
    const long = bytes[pointer + 11] > 127;
    const length = long ? get(pointer + 4) : bytes[pointer + 11];
    const data = long ? get(pointer) : pointer;
    return Buffer.from(bytes.slice(data, data + length)).toString('utf8');
  };
  const assign = (at, text) => {
    const data = Buffer.from(text), pointer = alloc(data.length + 1);
    bytes.set(data, pointer);
    e.observe_stringAssign(at, pointer, data.length);
  };
  const floats = (at, count) => Array.from({ length: count },
    (_, index) => view().getFloat32(at + index * 4, true));
  bytes[original.cacheMeasurements] = 1;
  bytes[original.nativeBoundsInitialized] = 1;
  bytes[original.measurementContextInitialized] = 1;
  initializeContext(original.measurementContext, 9);
  e.observe_nicknameCharsets();
  e.observe_nicknameConstruct(0, 0, 0, 0);
  assert.equal(bytes[original.initialized], 1);
  const context = alloc(240), constraints = alloc(64), measured = alloc(24);
  put(constraints + 24, context);
  [-10000, -10000, 20000, 20000].forEach((value, index) =>
    number(constraints + 28 + index * 4, value));
  const draw = (options = {}) => {
    const { nickname = '', error = '', age = 0, now = 1000 } = options;
    assign(original.inputText, nickname);
    for (const input of inputs.values()) input.value = options.hostValue ?? nickname;
    assign(original.errorText, error);
    bytes[original.errorPresent] = error ? 1 : 0;
    view().setFloat64(original.errorAt, now - age, true);
    view().setFloat64(original.now, now, true);
    bytes.fill(0, context, context + 240);
    initializeContext(context, 77);
    if (options.transform) options.transform.forEach((value, index) =>
      number(context + index * 4, value));
    const pointer = options.pointer ?? {};
    const control = original.prompt + 96;
    put(control + 448, get(5438104) + Number(Boolean(pointer.stale)));
    bytes[control + 442] = Number(Boolean(pointer.hovered));
    bytes[control + 436] = Number(Boolean(pointer.down));
    bytes[control + 438] = 0;
    bytes[control + 440] = 0;
    put(control + 456, 0);
    put(control + 512, 0);
    (options.constraints ?? [640, 608, 640, 608]).forEach((value, index) =>
      number(constraints + index * 4, value));
    const beforeMeasurements = measurements.length, beforeImports = state.calls.length;
    const beforeInputEvents = inputEvents.length;
    e.observe_nicknameInvalidate(original.prompt);
    e.observe_nicknameMeasure(measured, original.prompt + 8, constraints);
    put(original.commandSize, 0);
    e.observe_nicknameDraw(original.prompt, constraints);
    const raw = Buffer.from(bytes.slice(get(original.commandData),
      get(original.commandData) + get(original.commandSize)));
    const commands = decodeCanvasCommands(raw).map(command => ({
      opcode: command.opcode, operands: command.operands.map(operand => operand.value),
    }));
    return {
      options, input: string(e.observe_inputValue(original.input)),
      measured: floats(measured, 6),
      title: string(original.prompt + 28),
      rules: [1008, 1056, 1104, 1152].map(offset => string(original.prompt + offset)),
      error: string(original.prompt + 1204),
      retainedError: {
        present: Boolean(bytes[original.errorPresent]),
        text: string(original.errorText),
        timestamp: view().getFloat64(original.errorAt, true),
      },
      commands, commandsHex: raw.toString('hex'), commandsSha256: sha256(raw),
      drawCommands: normalizeHomeReadyCommands(commands),
      inputRectangleCommands: normalizeHomeNicknameRectangles(commands),
      measurements: measurements.slice(beforeMeasurements),
      imports: state.calls.slice(beforeImports),
      inputEvents: inputEvents.slice(beforeInputEvents),
      virtualInputs: structuredClone([...inputs.values()]),
      layout: floats(original.prompt + 1240, 106),
      rowLayout: floats(original.prompt + 792, 46),
      buttonSize: floats(original.prompt + 776, 2),
    };
  };
  const filterBytes = Buffer.from(bytes.slice(444928, 445218));
  const filterText = filterBytes.toString('utf8');
  const filterLines = filterText.split('\n')
    .map(line => line.replace(/^[\t\n\v\f\r ]+|[\t\n\v\f\r ]+$/g, '')).filter(Boolean);
  return { draw, transformation: patched.transformation,
    imports: state.calls, measurements, inputEvents,
    removeInput() {
      const before = inputEvents.length;
      e.observe_inputRemove(original.input);
      return { events: inputEvents.slice(before),
        remaining: structuredClone([...inputs.values()]) };
    },
    bannedWords: {
      fileName: cstring(e, 368494),
      bytesHex: filterBytes.toString('hex'), byteLength: filterBytes.length,
      sha256: sha256(filterBytes), lines: filterLines,
      pattern: `(${filterLines.map(line => `(${line})`).join('|')})`,
      observedOptions: 517,
    } };
}

export async function probeHomeNicknamePrompt() {
  const runtime = await openHomeNicknamePromptOriginal();
  const observations = [];
  for (const nickname of ['', 'ab', 'abc', 'AbC_123', 'a--bc', 'a_-bc', 'a__bc',
    'a-_bc', 'ab_c', '_abc', 'abc-', 'a_b_c',
    '1234567890123', '12345678901234', 'trader', 'Tra_der', 'gambler', 'oracle',
    'xtrader', 'TRADERX', 'a b', 'abc!', 'a_b', '_ab', '___', 'abc\u00e9',
    'abc\u0000', 'shit', 'Sh_it', 'xxShitxx', 'fuuck', 'cass', 'class']) {
    observations.push(runtime.draw({ nickname }));
  }
  for (const age of [0, 10000, 10000.001]) {
    observations.push(runtime.draw({ nickname: 'abc', error: 'Nickname already taken.', age }));
  }
  const inputPolling = [
    runtime.draw({ nickname: 'abc', hostValue: 'MiX_123' }),
    runtime.draw({ nickname: 'abc', hostValue: '12345678901234' }),
    runtime.draw({ nickname: 'abc', hostValue: 'abc\u00e9' }),
  ];
  const inputRemoval = runtime.removeInput();
  const inputRecreation = runtime.draw({ nickname: 'abc' });
  const drawingFeedback = [];
  for (const nickname of ['abc', 'ab']) {
    for (const pointer of [
      { hovered: true }, { hovered: true, down: true },
      { hovered: true, stale: true },
    ]) drawingFeedback.push(runtime.draw({ nickname, pointer }));
  }
  const transformed = [
    [2, 0, 0, 2, 11, 17],
    [Math.fround(0.7), 0, 0, Math.fround(0.7), 305.125, 247.75],
    [0.25, 0, 0, 0.25, 101.5, 88.25],
  ].map(transform => runtime.draw({ nickname: 'abc', transform }));
  return {
    schema: 'client.home-nickname-prompt-original/1',
    build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    transformation: runtime.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    bannedWords: runtime.bannedWords,
    observations, inputPolling, inputRemoval, inputRecreation,
    drawingFeedback, transformed,
    imports: runtime.imports, measurements: runtime.measurements,
    inputEvents: runtime.inputEvents,
    result: 'observed-not-accepted',
    limitations: [
      'Original construction is called outside natural startup with zero-initialized locals.',
      'The original ASCII bitset initialization slice is executed without replacing its data.',
      'Text width is a declared half-font-per-codepoint host metric, not browser font acceptance.',
      'No activation, reliable request, Ready request or real account operation is invoked.',
      'The original input model is controlled directly; browser text input/focus is not accepted.',
      'A virtual non-Apple desktop input host records original native-input calls without DOM, focus callbacks, IME or touch.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 || (args.length === 2 && args[0] === '--out' && args[1]));
  const report = await probeHomeNicknamePrompt();
  if (args.length) {
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`);
    console.log(output);
  } else {
    console.log(JSON.stringify(report, null, 2));
  }
}
