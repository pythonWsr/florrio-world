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

// Evidence locators for the frozen original only. Not a candidate ABI.
const original = Object.freeze({
  promptPointer: 5456396,
  promptInitialized: 5456400,
  measurementContext: 6243872,
  measurementContextInitialized: 6244104,
  nativeBoundsInitialized: 4649482,
  cacheMeasurements: 4649505,
  commandSize: 4648944,
  commandData: 4648952,
  clockInitialized: 4648928,
  clockCached: 6236056,
  now: 6236048,
  capabilityInitialized: 5402656,
  capability: 5402655,
  accountInitialized: 5662552,
  accountConstructed: 5662553,
  accountPresent: 5662544,
  profileFresh: 5662554,
  displayedLevel: 5662388,
  profileSuppressesPasskey: 5662363,
  passkeySkipped: 4663825,
  operationMode: 5650720,
  operationInFlight: 5650721,
  inputGeneration: 5438104,
  timerStarted: 6245296,
  timerStart: 6245288,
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
  const functions = inventory.find(item => item.id === 3);
  const code = inventory.find(item => item.id === 10);
  const functionReader = new Reader(wasm, functions.payload, functions.end);
  const count = functionReader.unsigned(), functionEntries = functionReader.offset;
  const reader = new Reader(wasm, code.payload, code.end);
  assert.equal(reader.unsigned(), count);
  const bodiesBegin = reader.offset, hashes = [];
  let locals;
  for (let index = 0; index < count; ++index) {
    const length = reader.unsigned(), start = reader.offset;
    reader.take(length);
    hashes.push(sha256(wasm.subarray(start, start + length)));
    if (index + 362 !== 2238) continue;
    assert.equal(start, 2112269);
    const body = new Reader(wasm, start, start + length);
    assert.deepEqual(body.vector(item => [item.unsigned(), item.byte()]),
      [[78, 0x7f], [25, 0x7d], [7, 0x7c], [3, 0x7e]]);
    locals = wasm.subarray(start, body.offset);
  }
  reader.done();
  assert(locals);
  const slice = { function: 2238, type: 21, begin: 0x208e12, end: 0x20b3dc };
  const instructions = wasm.subarray(slice.begin, slice.end);
  const body = Buffer.concat([locals, instructions, Buffer.from([0x0b])]);
  const replacements = new Map([
    [3, Buffer.concat([leb(count + 1), wasm.subarray(functionEntries, functions.end),
      leb(slice.type)])],
    [10, Buffer.concat([leb(count + 1), wasm.subarray(bodiesBegin, code.end),
      leb(body.length), body])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(item => {
    const payload = replacements.get(item.id);
    return payload ? Buffer.concat([Buffer.from([item.id]), leb(payload.length), payload])
      : wasm.subarray(item.start, item.end);
  })]);
  const patched = addFunctionExports(appended, {
    observe_passkeyPromptConstruct: 362 + count,
    observe_passkeyPromptDraw: 3618,
    observe_passkeyPromptMeasure: 3619,
    observe_passkeyPromptInvalidate: 3616,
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
  assert.equal(verifier.unsigned(), count + 1);
  for (const expected of hashes) {
    assert.equal(sha256(verifier.take(verifier.unsigned())), expected);
  }
  return { bytes: patched.bytes, transformation: {
    kind: 'append-unchanged-passkey-required-constructor-slice',
    originalFunctionBodiesUnchanged: true,
    originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(hashes.join('\n'))),
    slice: { ...slice, instructionsSha256: sha256(instructions), bodySha256: sha256(body) },
    instrumentedSha256: sha256(patched.bytes),
    preservedSections, exports: patched.transformation.exports,
  } };
}

export async function openHomePasskeyPromptOriginal() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = instrument(wasm), measurements = [];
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
  const string = pointer => {
    const long = bytes[pointer + 11] > 127;
    const length = long ? get(pointer + 4) : bytes[pointer + 11];
    const data = long ? get(pointer) : pointer;
    return Buffer.from(bytes.slice(data, data + length)).toString('utf8');
  };
  const floats = (at, count) => Array.from({ length: count },
    (_, index) => view().getFloat32(at + index * 4, true));
  const atom = at => ({
    text: string(at + 20), fill: [...bytes.slice(at + 32, at + 35)],
    stroke: [...bytes.slice(at + 35, at + 38)],
    outlineRatio: view().getFloat32(at + 40, true),
    fontSize: view().getFloat32(at + 44, true),
  });
  const document = at => Array.from({ length: get(at + 4) }, (_, index) => {
    const line = get(at + 12) + index * 32;
    return {
      minimumHeight: view().getFloat32(line + 24, true),
      vertical: bytes[line + 28], horizontal: bytes[line + 29],
      runs: Array.from({ length: get(line) }, (_, runIndex) => {
        const run = get(line + 8) + runIndex * 56;
        assert.equal(bytes[run + 52], 0);
        return atom(run + 4);
      }),
    };
  });
  bytes[original.cacheMeasurements] = 1;
  bytes[original.nativeBoundsInitialized] = 1;
  bytes[original.measurementContextInitialized] = 1;
  initializeContext(original.measurementContext, 9);
  e.observe_passkeyPromptConstruct(0, 0, 0, 0);
  assert.equal(bytes[original.promptInitialized], 1);
  const prompt = get(original.promptPointer);
  assert(prompt > 0 && prompt + 1936 <= bytes.length);
  const construction = {
    title: atom(prompt + 8),
    primaryLabel: atom(prompt + 720),
    primaryColor: [...bytes.slice(prompt + 80, prompt + 83)],
    primaryProvider: bytes[prompt + 83],
    primarySize: floats(prompt + 776, 2),
    info: document(prompt + 788),
    warning: document(prompt + 808),
    skipLabel: atom(prompt + 1480),
    skipSize: floats(prompt + 1528, 2),
    alignment: get(prompt + 1540),
  };
  const context = alloc(240), constraints = alloc(64), measured = alloc(24);
  put(constraints + 24, context);
  const draw = (options = {}) => {
    const { now = 1000, capability = true, skipped = false, profileFresh = true,
      accountPresent = true, level = 50, profileSuppressesPasskey = false,
      operationMode = 0, operationInFlight = false, skipActivation,
      timerStarted, timerStart, clip = [-10000, -10000, 20000, 20000] } = options;
    bytes[original.capabilityInitialized] = 1;
    bytes[original.capability] = Number(capability);
    bytes[original.accountInitialized] = 1;
    bytes[original.accountConstructed] = 1;
    bytes[original.accountPresent] = Number(accountPresent);
    bytes[original.profileFresh] = Number(profileFresh);
    bytes[original.profileSuppressesPasskey] = Number(profileSuppressesPasskey);
    bytes[original.passkeySkipped] = Number(skipped);
    bytes[original.operationMode] = operationMode;
    bytes[original.operationInFlight] = Number(operationInFlight);
    put(original.inputGeneration, 7);
    put(prompt + 1296, skipActivation?.generation ?? 7);
    bytes[prompt + 1288] = Number(skipActivation?.primaryReleased ?? false);
    put(prompt + 1360, skipActivation?.completedTouches ?? 0);
    put(original.displayedLevel, level);
    bytes[original.clockInitialized] = 1;
    bytes[original.clockCached] = 1;
    view().setFloat64(original.now, now, true);
    if (timerStarted !== undefined) bytes[original.timerStarted] = Number(timerStarted);
    if (timerStart !== undefined) view().setFloat64(original.timerStart, timerStart, true);
    bytes.fill(0, context, context + 240);
    initializeContext(context, 77);
    (options.constraints ?? [640, 608, 640, 608]).forEach((value, index) =>
      number(constraints + index * 4, value));
    clip.forEach((value, index) => number(constraints + 28 + index * 4, value));
    const beforeMeasurements = measurements.length, beforeImports = state.calls.length;
    e.observe_passkeyPromptInvalidate(prompt);
    e.observe_passkeyPromptMeasure(measured, prompt, constraints);
    put(original.commandSize, 0);
    e.observe_passkeyPromptDraw(prompt, constraints);
    const raw = Buffer.from(bytes.slice(get(original.commandData),
      get(original.commandData) + get(original.commandSize)));
    const commands = decodeCanvasCommands(raw).map(command => ({
      opcode: command.opcode, operands: command.operands.map(operand => operand.value),
    }));
    return {
      options, measured: floats(measured, 6),
      timer: { started: Boolean(bytes[original.timerStarted]),
        start: view().getFloat64(original.timerStart, true) },
      skipped: Boolean(bytes[original.passkeySkipped]),
      skipLabel: atom(prompt + 1480), primaryLabel: atom(prompt + 720),
      commands,
      drawCommands: normalizeHomeReadyCommands(commands),
      commandsHex: raw.toString('hex'), commandsSha256: sha256(raw),
      measurements: measurements.slice(beforeMeasurements),
      imports: state.calls.slice(beforeImports),
      layout: floats(prompt + 1544, 96),
    };
  };
  return { construction, draw, transformation: patched.transformation,
    imports: state.calls, measurements };
}

export async function probeHomePasskeyPrompt() {
  const runtime = await openHomePasskeyPromptOriginal();
  const cases = [
    { name: 'first-visible', now: 1000, timerStarted: false },
    ...[1000.001, 1999.999, 2000, 9999.999, 10000, 10999.999, 11000, 12000]
      .map(now => ({ name: `countdown-${now}`, now })),
    { name: 'outside-clip-does-not-reset', now: 12000, capability: false,
      clip: [10000, 10000, 1, 1] },
    ...['capability', 'profileFresh', 'accountPresent'].map(key =>
      ({ name: `reset-${key}`, now: 12000, [key]: false })),
    { name: 'reset-skipped', now: 12000, skipped: true },
    { name: 'reset-low-level', now: 12000, level: 49 },
    { name: 'reset-profile-suppression', now: 12000, profileSuppressesPasskey: true },
    { name: 'restart-after-reset', now: 20000 },
    { name: 'unsigned-level', now: 21000, level: 0xffffffff },
    { name: 'negative-elapsed', now: 19000 },
    { name: 'outside-clip-does-not-start', now: 30000, timerStarted: false,
      clip: [10000, 10000, 1, 1] },
    { name: 'skip-clipped-only-does-not-start', now: 35000,
      clip: [-1000, -1000, 2000, 1100] },
    { name: 'visible-again-starts', now: 40000 },
    { name: 'mode-two-disabled-primary', now: 40000, operationMode: 2 },
    { name: 'operation-in-flight', now: 40000, operationInFlight: true },
    { name: 'linked-primary', now: 40000, profileSuppressesPasskey: true },
    { name: 'early-skip-not-activated', now: 40000,
      skipActivation: { primaryReleased: true } },
    { name: 'stale-skip-not-activated', now: 50000,
      skipActivation: { generation: 6, primaryReleased: true } },
    { name: 'skip-release', now: 50000, skipActivation: { primaryReleased: true } },
    { name: 'skip-touch', now: 50000, skipActivation: { completedTouches: 1 } },
  ];
  const observations = cases.map(({ name, ...options }) => ({ name, ...runtime.draw(options) }));
  return {
    schema: 'client.home-passkey-prompt-original/1',
    build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    transformation: runtime.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    construction: runtime.construction, observations,
    imports: runtime.imports, measurements: runtime.measurements,
    result: 'observed-not-accepted',
    limitations: [
      'The unchanged constructor slice is called outside natural startup.',
      'Text width is a declared half-font-per-codepoint host metric, not browser font acceptance.',
      'Identity, account, browser capability and clock guards are explicit fixture preconditions.',
      'Skip activation uses declared completed-control fixtures, not natural browser pointer dispatch.',
      'No primary activation, reliable request, WebAuthn request or real account operation is invoked.',
      'This observes prompt content, measurements, commands and countdown, not complete natural homepage.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 || (args.length === 2 && args[0] === '--out' && args[1]));
  const report = await probeHomePasskeyPrompt();
  if (args.length) {
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`);
    console.log(output);
  } else {
    console.log(JSON.stringify(report, null, 2));
  }
}
