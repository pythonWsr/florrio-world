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
const dropdowns = {
  realm: { wrapper: 5736736, row: 5745224 + 24 + 256 },
  quality: { wrapper: 5739576, row: 5752032 + 24 + 8 },
  language: { wrapper: 5742400, row: 5745224 + 24 + 8 },
};

function leb(value) {
  const result = [];
  do {
    const next = value % 128;
    value = Math.floor(value / 128);
    result.push(next | (value ? 128 : 0));
  } while (value);
  return Buffer.from(result);
}

export function appendSettingsDropdownFixture(wasm) {
  const inventory = sections(wasm);
  const functions = inventory.find(item => item.id === 3);
  const code = inventory.find(item => item.id === 10);
  assert(functions && code);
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
    if (index + 362 === 3969) {
      assert.equal(start, 3781379);
      assert.equal(start + length, 4363339);
      const reader = new Reader(wasm, start, start + length);
      assert.deepEqual(reader.vector(item => [item.unsigned(), item.byte()]),
        [[246, 0x7f], [36, 0x7d], [9, 0x7c], [3, 0x7e]]);
      locals = wasm.subarray(start, reader.offset);
    }
  }
  codeReader.done();
  assert(locals);
  const regions = [
    { role: 'stack-allocation', begin: 0x3bb7c6, end: 0x3bb7d1 },
    { role: 'realm-initialization-and-storage', begin: 0x3bb863, end: 0x3bc142 },
    { role: 'dropdown-style-quality-and-language', begin: 0x3bc1de, end: 0x3bcbc0 },
    { role: 'four-content-constructors', begin: 0x3bcda8, end: 0x3c8f6c },
    { role: 'descriptors-and-wrapper', begin: 0x3c8f8f, end: 0x3c9328 },
  ];
  const instructions = regions.map(region => wasm.subarray(region.begin, region.end));
  assert.equal(instructions[0].toString('hex'), '23004180e2026b22142400');
  const epilogue = Buffer.concat([
    Buffer.from([0x20, 20, 0x41]), leb(45312), Buffer.from([0x6a, 0x24, 0, 0x0b]),
  ]);
  const body = Buffer.concat([locals, ...instructions, epilogue]);
  const reactions = [
    { name: 'observe_realmChange', role: 'realm-changed-selection',
      begin: 0x3bc050, end: 0x3bc142 },
    { name: 'observe_qualityChange', role: 'quality-changed-selection',
      begin: 0x3bcbc0, end: 0x3bccf3 },
    { name: 'observe_languageChange', role: 'language-changed-selection',
      begin: 0x3bccf3, end: 0x3bcda8 },
  ];
  const appendedBodies = [body, ...reactions.map(region => Buffer.concat([
    locals, instructions[0], wasm.subarray(region.begin, region.end), epilogue,
  ]))];
  const appendedCount = appendedBodies.length;
  const replacements = new Map([
    [3, Buffer.concat([leb(count + appendedCount),
      wasm.subarray(functionEntries, functions.end),
      ...appendedBodies.map(() => leb(36))])],
    [10, Buffer.concat([leb(count + appendedCount), wasm.subarray(bodiesBegin, code.end),
      ...appendedBodies.flatMap(body => [leb(body.length), body])])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(item => {
    const payload = replacements.get(item.id);
    return payload ? Buffer.concat([Buffer.from([item.id]), leb(payload.length), payload])
      : wasm.subarray(item.start, item.end);
  })]);
  const patched = addFunctionExports(appended, {
    observe_settingsConstruct: 362 + count,
    observe_dropdownRowMeasure: 1446,
    observe_dropdownClosedDraw: 2019,
    observe_dropdownRowDraw: 2020,
    observe_dropdownRectangle: 418,
    observe_dropdownCarryClip: 640,
    observe_dropdownPopupDraw: 3686,
    observe_dropdownReleaseFocus: 1445,
    observe_textWidth: 389,
    observe_constructWorld: 1514,
    observe_consumeWorld: 1568,
    observe_qualityStartup: 588,
    observe_languageStartup: 1259,
    observe_storageRead: 610,
    observe_storageWrite: 706,
    observe_storageDelete: 732,
    observe_assignString: 415,
    ...Object.fromEntries(reactions.map((region, index) =>
      [region.name, 362 + count + index + 1])),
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
  assert.equal(reader.unsigned(), count + appendedCount);
  for (const expected of bodyHashes)
    assert.equal(sha256(reader.take(reader.unsigned())), expected);
  for (const body of appendedBodies)
    assert.equal(sha256(reader.take(reader.unsigned())), sha256(body));
  reader.done();
  return { bytes: patched.bytes, transformation: {
    kind: 'append-original-settings-dropdown-constructor-regions-and-test-exports',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(bodyHashes.join('\n'))),
    constructor: {
      function: 3969, parameterType: 36, stackAllocation: 45312,
      regions: regions.map((region, index) => ({
        ...region, instructionsSha256: sha256(instructions[index]),
      })),
      epilogueHex: epilogue.toString('hex'), bodySha256: sha256(body),
    },
    reactions: reactions.map((region, index) => ({
      ...region, instructionsSha256: sha256(wasm.subarray(region.begin, region.end)),
      bodySha256: sha256(appendedBodies[index + 1]),
    })),
    instrumentedSha256: sha256(patched.bytes), preservedSections,
    exports: patched.transformation.exports,
  } };
}

export async function openSettingsDropdownOriginal({ textWidthFactor = 0.5 } = {}) {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = appendSettingsDropdownFixture(wasm), measurements = [];
  const state = await makeWorld(await WebAssembly.compile(patched.bytes), {
    hostImport({ module, name, args, exports }) {
      if (module === 'a' && name === 'c' && args[0] === 4614462) {
        const view = new DataView(exports.Nf.buffer), descriptor = args[2];
        const fontSize = view.getFloat64(descriptor, true);
        const pointer = view.getUint32(descriptor + 8, true);
        const length = view.getUint32(descriptor + 12, true);
        const text = Buffer.from(new Uint8Array(exports.Nf.buffer, pointer, length))
          .toString('utf8');
        const width = [...text].length * fontSize * textWidthFactor;
        measurements.push({ text, fontSize, width });
        return width;
      }
      return undefined;
    },
  });
  const { e, alloc, get, put, view } = state;
  const bytes = new Uint8Array(e.Nf.buffer);
  const number = (at, value) => view().setFloat32(at, value, true);
  const floats = (at, count) => Array.from({ length: count }, (_, index) =>
    view().getFloat32(at + index * 4, true));
  const string = at => {
    const heap = bytes[at + 11] & 128;
    return Buffer.from(bytes.subarray(heap ? get(at) : at,
      (heap ? get(at) : at) + (heap ? get(at + 4) : bytes[at + 11]))).toString('utf8');
  };
  const cstring = at => {
    let end = at;
    while (bytes[end]) ++end;
    return Buffer.from(bytes.subarray(at, end)).toString('utf8');
  };
  const initializeContext = (at, surface) => {
    bytes.fill(0, at, at + 240);
    for (const offset of [0, 12, 104, 116]) number(at + offset, 1);
    bytes[at + 48] = 1;
    view().setFloat64(at + 168, 1, true);
    put(at + 228, surface);
  };
  for (const at of [4649505, 4649482, 6244104, 5775561, 6245124]) bytes[at] = 1;
  bytes[6245088] = 2;
  initializeContext(6243872, 9);
  e.observe_settingsConstruct(0, 0, 0, 0, 0);
  for (const guard of [5739572, 5739573, 5742392, 5745216, 5752024, 5757496,
    5767976, 5773944, 5773968])
    assert.equal(bytes[guard], 1, `Original Settings constructor guard ${guard}`);
  const context = alloc(240), constraints = alloc(64);
  const builder = alloc(16), builderRef = alloc(4), counter = alloc(4);
  const remaining = alloc(16), measured = alloc(144);
  put(builderRef, builder);
  put(builder, counter);
  put(builder + 4, measured);
  put(builder + 8, remaining);
  put(builder + 12, measured);
  const snapshot = () => Object.fromEntries(Object.entries(dropdowns).map(([key, { wrapper, row }]) => {
    const count = get(wrapper + 652), base = get(wrapper + 660);
    assert.equal(get(row + 52), wrapper);
    const options = Array.from({ length: count }, (_, index) => {
      const at = base + index * 52, payload = get(at + 48);
      return { label: string(at + 20), value: key === 'quality' ? index : cstring(payload),
        fontSize: view().getFloat32(at + 44, true),
        outlineRatio: view().getFloat32(at + 40, true) };
    });
    return [key, {
      selected: get(wrapper + 640), hover: get(wrapper + 644),
      fillWidth: Boolean(bytes[wrapper + 4]), fitOptions: Boolean(bytes[wrapper + 5]),
      height: view().getFloat32(wrapper + 2808, true),
      label: string(row + 20), fontSize: view().getFloat32(row + 44, true),
      outlineRatio: view().getFloat32(row + 40, true), options,
    }];
  }));
  const measure = ({
    key = 'realm', selected = 0, fillWidth = true, fitOptions = false,
    limits = [0, 0, 400, 600], height = 20,
  } = {}) => {
    assert(Object.hasOwn(dropdowns, key));
    const { row, wrapper } = dropdowns[key];
    put(wrapper + 640, selected);
    bytes[wrapper + 4] = Number(fillWidth);
    bytes[wrapper + 5] = Number(fitOptions);
    number(wrapper + 2808, height);
    bytes.fill(0, measured, measured + 144);
    put(counter, 0xffffffff);
    limits.forEach((value, index) => number(remaining + index * 4, value));
    const beforeMeasurements = measurements.length;
    e.observe_dropdownRowMeasure(builderRef, row, row + 52);
    assert.equal(get(counter), 2);
    return { key, selected, fillWidth, fitOptions, limits, height,
      size: floats(measured, 6), remaining: floats(remaining, 4),
      cells: Array.from({ length: 3 }, (_, index) => ({
        constraints: floats(measured + 24 + index * 40, 4),
        size: floats(measured + 40 + index * 40, 6),
      })), measurements: measurements.slice(beforeMeasurements) };
  };
  const prepareDraw = (clip = [-10000, -10000, 20000, 20000]) => {
    initializeContext(context, 77);
    [0, 0, 400, 600].forEach((value, index) => number(constraints + index * 4, value));
    view().setFloat64(constraints + 16, 16, true);
    put(constraints + 24, context);
    [...clip, 0, 0].forEach((value, index) => number(constraints + 28 + index * 4, value));
    put(4648944, 0);
  };
  const commands = () => {
    const raw = Buffer.from(bytes.subarray(get(4648952), get(4648952) + get(4648944)));
    return { commandsHex: raw.toString('hex'), commandsSha256: sha256(raw),
      commands: decodeCanvasCommands(raw).map(command => ({
        opcode: command.opcode, operands: command.operands.map(operand => operand.value),
      })) };
  };
  const popupQueue = alloc(12);
  bytes.fill(0, popupQueue, popupQueue + 12);
  const popupPointers = alloc(16 * 48), popupActivated = alloc(16 * 8);
  const controlFocusOrder = alloc(16 * 4);
  const popupSurfaceState = alloc(32), popupClip = alloc(436);
  const popupClipContext = alloc(240);
  const closedStyle = (key = 'realm') => {
    const { wrapper } = dropdowns[key];
    return {
      backgroundVisible: Boolean(bytes[wrapper + 637]),
      fill: Array.from(bytes.subarray(wrapper + 2768, wrapper + 2771)),
      stroke: Array.from(bytes.subarray(wrapper + 2771, wrapper + 2774)),
      arrow: Array.from(bytes.subarray(wrapper + 2774, wrapper + 2777)),
      lineWidth: view().getFloat32(wrapper + 2780, true),
    };
  };
  const drawClosed = ({
    key = 'realm', selected = 0, focus = 'none', width = 150, height = 20,
    transform = [1, 0, 0, 1, 0, 0], style, controlFixture,
  } = {}) => {
    assert(Object.hasOwn(dropdowns, key));
    const { wrapper } = dropdowns[key], control = wrapper + 8;
    const focusOptions = { none: 0, control, scroll: wrapper + 664,
      scrollFirst: wrapper + 1448, scrollSecond: wrapper + 2104,
      external: dropdowns[key === 'quality' ? 'realm' : 'quality'].wrapper + 8 };
    assert(Object.hasOwn(focusOptions, focus));
    put(wrapper + 640, selected);
    bytes[wrapper + 648] = 0;
    bytes[wrapper + 638] = 0;
    bytes[wrapper + 447] = 0;
    put(5438096, focusOptions[focus]);
    bytes[5774553] = 0;
    bytes[5774001] = 0;
    put(5773976, -1000);
    put(5773980, -1000);
    prepareDraw();
    transform.forEach((value, index) => number(context + index * 4, value));
    if (style) {
      bytes[wrapper + 637] = Number(style.backgroundVisible);
      for (const [name, offset] of [['fill', 2768], ['stroke', 2771], ['arrow', 2774]])
        bytes.set(style[name], wrapper + offset);
      number(wrapper + 2780, style.lineWidth);
    }
    if (controlFixture) {
      const fixture = controlFixture;
      put(wrapper + 644, fixture.hover);
      bytes[wrapper + 648] = Number(fixture.hoverInitialized);
      bytes[wrapper + 638] = Number(fixture.expanded);
      bytes[control + 437] = Number(fixture.primaryPressed);
      bytes[control + 439] = Number(fixture.keyboardPressed);
      put(control + 448, fixture.current ? get(5438104) : get(5438104) - 1);
      const order = fixture.order ?? [];
      assert(order.length <= 16 && order.every(item => focusOptions[item]));
      put(5438136, order.length);
      put(5438144, controlFocusOrder);
      order.forEach((item, index) => put(controlFocusOrder + index * 4, focusOptions[item]));
      put(control + 456, Number(fixture.newTouch));
      put(control + 464, fixture.newTouch ? popupActivated : 0);
      put(5438160, Number(fixture.newTouch));
      put(5438168, fixture.newTouch ? popupPointers : 0);
      if (fixture.newTouch) {
        view().setBigInt64(popupActivated, 731n, true);
        bytes.fill(0, popupPointers, popupPointers + 48);
        view().setBigInt64(popupPointers, 731n, true);
        bytes[popupPointers + 24] = 1;
      }
    }
    const beforeMeasurements = measurements.length, beforeImports = state.calls.length;
    e.observe_dropdownClosedDraw(control, context, width, height);
    return {
      key, selected, focus, width, height, transform, style: closedStyle(key),
      after: { selected: get(wrapper + 640), hover: get(wrapper + 644),
        hoverInitialized: Boolean(bytes[wrapper + 648]), focus: get(5438096) },
      ...(controlFixture ? {
        controlAfter: {
          selected: get(wrapper + 640), hover: get(wrapper + 644),
          hoverInitialized: Boolean(bytes[wrapper + 648]),
          expanded: Boolean(bytes[wrapper + 638]),
          focus: Object.entries(focusOptions).find(([, pointer]) =>
            pointer === get(5438096))?.[0] ?? 'unknown',
        },
      } : {}),
      ...commands(), measurements: measurements.slice(beforeMeasurements),
      imports: state.calls.slice(beforeImports),
    };
  };
  const drawRow = ({
    key = 'realm', selected = 0, focus = 'none', height = 20,
    fillWidth = true, fitOptions = false, limits = [150, 30, 150, 30],
    alignment = 0, clip = [-10000, -10000, 20000, 20000],
    clipOrigin = [0, 0], transform = [1, 0, 0, 1, 0, 0],
    style = { backgroundVisible: true, fill: [221, 221, 221],
      stroke: [51, 51, 51], arrow: [0, 0, 0], lineWidth: 3 },
  } = {}) => {
    assert(Object.hasOwn(dropdowns, key));
    const { wrapper, row } = dropdowns[key], control = wrapper + 8;
    const focusOptions = { none: 0, control, scroll: wrapper + 664,
      scrollFirst: wrapper + 1448, scrollSecond: wrapper + 2104 };
    assert(Object.hasOwn(focusOptions, focus));
    put(wrapper + 640, selected);
    bytes[wrapper + 4] = Number(fillWidth);
    bytes[wrapper + 5] = Number(fitOptions);
    bytes[wrapper + 648] = 0;
    bytes[wrapper + 638] = 0;
    bytes[wrapper + 447] = 0;
    number(wrapper + 2808, height);
    put(wrapper + 2804, popupQueue);
    put(popupQueue, 0);
    bytes[row + 208] = 0;
    put(row + 60, alignment);
    put(5438096, focusOptions[focus]);
    bytes[5774553] = 0;
    bytes[5774001] = 0;
    put(5773976, -1000);
    put(5773980, -1000);
    prepareDraw(clip);
    limits.forEach((value, index) => number(constraints + index * 4, value));
    clipOrigin.forEach((value, index) => number(constraints + 44 + index * 4, value));
    transform.forEach((value, index) => number(context + index * 4, value));
    bytes[wrapper + 637] = Number(style.backgroundVisible);
    for (const [name, offset] of [['fill', 2768], ['stroke', 2771], ['arrow', 2774]])
      bytes.set(style[name], wrapper + offset);
    number(wrapper + 2780, style.lineWidth);
    const beforeMeasurements = measurements.length, beforeImports = state.calls.length;
    e.observe_dropdownRowDraw(row, constraints);
    const queued = get(popupQueue);
    assert(queued <= 1);
    return {
      key, selected, focus, height, fillWidth, fitOptions, limits, alignment,
      clip, clipOrigin, transform, style,
      anchor: queued ? Array.from({ length: 5 }, (_, index) =>
        get(wrapper + 2784 + index * 4)) : null,
      after: { selected: get(wrapper + 640), focus: get(5438096) },
      ...commands(), measurements: measurements.slice(beforeMeasurements),
      imports: state.calls.slice(beforeImports),
    };
  };
  const drawPopup = ({
    key = 'realm', selected = 0, hover = 0, focus = 'control',
    hoverInitialized = false, up = false, down = false,
    pointer = [-1000, -1000], release = false, pointerHeld = release,
    activateMouse = false,
    popupFixture,
  } = {}) => {
    assert(Object.hasOwn(dropdowns, key));
    const { wrapper } = dropdowns[key], control = wrapper + 8;
    const focusOptions = { none: 0, control, scroll: wrapper + 664,
      scrollFirst: wrapper + 1448, scrollSecond: wrapper + 2104 };
    assert(Object.hasOwn(focusOptions, focus));
    put(wrapper + 640, selected);
    put(wrapper + 644, hover);
    bytes[wrapper + 648] = Number(hoverInitialized);
    put(5438096, focusOptions[focus]);
    bytes[5774594] = Number(up);
    bytes[5774593] = Number(down);
    put(5773976, pointer[0]);
    put(5773980, pointer[1]);
    bytes[5774001] = Number(pointerHeld);
    bytes[wrapper + 1101] = Number(activateMouse);
    put(wrapper + 1112, get(5438104));
    bytes[5440140] = 0;
    number(wrapper + 2784, 0);
    number(wrapper + 2788, 0);
    number(wrapper + 2792, 1);
    number(wrapper + 2796, 1);
    number(wrapper + 2800, 150);
    prepareDraw();
    if (popupFixture) {
      const fixture = popupFixture, scroll = wrapper + 664;
      const anchor = fixture.anchor ?? [0, 0, 1, 1, 150];
      anchor.forEach((value, index) => number(wrapper + 2784 + index * 4, value));
      number(wrapper + 2808, fixture.height ?? 20);
      bytes[wrapper + 4] = Number(fixture.fillWidth ?? true);
      bytes[wrapper + 5] = Number(fixture.fitOptions ?? false);
      bytes.set(fixture.fill ?? [221, 221, 221], wrapper + 2768);
      const motion = fixture.motion ?? {};
      for (const [offset, value] of [
        [704, motion.displayed?.[0] ?? 0], [708, motion.displayed?.[1] ?? 0],
        [748, motion.target?.[0] ?? 0], [752, motion.target?.[1] ?? 0],
        [728, motion.velocity?.[0] ?? 0], [732, motion.velocity?.[1] ?? 0],
        [720, motion.scale ?? 1], [724, motion.maximumScale ?? 1],
        [756, motion.targetScale ?? 1],
        [760, fixture.opacity?.[0] ?? 0], [764, fixture.opacity?.[1] ?? 0],
      ]) number(scroll + offset, value);
      view().setFloat64(scroll + 768, motion.lastActivity ?? 0, true);
      bytes[scroll + 776] = Number(motion.activityPending ?? false);
      put(5438104, 37);
      put(scroll + 448, fixture.currentInput === false ? 36 : 37);
      bytes[scroll + 436] = Number(fixture.direct ?? false);
      bytes[scroll + 437] = Number(activateMouse);
      bytes[scroll + 438] = 0;
      const touches = fixture.touches ?? [];
      assert(touches.length <= 16);
      put(5438160, touches.length);
      put(5438164, 16);
      put(5438168, popupPointers);
      bytes.fill(0, popupPointers, popupPointers + 16 * 48);
      touches.forEach((touch, index) => {
        const at = popupPointers + index * 48;
        view().setBigInt64(at, BigInt(touch.id), true);
        touch.position.forEach((value, axis) => number(at + 8 + axis * 4, value));
        bytes[at + 24] = Number(touch.active ?? true);
      });
      const activated = fixture.activatedTouches ?? [];
      assert(activated.length <= 16);
      put(scroll + 456, activated.length);
      put(scroll + 460, 16);
      put(scroll + 464, popupActivated);
      activated.forEach((id, index) =>
        view().setBigInt64(popupActivated + index * 8, BigInt(id), true));
      put(scroll + 568, Number(Boolean(fixture.movement)));
      put(scroll + 572, 0);
      put(scroll + 576, 0);
      view().setBigInt64(scroll + 584, -1n, true);
      view().setBigInt64(scroll + 656, -1n, true);
      bytes[scroll + 664] = Number(Boolean(fixture.movement));
      (fixture.movement ?? [0, 0]).forEach((value, axis) =>
        number(scroll + 672 + axis * 4, pointer[axis] + value));
      for (const [stateOffset, controlOffset, dragged] of [
        [1416, 784, fixture.horizontalDragged],
        [2072, 1440, fixture.verticalDragged],
      ]) {
        view().setBigInt64(scroll + stateOffset, -1n, true);
        bytes[scroll + stateOffset + 8] = Number(dragged ?? false);
        number(scroll + stateOffset + 16, pointer[0]);
        number(scroll + stateOffset + 20, pointer[1]);
        put(scroll + controlOffset + 448, 37);
        bytes[scroll + controlOffset + 437] = 0;
        put(scroll + controlOffset + 456, 0);
      }
      bytes[5775561] = 1;
      bytes[5775560] = Number(fixture.touchPhysics || (fixture.device ?? 0) !== 0);
      bytes[5775563] = 1;
      bytes[5775562] = Number(fixture.device === 2);
      bytes[5775536] = 0;
      bytes[5775537] = Number(fixture.desktop ?? true);
      put(6568132, touches.length);
      put(5438092, fixture.wheelTarget ? scroll : 0);
      view().setFloat64(5773992, fixture.wheel ?? 0, true);
      view().setFloat64(6236048, fixture.now ?? 1000, true);
      view().setFloat64(constraints + 16, fixture.elapsed ?? 16, true);
      (fixture.transform ?? [1, 0, 0, 1, 0, 0]).forEach(
        (value, index) => number(context + index * 4, value));
      view().setFloat64(context + 168, fixture.alpha ?? 1, true);
      put(context + 52, fixture.cap ? 1 : 0);
      put(context + 56, fixture.join ? 1 : 0);
      (fixture.pixels ?? [0, 0]).forEach(
        (value, axis) => put(context + 220 + axis * 4, value));
      put(6245128, popupSurfaceState);
      number(popupSurfaceState + 16, fixture.renderScale ?? 1);
      if (fixture.carriedClip) {
        initializeContext(popupClipContext, 78);
        e.observe_dropdownRectangle(popupClip, popupClipContext, ...fixture.carriedClip);
        e.observe_dropdownCarryClip(popupClip + 4);
      }
    }
    const beforeMeasurements = measurements.length, beforeImports = state.calls.length;
    e.observe_dropdownPopupDraw(wrapper, constraints);
    return { key, selected, hover, focus, hoverInitialized, up, down, pointer, release,
      pointerHeld, activateMouse,
      after: { selected: get(wrapper + 640), hover: get(wrapper + 644),
        hoverInitialized: Boolean(bytes[wrapper + 648]), focus: get(5438096) },
      scrollLayout: floats(wrapper + 1344, 12),
      ...(popupFixture ? {
        motionBits: [
          ...[704, 708, 748, 752, 728, 732, 712, 716, 720, 724, 756]
            .map(offset => get(wrapper + 664 + offset)),
          view().getBigUint64(wrapper + 664 + 768, true).toString(),
          Number(bytes[wrapper + 664 + 776] !== 0),
        ],
        scrollbarBits: [760, 764].map(offset => get(wrapper + 664 + offset)),
        contextBits: Array.from({ length: 6 }, (_, index) => get(context + index * 4)),
      } : {}),
      ...commands(), measurements: measurements.slice(beforeMeasurements),
      imports: state.calls.slice(beforeImports) };
  };
  const releaseFocus = ({ key = 'realm', focus = 'control' } = {}) => {
    const { wrapper } = dropdowns[key], control = wrapper + 8;
    const focusOptions = { none: 0, control, scroll: wrapper + 664,
      scrollFirst: wrapper + 1448, scrollSecond: wrapper + 2104 };
    assert(Object.hasOwn(focusOptions, focus));
    put(5438096, focusOptions[focus]);
    const beforeImports = state.calls.length;
    e.observe_dropdownReleaseFocus(control);
    return { key, focus, after: get(5438096), imports: state.calls.slice(beforeImports) };
  };
  return { state, snapshot, measure, closedStyle, drawClosed, drawRow, drawPopup, releaseFocus,
    transformation: patched.transformation, measurements, imports: state.calls };
}

export async function probeSettingsDropdown() {
  const original = await openSettingsDropdownOriginal(), measurements = [];
  const constructed = original.snapshot();
  assert.deepEqual(Object.values(constructed).map(item => item.options.length), [4, 3, 8]);
  for (const key of Object.keys(dropdowns)) {
    for (const limits of [[0, 0, 400, 600], [400, 0, 400, 600], [20, 0, 20, 20]]) {
      for (const mode of ['fill', 'selected', 'all']) {
        for (const selected of [0, 1, constructed[key].options.length - 1, 100])
          measurements.push(original.measure({ key, limits, selected,
            fillWidth: mode === 'fill', fitOptions: mode === 'all' }));
      }
    }
  }
  const focusReleases = Object.keys(dropdowns).flatMap(key =>
    ['none', 'control', 'scroll', 'scrollFirst', 'scrollSecond']
      .map(focus => original.releaseFocus({ key, focus })));
  const popupKeyboard = [];
  for (const key of Object.keys(dropdowns)) {
    const count = constructed[key].options.length;
    for (const selected of [0, count - 1]) {
      for (const action of ['none', 'up', 'down']) {
        popupKeyboard.push(original.drawPopup({
          key, selected, focus: 'control',
          up: action === 'up', down: action === 'down',
        }));
      }
    }
  }
  const popupEdges = [];
  for (const key of Object.keys(dropdowns)) {
    const count = constructed[key].options.length;
    for (const focus of ['none', 'control', 'scroll', 'scrollFirst', 'scrollSecond'])
      popupEdges.push(original.drawPopup({
        key, selected: count - 1, hover: 1, focus,
      }));
    for (const selected of [0, count - 1, count, 0xffffffff])
      popupEdges.push(original.drawPopup({ key, selected, up: true, down: true }));
    for (const hover of [count, 0xffffffff]) {
      for (const action of ['none', 'up', 'down'])
        popupEdges.push(original.drawPopup({
          key, selected: 1, hover, hoverInitialized: true,
          up: action === 'up', down: action === 'down',
        }));
    }
  }
  const pointerSelection = [];
  for (const key of Object.keys(dropdowns)) {
    original.measure({ key });
    for (const activateMouse of [false, true]) {
      for (const y of [10, 25, 45, 65, 85, 105])
        pointerSelection.push(original.drawPopup({
          key, selected: 0, pointer: [10, y], pointerHeld: true, activateMouse,
        }));
    }
  }
  return { schema: 'client.settings-dropdown-original/1',
    build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    transformation: original.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    fixture: { construction: 'retained original Settings constructor regions',
      textMetric: 'half-font-size-per-codepoint', localQuality: 2,
      localStorage: 'absent', frameDelta: 16 },
    constructed, measurements, focusReleases, popupKeyboard, popupEdges,
    pointerSelection,
    result: 'bounded-original-observed',
    limitations: [
      'Original constructor regions run outside the natural Settings frame.',
      'Local quality is an explicit fixture value; local-storage startup is not exercised.',
      'Text width is a declared host metric, not browser font acceptance.',
      'Candidate dropdown rendering and natural browser input are not accepted by this probe.',
      'Pointer selection uses an explicit matching-frame activated-mouse fixture, not natural browser input.',
      'The legacy release parameter aliases the original mouse-held byte, not a release edge.',
      'No Ready action, gameplay entry or live server operation is invoked.',
    ] };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const report = await probeSettingsDropdown(), output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Observed ${report.measurements.length} original Settings dropdown measurements.`);
}
