import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, JS_SHA, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { sections } from './original-runner.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';
import { Reader } from './wasm-inventory.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/gameplay-controls-probe-driver.cpp';
const sources = ['client/input/gameplay_controls.cpp', 'client/input/gameplay_input.cpp',
  'client/input/keyboard.cpp'];
const candidatePaths = [driver, ...sources, 'client/input/gameplay_controls.hpp',
  'client/input/gameplay_input.hpp', 'client/input/keyboard.hpp'];
const candidateIdentities = () => Promise.all(candidatePaths.map(async source => ({
  path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
})));
const ranges = {
  connection: [0x263f01, 0x263f2b],
  ui: [0x263f2b, 0x263fac],
  buttons: [0x264041, 0x2642c5],
  movement: [0x26468a, 0x264983],
  rotation: [0x263fdb, 0x264025],
  keyboardArguments: [0x2646ed, 0x264767],
  pointerArguments: [0x2648a4, 0x264946],
};

// These addresses, original layouts and synthetic objects are evidence-only.
const A = { scratch: 8_000_000, owner: 8_001_000, session: 8_002_000,
  app: 8_004_000, currentView: 8_034_000, currentSlot: 8_034_100,
  entity: 8_035_000, transform: 8_036_000,
  selected: 8_038_000, virtualTable: 8_038_100,
  sceneSession: 8_039_000, sceneSlot: 8_041_000,
  sceneView: 8_041_100, primarySession: 8_042_000,
  primarySlot: 8_044_000, primaryView: 8_044_100,
  primaryEntity: 8_045_000, primaryComponent: 8_046_000 };
const G = { deviceCached: 5775561, mobile: 5775560, touchAvailable: 5775536,
  touchCount: 6568132, mouseOverride: 5775537, sceneInitialized: 6243840,
  sceneActive: 6243808, actionPrimary: 6243708, actionSecondary: 6243709,
  fallbackPrimary: 2340, fallbackSecondary: 2341,
  mousePrimary: 5774001, mouseSecondary: 5774002, held: 5774000,
  selectedUi: 5438096, modal: 5984005, pointerCapture: 4643876,
  settingsInitialized: 6245084, keyboardSetting: 6245074,
  invertAttack: 6245062, invertDefend: 6245064,
  tutorial: 6241332, rotationSetting: 6245092,
  sceneConnection: 6243728, fallbackConnection: 2360,
  primaryConnection: 6241368, warp: 5455692,
  fallbackFlag: 6243801, inactiveFallbackFlag: 2433,
  extraMode: 5471220, extraModeGate: 5471396,
  analogAngle: 6243704, analogMagnitude: 6243700,
  fallbackAngle: 2336, fallbackMagnitude: 2332 };
const scancodes = [4, 7, 26, 22, 80, 79, 82, 81, 44, 225, 229];

function leb(value) {
  const output = [];
  do {
    const next = value % 128;
    value = Math.floor(value / 128);
    output.push(next | (value ? 128 : 0));
  } while (value);
  return Buffer.from(output);
}

function constant(value) {
  const encoded = [...leb(value)];
  if (encoded.at(-1) & 64) {
    encoded[encoded.length - 1] |= 128;
    encoded.push(0);
  }
  return Buffer.from([0x41, ...encoded]);
}

const get = index => Buffer.from([0x20, index]);
const set = index => Buffer.from([0x21, index]);
const load = (opcode, offset = 0, align = 2) =>
  Buffer.from([opcode, align, ...leb(offset)]);
const store = (opcode, offset = 0, align = 2) =>
  Buffer.from([opcode, align, ...leb(offset)]);

function appendObservers(bytes) {
  const inventory = sections(bytes);
  const functions = inventory.find(item => item.id === 3);
  const code = inventory.find(item => item.id === 10);
  const exports = inventory.find(item => item.id === 7);
  const functionReader = new Reader(bytes, functions.payload, functions.end);
  const count = functionReader.unsigned(), typesStart = functionReader.offset;
  const types = Array.from({ length: count }, () => functionReader.unsigned());
  const codeReader = new Reader(bytes, code.payload, code.end);
  assert.equal(codeReader.unsigned(), count);
  const bodiesStart = codeReader.offset, bodies = [];
  for (let index = 0; index < count; ++index) {
    const size = codeReader.unsigned(), begin = codeReader.offset;
    if (index === 2416 - 362) {
      assert.equal(begin, 2506474);
      assert.equal(begin + size, 2514039);
    }
    bodies.push(codeReader.take(size));
  }
  codeReader.done();
  const locals = bodies[2416 - 362].subarray(0, 9);
  assert.equal(locals.toString('hex'), '04167f0b7d127c027e');
  const slice = name => bytes.subarray(...ranges[name]);
  const output = (local, offset, opcode = 0x36) =>
    Buffer.concat([constant(A.scratch), get(local), store(opcode, offset)]);
  const observers = [
    { name: 'connection', body: Buffer.concat([
      locals, constant(A.scratch), constant(0), store(0x36, 100),
      Buffer.from([0x02, 0x40]), slice('connection'),
      constant(A.scratch), constant(1), store(0x36, 100),
      Buffer.from([0x0b, 0x0b]),
    ]) },
    { name: 'ui', body: Buffer.concat([
      locals, constant(A.session), set(5), slice('ui'), output(10, 104),
      Buffer.from([0x0b]),
    ]) },
    { name: 'buttons', body: Buffer.concat([
      locals, constant(A.scratch), load(0x28, 104), set(10),
      slice('buttons'), output(12, 108), Buffer.from([0x0b]),
    ]) },
    { name: 'movement', body: Buffer.concat([
      locals, constant(A.owner), set(19),
      constant(A.scratch), load(0x28, 104), set(10),
      constant(A.scratch), load(0x28, 96), set(6),
      slice('movement'), Buffer.from([0x0b]),
      output(27, 112, 0x38), output(34, 116, 0x38), Buffer.from([0x0b]),
    ]) },
    { name: 'rotation', body: Buffer.concat([
      locals, slice('rotation'), output(22, 120), Buffer.from([0x0b]),
    ]) },
    { name: 'keyboard_arguments', body: Buffer.concat([
      locals, constant(A.scratch), load(0x28, 104), set(10),
      slice('keyboardArguments'), output(28, 124, 0x38),
      output(26, 128, 0x38), Buffer.from([0x0b]),
    ]) },
    { name: 'pointer_arguments', body: Buffer.concat([
      locals, constant(A.owner), set(19),
      constant(A.transform), load(0x2b, 360, 3), set(36),
      constant(A.transform), load(0x2b, 368, 3), set(37),
      slice('pointerArguments'), set(26), set(28),
      output(28, 124, 0x38), output(26, 128, 0x38), Buffer.from([0x0b]),
    ]) },
  ];
  const exportReader = new Reader(bytes, exports.payload, exports.end);
  const exportCount = exportReader.unsigned(), exportsStart = exportReader.offset;
  const additions = [...observers.map((item, index) => ({
    name: `observe_controls_${item.name}`, index: 362 + count + index,
  })), { name: 'observe_controls_keyboard_mode', index: 1560 },
  { name: 'observe_controls_atan', index: 651 }].map(item => {
    const name = Buffer.from(item.name);
    return Buffer.concat([leb(name.length), name, Buffer.from([0]), leb(item.index)]);
  });
  const replacements = new Map([
    [3, Buffer.concat([leb(count + observers.length),
      bytes.subarray(typesStart, functions.end),
      ...observers.map(() => leb(types[2416 - 362]))])],
    [7, Buffer.concat([leb(exportCount + additions.length),
      bytes.subarray(exportsStart, exports.end), ...additions])],
    [10, Buffer.concat([leb(count + observers.length),
      bytes.subarray(bodiesStart, code.end),
      ...observers.flatMap(item => [leb(item.body.length), item.body])])],
  ]);
  const patched = Buffer.concat([bytes.subarray(0, 8), ...inventory.map(item => {
    const replacement = replacements.get(item.id);
    return replacement
      ? Buffer.concat([Buffer.from([item.id]), leb(replacement.length), replacement])
      : bytes.subarray(item.start, item.end);
  })]);
  const after = sections(patched);
  const preservedSections = inventory.filter(item => !replacements.has(item.id)).map(item => {
    const next = after.find(candidate => candidate.id === item.id);
    const digest = sha256(bytes.subarray(item.start, item.end));
    assert.equal(sha256(patched.subarray(next.start, next.end)), digest);
    return { section: item.id, sha256: digest };
  });
  const nextCode = after.find(item => item.id === 10);
  const verifier = new Reader(patched, nextCode.payload, nextCode.end);
  assert.equal(verifier.unsigned(), count + observers.length);
  for (const body of bodies)
    assert.equal(sha256(verifier.take(verifier.unsigned())), sha256(body));
  return { bytes: patched, transformation: {
    kind: 'append-unchanged-gameplay-control-slices-and-test-exports',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(bodies.map(sha256).join('\n'))),
    instrumentedSha256: sha256(patched), preservedSections,
    slices: Object.entries(ranges).map(([name, [begin, end]]) => ({
      name, function: 2416, begin, end, sha256: sha256(bytes.subarray(begin, end)),
    })),
    observers: observers.map(item => ({ name: item.name, sha256: sha256(item.body) })),
    wholeFunctions: [1560, 651, 434, 461],
    fixtureSetup: [
      'Synthetic named connection/view/entity/camera objects and cached device/settings flags exist only in this harness.',
      'UI uses the five original static owner matches, modal bit and original constant false/true virtual callbacks f434/f461 through unchanged table slots 309/1839.',
      'The movement observer closes the existing outer block after the unchanged sampling prefix, before collision prediction.',
      'Entity transforms are declared cached; no transform resolution callback or browser detector runs.',
      'All original defined bodies and unedited sections retain exact byte identity; no original instruction is replaced.',
    ],
  } };
}

function floatBits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE().toString(16).padStart(8, '0');
}

function doubleBits(value) {
  const bytes = Buffer.alloc(8);
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString(16).padStart(16, '0');
}

const base = () => ({ flags: 7, touchCount: 0, tutorial: 0, keys: 0,
  mousePrimary: 0, mouseSecondary: 0, activePrimary: 0, activeSecondary: 0,
  fallbackPrimary: 0, fallbackSecondary: 0,
  extraFlags: 0, mode: 0, modeGate: 0, uiRole: 0,
  previousAngle: floatBits(0.7), playerX: doubleBits(0), playerY: doubleBits(0),
  analogAngle: floatBits(0.4), analogMagnitude: floatBits(0.8),
  fallbackAngle: floatBits(-1.2), fallbackMagnitude: floatBits(0.3),
  pointerX: 960, pointerY: 540, width: 1920, height: 1080,
  cameraX: floatBits(0), cameraY: floatBits(0), scale: floatBits(1),
  rotation: floatBits(0.5), zoom: floatBits(1) });

function fixtures() {
  const result = [];
  const add = (name, changes = {}) => result.push({ name, ...base(), ...changes });
  // Every ordinary physical key combination, independently of browser mapping.
  for (let keys = 0; keys < 2 ** scancodes.length; ++keys)
    add(`keyboard-${keys}`, { flags: 7 | 8 | 64, keys });
  for (let device = 0; device < 8; ++device)
    for (const touchCount of [-2147483648, -1, 0, 1, 2147483647])
      for (const settings of [0, 8, 64, 72])
        for (const uiRole of [0, 1, 2, 3, 4, 5])
          add(`device-${device}-${touchCount}-${settings}-${uiRole}`, {
            flags: 7 | settings | ((device & 1) ? 2048 : 0) |
              ((device & 2) ? 4096 : 0) | ((device & 4) ? 8192 : 0),
            touchCount, uiRole, keys: 257,
            mousePrimary: 1, activePrimary: 16, fallbackPrimary: 32,
          });
  for (const flags of [0, 1, 2, 3, 4, 5, 6, 7])
    add(`connection-${flags}`, { flags });
  for (const virtualBlock of [0, 1])
    for (const modal of [0, 1])
      for (const captured of [0, 1])
        add(`ui-virtual-${virtualBlock}-${modal}-${captured}`, {
          flags: 7 | 8 | 64 | 16384 | (virtualBlock ? 32768 : 0) |
            (modal ? 65536 : 0) | (captured ? 512 : 0), keys: 257,
          mousePrimary: 1, mouseSecondary: 1,
        });
  for (const analog of [0, 2048])
    for (const scene of [0, 256])
      for (const capture of [0, 512])
        for (const settings of [0, 8, 24, 40, 56])
          for (const actions of [[0, 0], [1, 0], [0, 1], [1, 1], [255, 255]])
            add(`buttons-${analog}-${scene}-${capture}-${settings}-${actions}`, {
              flags: 7 | analog | scene | capture | settings,
              tutorial: 255, keys: 257,
              mousePrimary: actions[0], mouseSecondary: actions[1],
              activePrimary: actions[0], activeSecondary: actions[1],
              fallbackPrimary: actions[0], fallbackSecondary: actions[1],
            });
  for (let extraFlags = 0; extraFlags < 256; ++extraFlags)
    for (const mode of [2, 3, 4])
      for (const modeGate of [0, 1])
        add(`extra-${extraFlags}-${mode}-${modeGate}`, {
          extraFlags, mode, modeGate, flags: 7 | ((extraFlags & 1) ? 256 : 0),
        });
  const exceptional = ['00000000', '80000000', '00000001', '80000001',
    '3f800000', 'bf800000', '7f7fffff', 'ff7fffff', '7f800000', 'ff800000',
    '7fc01234', 'ffc01234'];
  for (const value of exceptional) {
    for (const field of ['analogAngle', 'analogMagnitude', 'fallbackAngle', 'fallbackMagnitude'])
      for (const scene of [0, 256])
        add(`analog-${field}-${value}-${scene}`, {
          flags: 7 | 2048 | scene, [field]: value,
        });
    for (const field of ['cameraX', 'cameraY', 'scale'])
      add(`pointer-${field}-${value}`, { [field]: value, pointerX: 1001, pointerY: 654 });
    add(`rotation-${value}`, { rotation: value, zoom: value });
    add(`empty-entity-${value}`, { flags: 3, playerX: doubleBits(Infinity),
      playerY: doubleBits(NaN), analogAngle: value, previousAngle: value });
  }
  for (const dimensions of [[1280, 720], [390, 844], [844, 390], [1, 1], [0, 0],
    [-1, 1080], [1920, -1], [2147483647, 2147483647], [-2147483648, -2147483648]]) {
    for (const pointer of [[0, 0], [1, -1], [16777217, -16777217],
      [2147483647, -2147483648], [960, 540]]) {
      for (const capture of [0, 512])
        add(`pointer-${dimensions}-${pointer}-${capture}`, {
          flags: 7 | capture, width: dimensions[0], height: dimensions[1],
          pointerX: pointer[0], pointerY: pointer[1],
          playerX: doubleBits(1 / 3), playerY: doubleBits(-1 / 7),
          cameraX: floatBits(10.5), cameraY: floatBits(-3.25), scale: floatBits(0.71),
        });
    }
  }
  let random = 0x18cae;
  const next = () => (random = (Math.imul(random, 1664525) + 1013904223) >>> 0);
  for (let index = 0; index < 1600; ++index) {
    const flags = (next() & (8 | 16 | 32 | 64 | 256 | 512 | 2048 | 4096 | 8192)) | 7;
    add(`random-finite-${index}`, {
      flags, keys: next() & 2047, touchCount: (next() % 3) - 1,
      mousePrimary: next() & 1, mouseSecondary: next() & 1,
      activePrimary: next() & 1, activeSecondary: next() & 1,
      fallbackPrimary: next() & 1, fallbackSecondary: next() & 1,
      pointerX: (next() % 20000) - 10000, pointerY: (next() % 20000) - 10000,
      width: next() % 4096 + 1, height: next() % 4096 + 1,
      playerX: doubleBits(((next() % 10000000) - 5000000) / 1000),
      playerY: doubleBits(((next() % 10000000) - 5000000) / 1000),
      cameraX: floatBits(((next() % 10000000) - 5000000) / 1000),
      cameraY: floatBits(((next() % 10000000) - 5000000) / 1000),
      scale: floatBits((next() % 1000 + 1) / 100),
      analogAngle: floatBits(((next() % 2000) - 1000) / 100),
      analogMagnitude: floatBits(((next() % 2000) - 1000) / 100),
      fallbackAngle: floatBits(((next() % 2000) - 1000) / 100),
      fallbackMagnitude: floatBits(((next() % 2000) - 1000) / 100),
    });
  }
  return result;
}

function fixtureLine(item) {
  return [item.flags, item.touchCount, item.tutorial, item.keys,
    item.mousePrimary, item.mouseSecondary, item.activePrimary, item.activeSecondary,
    item.fallbackPrimary, item.fallbackSecondary, item.extraFlags, item.mode,
    item.modeGate, item.uiRole, item.previousAngle, item.playerX, item.playerY,
    item.analogAngle, item.analogMagnitude, item.fallbackAngle, item.fallbackMagnitude,
    item.pointerX, item.pointerY, item.width, item.height, item.cameraX, item.cameraY,
    item.scale, item.rotation, item.zoom,
    ...(item.atanArguments ?? ['00000000', '3f800000'])].join(' ');
}

async function originalObservations() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = appendObservers(wasm), module = await WebAssembly.compile(patched.bytes);
  const imports = {}, hostCalls = [];
  for (const entry of WebAssembly.Module.imports(module)) {
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      hostCalls.push({ module: entry.module, name: entry.name, args: args.map(String) });
      throw new Error(`Unexpected original import ${entry.module}.${entry.name}`);
    };
  }
  const { exports: e } = await WebAssembly.instantiate(module, imports);
  const view = new DataView(e.Nf.buffer), bytes = new Uint8Array(e.Nf.buffer);
  const put = (at, value) => view.setUint32(at, value, true);
  const byte = (at, value) => view.setUint8(at, Number(value));
  const float = (at, bits) => put(at, Number.parseInt(bits, 16));
  const double = (at, bits) => view.setBigUint64(at, BigInt(`0x${bits}`), true);
  const word = at => view.getUint32(at, true);
  const bits = at => word(at).toString(16).padStart(8, '0');
  const observations = [];
  for (const item of fixtures()) {
    bytes.fill(0, A.scratch, A.primaryComponent + 32);
    const flag = bit => Boolean(item.flags & 2 ** bit);
    const extra = bit => Boolean(item.extraFlags & 2 ** bit);
    byte(G.deviceCached, 1); byte(G.sceneInitialized, 1);
    byte(G.mobile, flag(11)); byte(G.touchAvailable, flag(12));
    put(G.touchCount, item.touchCount); byte(G.mouseOverride, flag(13));
    byte(G.settingsInitialized, flag(3)); byte(G.keyboardSetting, flag(6));
    byte(G.invertAttack, flag(4)); byte(G.invertDefend, flag(5));
    put(G.pointerCapture, flag(9)); byte(G.sceneActive, flag(8));
    byte(G.tutorial, item.tutorial); float(G.rotationSetting, item.rotation);
    byte(G.actionPrimary, item.activePrimary); byte(G.actionSecondary, item.activeSecondary);
    byte(G.fallbackPrimary, item.fallbackPrimary); byte(G.fallbackSecondary, item.fallbackSecondary);
    bytes.fill(0, G.held, G.held + 512);
    byte(G.mousePrimary, item.mousePrimary); byte(G.mouseSecondary, item.mouseSecondary);
    scancodes.forEach((key, index) => {
      if (item.keys & 2 ** index) byte(G.held + (key === 229 ? 225 : key), 1);
    });
    const selected = [flag(14) || flag(15) ? A.selected : 0, 5981240,
      A.app + 25376, A.app + 26208, 5982024, 5982680][item.uiRole];
    put(G.selectedUi, selected); byte(G.modal, flag(16));
    put(A.selected, A.virtualTable);
    put(A.virtualTable + 12, flag(15) ? 1839 : 309);

    put(A.owner, A.session); put(A.session + 1388, A.app);
    put(A.session + 576, flag(0) ? 1 : 0);
    put(A.session + 584, A.currentSlot);
    put(A.currentSlot, flag(1) ? A.currentView : 0);
    put(A.currentView + 12, flag(2) ? A.entity : 0);
    put(A.scratch + 96, flag(2) ? A.entity : 0);
    put(A.entity + 84, A.transform); byte(A.transform + 352, 1);
    double(A.transform + 360, item.playerX); double(A.transform + 368, item.playerY);
    float(A.scratch + 8, item.previousAngle);
    float(A.app + 24940, item.cameraX); float(A.app + 24944, item.cameraY);
    float(A.app + 24948, item.scale);
    put(A.app + 24956, item.width); put(A.app + 24960, item.height);
    put(5773976, item.pointerX); put(5773980, item.pointerY);
    float(G.analogAngle, item.analogAngle); float(G.analogMagnitude, item.analogMagnitude);
    float(G.fallbackAngle, item.fallbackAngle); float(G.fallbackMagnitude, item.fallbackMagnitude);

    put(G.sceneConnection, A.sceneSession); put(G.fallbackConnection, A.sceneSession);
    put(A.sceneSession + 576, extra(0)); put(A.sceneSession + 584, A.sceneSlot);
    put(A.sceneSlot, extra(1) ? A.sceneView : 0);
    byte(G.warp, extra(2)); put(G.primaryConnection, A.primarySession);
    put(A.primarySession + 576, extra(3)); put(A.primarySession + 584, A.primarySlot);
    put(A.primarySlot, extra(4) ? A.primaryView : 0);
    put(A.primaryView + 12, extra(5) ? A.primaryEntity : 0);
    put(A.primaryEntity + 64, A.primaryComponent); byte(A.primaryComponent + 12, extra(6));
    byte(G.fallbackFlag, extra(7)); byte(G.inactiveFallbackFlag, extra(7));
    put(G.extraMode, item.mode); byte(G.extraModeGate, item.modeGate);
    e.observe_controls_connection(A.owner + 26840, 0, 0);
    e.observe_controls_ui(A.scratch, 0, 0);
    e.observe_controls_buttons(A.scratch, 0, 0);
    e.observe_controls_movement(A.scratch, 0, 0);
    e.observe_controls_rotation(A.scratch, 0, 0);
    const keyboardMode = e.observe_controls_keyboard_mode();
    const expected = [
      word(A.scratch + 100), word(A.scratch + 104), keyboardMode,
      word(A.scratch + 108), bits(A.scratch + 112), bits(A.scratch + 116),
      word(A.scratch + 120), item.zoom].join(' ');
    let atanArguments = null;
    const analog = flag(11) || ((flag(12) || item.touchCount > 0) && !flag(13));
    if (flag(2) && flag(3) && keyboardMode) {
      e.observe_controls_keyboard_arguments(A.scratch, 0, 0);
      if (view.getFloat32(A.scratch + 124, true) !== 0 ||
          view.getFloat32(A.scratch + 128, true) !== 0)
        atanArguments = [bits(A.scratch + 124), bits(A.scratch + 128)];
    } else if (flag(2) && !analog) {
      e.observe_controls_pointer_arguments(A.scratch, 0, 0);
      atanArguments = [bits(A.scratch + 124), bits(A.scratch + 128)];
    }
    if (atanArguments) {
      const direct = floatBits(e.observe_controls_atan(
        view.getFloat32(A.scratch + 124, true),
        view.getFloat32(A.scratch + 128, true)));
      assert(direct === expected.split(' ')[4] ||
        (isNanBits(direct) && isNanBits(expected.split(' ')[4])),
      `${item.name}: independent original atan inputs reproduce the sample`);
    }
    observations.push({ ...item, atanArguments, expected });
  }
  assert.deepEqual(hostCalls, []);
  return { observations, hostCalls, transformation: patched.transformation };
}

function execute(command, args, env, input) {
  const result = spawnSync(command, args, { cwd: root, env, input, encoding: 'utf8',
    maxBuffer: 32 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

const isNanBits = text => {
  const value = Number.parseInt(text, 16) >>> 0;
  return (value & 0x7f800000) === 0x7f800000 && (value & 0x007fffff) !== 0;
};

function compare(expected, candidate) {
  const left = expected.split(' '), right = candidate.split(' ');
  if (left.length !== right.length) return false;
  return left.every((value, index) => value === right[index] ||
    ([4, 5, 7].includes(index) && isNanBits(value) && isNanBits(right[index])));
}

export async function probeGameplayControls({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const original = await originalObservations();
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-gameplay-controls-'));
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
    const candidateSources = await candidateIdentities();
    execute(compiler, ['-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-fast-math', '-ffp-contract=off', '-Iclient', driver, ...sources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const input = original.observations.map(fixtureLine).join('\n') + '\n';
    const rows = execute(sdk ? process.execPath : executable, sdk ? [executable] : [],
      env, input).trimEnd().split('\n');
    assert.equal(rows.length, original.observations.length);
    const observations = original.observations.map((item, index) => {
      const columns = rows[index].split(' '), directAtan = columns.pop();
      const candidate = columns.join(' ');
      return { ...item, candidate, directAtan, matches: compare(item.expected, candidate) };
    });
    const mismatches = observations.filter(item => !item.matches);
    const hostLibcDifferences = sdk ? [] : mismatches.filter(item => {
      const expected = item.expected.split(' '), candidate = item.candidate.split(' ');
      return item.atanArguments && candidate[4] === item.directAtan &&
        expected.every((value, index) => index === 4 || value === candidate[index] ||
          ([5, 7].includes(index) && isNanBits(value) && isNanBits(candidate[index])));
    });
    const calibrated = new Set(hostLibcDifferences);
    const unexplainedMismatches = mismatches.filter(item => !calibrated.has(item));
    assert.deepEqual(await candidateIdentities(), candidateSources);
    return {
      schema: 'client.gameplay-controls-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: original.transformation, hostCalls: original.hostCalls,
      runtime: sdk ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain,
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources, observations, mismatches,
      hostLibcDifferences: hostLibcDifferences.map(item => ({
        name: item.name, arguments: item.atanArguments,
        expected: item.expected.split(' ')[4], candidate: item.directAtan,
      })),
      unexplainedMismatches,
      result: unexplainedMismatches.length ? 'mismatched'
        : mismatches.length ? 'calibrated-host-libc-differences' : 'local-differential-passed',
      limitations: [
        'This is a bounded ordinary input sample, not a complete original f2416 call or a browser/gameplay scene.',
        'Cached browser/device flags, current connection/view and resolved player transforms are explicit fixture inputs.',
        'The five static UI roles and modal bit are exercised; virtual blocker return values use existing constant original callbacks, not arbitrary callback side effects.',
        'Physical input is already mapped into the shared Keyboard owner; right Shift uses that owner original normalization.',
        'Administrative flags/commands, collision prediction, smoothed velocity, publication/queue ownership and physical transport framing are separate boundaries.',
        'No authorization, credential, integrity or protection routine, current server implementation or browser is executed.',
        'Only equivalent NaN payloads are accepted; all other sampled float bits must match exactly.',
        'Native atan2f differences are reported, not accepted as SDK equivalence: unchanged original argument slices and a separate direct host-library call calibrate them. SDK requires zero mismatches.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const sdkIndex = process.argv.indexOf('--sdk');
  const report = await probeGameplayControls({
    sdk: sdkIndex >= 0 ? process.argv[sdkIndex + 1] : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} observations; ${report.mismatches.length} mismatches; ${report.unexplainedMismatches.length} unexplained`);
  process.exitCode = report.unexplainedMismatches.length ? 1 : 0;
}
