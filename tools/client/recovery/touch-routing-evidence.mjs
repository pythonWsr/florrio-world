import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import vm from 'node:vm';
import { fileURLToPath } from 'node:url';
import { addFunctionExports, sections } from './original-runner.mjs';
import { BUILD, JS_SHA, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { Reader } from './wasm-inventory.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const exportsAdded = {
  observe_buttonTargetConstruct: 465,
  observe_gestureTargetConstruct: 730,
  observe_targetDestroy: 370,
  observe_rectangle: 418,
  observe_register: 426,
  observe_blur: 6977,
};
const locations = Object.freeze({
  generation: 5438104,
  targets: 5438124,
  targetData: 5438132,
  events: 5438148,
  eventCapacity: 5438152,
  eventData: 5438156,
  contacts: 5438160,
  contactData: 5438168,
  contactInline: 5438176,
  started: 5440144,
  startedData: 5440152,
});
const eventTypes = Object.freeze({ begin: 1792, end: 1793, move: 1794, cancel: 1793 });
const hostCopySource = 'function(a,b,c){P.copyWithin(a,b,b+c)}';

function leb(value) {
  const output = [];
  do {
    const next = value % 128;
    value = Math.floor(value / 128);
    output.push(next | (value ? 128 : 0));
  } while (value);
  return Buffer.from(output);
}

function appendTouchObserver(wasm) {
  const inventory = sections(wasm);
  const functions = inventory.find(item => item.id === 3);
  const code = inventory.find(item => item.id === 10);
  const types = inventory.find(item => item.id === 1);
  const typeReader = new Reader(wasm, types.payload, types.end);
  const signatures = typeReader.vector(reader => {
    assert.equal(reader.byte(), 0x60);
    return {
      parameters: reader.vector(item => item.byte()),
      results: reader.vector(item => item.byte()),
    };
  });
  typeReader.done();
  assert.deepEqual(signatures[11], { parameters: [], results: [] });
  const functionReader = new Reader(wasm, functions.payload, functions.end);
  const count = functionReader.unsigned(), entries = functionReader.offset;
  const codeReader = new Reader(wasm, code.payload, code.end);
  assert.equal(codeReader.unsigned(), count);
  const bodiesBegin = codeReader.offset, bodyHashes = [];
  let locals;
  for (let index = 0; index < count; ++index) {
    const length = codeReader.unsigned(), start = codeReader.offset;
    codeReader.take(length);
    bodyHashes.push(sha256(wasm.subarray(start, start + length)));
    if (index + 362 === 1925) {
      assert.equal(start, 1693916);
      assert.equal(start + length, 1715998);
      const reader = new Reader(wasm, start, start + length);
      assert.deepEqual(reader.vector(item => [item.unsigned(), item.byte()]),
        [[15, 0x7f], [3, 0x7e], [8, 0x7d], [6, 0x7c]]);
      assert.equal(reader.offset, 0x19d8e5);
      locals = wasm.subarray(start, reader.offset);
    }
  }
  codeReader.done();
  assert(locals);
  const regions = [
    { role: 'original-stack-allocation', begin: 0x19d8e5, end: 0x19d8ef },
    {
      role: 'original-generation-dimensions-mouse-contact-and-touch-queue',
      begin: 0x19ee1d,
      end: 0x19fcea,
      firstInstruction: 2365,
      lastInstruction: 4063,
    },
    {
      role: 'original-escape-desktop-focus-generation-and-keyboard-activation',
      begin: 0x19fef0,
      end: 0x1a05c4,
      firstInstruction: 4297,
      lastInstruction: 5043,
    },
  ];
  const instructions = regions.map(region => wasm.subarray(region.begin, region.end));
  assert.equal(instructions[0].toString('hex'), '230041c0046b22042400');
  const epilogue = Buffer.concat([
    Buffer.from([0x20, 4, 0x41]), leb(576), Buffer.from([0x6a, 0x24, 0, 0x0b]),
  ]);
  const body = Buffer.concat([locals, ...instructions, epilogue]);
  const replacements = new Map([
    [3, Buffer.concat([leb(count + 1), wasm.subarray(entries, functions.end), leb(11)])],
    [10, Buffer.concat([leb(count + 1), wasm.subarray(bodiesBegin, code.end),
      leb(body.length), body])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(item => {
    const payload = replacements.get(item.id);
    return payload ? Buffer.concat([Buffer.from([item.id]), leb(payload.length), payload])
      : wasm.subarray(item.start, item.end);
  })]);
  const patched = addFunctionExports(appended, {
    ...exportsAdded, observe_touchRouting: 362 + count,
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
  for (const expected of bodyHashes)
    assert.equal(sha256(reader.take(reader.unsigned())), expected);
  assert.equal(sha256(reader.take(reader.unsigned())), sha256(body));
  reader.done();
  return {
    bytes: patched.bytes,
    transformation: {
      kind: 'append-original-touch-routing-region-and-test-exports',
      capturedFunction: 1925,
      originalFunctionBodiesUnchanged: true,
      originalBodyCount: count,
      originalBodyIdentitiesSha256: sha256(Buffer.from(bodyHashes.join('\n'))),
      regions: regions.map((region, index) => ({
        ...region, instructionsSha256: sha256(instructions[index]),
      })),
      helperType: 11,
      helperBodySha256: sha256(body),
      epilogueHex: epilogue.toString('hex'),
      preservedSections,
      dataUnchanged: preservedSections.some(item => item.section === 11),
      instrumentedSha256: sha256(patched.bytes),
      exports: patched.transformation.exports,
    },
  };
}

let compiled;
async function fixture() {
  compiled ??= (async () => {
    const [wasm, js] = await Promise.all([
      fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
      fs.readFile(path.join(root, 'reference/52618cae/client.js')),
    ]);
    assert.equal(sha256(wasm), ORIGINAL_SHA);
    assert.equal(sha256(js), JS_SHA);
    assert(js.includes(Buffer.from(`Ka:${hostCopySource}`)));
    const patched = appendTouchObserver(wasm);
    return { module: await WebAssembly.compile(patched.bytes),
      transformation: patched.transformation };
  })();
  return compiled;
}

function signedIdentifier(value) {
  assert(typeof value === 'string' && /^-?(0|[1-9][0-9]*)$/.test(value));
  const result = BigInt(value);
  assert(result >= -(1n << 63n) && result < (1n << 63n));
  return result;
}

export async function openTouchRoutingOriginal({ width = 1000, height = 500 } = {}) {
  const original = await fixture(), imports = {}, hostCalls = [];
  const copyContext = { P: null };
  const originalHostCopy = vm.runInNewContext(`(${hostCopySource})`, copyContext);
  let e;
  for (const entry of WebAssembly.Module.imports(original.module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      hostCalls.push({ module: entry.module, name: entry.name, args: args.map(String) });
      if (entry.module === 'a' && entry.name === 'Ka') {
        const [destination, source, length] = args;
        assert(args.every(value => Number.isInteger(value) && value >= 0));
        assert(source + length <= e.Nf.buffer.byteLength);
        assert(destination + length <= e.Nf.buffer.byteLength);
        copyContext.P = new Uint8Array(e.Nf.buffer);
        return originalHostCopy(...args);
      }
      throw new Error(`Unexpected host import ${entry.module}.${entry.name}`);
    };
  }
  const instance = await WebAssembly.instantiate(original.module, imports);
  e = instance.exports;
  const targets = new Map(), byPointer = new Map();
  const view = () => new DataView(e.Nf.buffer);
  const bytes = () => new Uint8Array(e.Nf.buffer);
  const get = at => view().getUint32(at, true);
  const put = (at, value) => view().setUint32(at, value, true);
  const float = (at, value) => view().setFloat32(at, value, true);
  const alloc = size => {
    const at = e.Qf(size);
    assert(at > 0);
    bytes().fill(0, at, at + size);
    return at;
  };
  const context = alloc(240), window = alloc(232), platform = alloc(12);
  const eventStorage = alloc(56 * 256);
  [1, 0, 0, 1, 0, 0].forEach((value, index) => float(context + index * 4, value));
  put(platform + 8, window);
  put(6245128, platform);
  put(window + 228, 0);
  put(locations.eventData, eventStorage);
  put(locations.eventCapacity, 256);
  bytes()[5440140] = 0;
  // f375 reads its existing deterministic clock cache without reaching the host.
  bytes()[4648928] = 1;
  bytes()[6236056] = 1;
  const name = pointer => pointer ? byPointer.get(pointer) ?? `unknown:${pointer}` : null;
  const ids = (at, countOffset, pointerOffset, inlineOffset) => {
    const count = get(at + countOffset);
    assert(count <= 4096, 'Unexpected identifier vector size');
    const data = get(at + pointerOffset) || at + inlineOffset;
    return Array.from({ length: count }, (_, index) =>
      view().getBigInt64(data + index * 8, true).toString());
  };
  const targetState = target => {
    const at = target.pointer;
    return {
      id: target.id,
      kind: target.kind,
      rect: target.rect,
      destroyed: target.destroyed,
      registered: Array.from({ length: get(locations.targets) }, (_, index) =>
        get(get(locations.targetData) + index * 4)).includes(at),
      generation: get(at + 448),
      active: ids(at, 456, 464, 472),
      released: ids(at, 512, 520, 528),
      gesture: ids(at, 568, 576, 584),
      mouse: {
        primaryDown: Boolean(bytes()[at + 436]),
        primaryPressed: Boolean(bytes()[at + 437]),
        keyboardDown: Boolean(bytes()[at + 438]),
        keyboardPressed: Boolean(bytes()[at + 439]),
        released: Boolean(bytes()[at + 440]),
        secondaryPressed: Boolean(bytes()[at + 441]),
        hovered: Boolean(bytes()[at + 442]),
        retainedCapture: Boolean(bytes()[at + 445]),
      },
    };
  };
  const snapshot = () => {
    const count = get(locations.contacts);
    assert(count <= 4096, 'Unexpected contact count');
    const data = get(locations.contactData) || locations.contactInline;
    return {
      generation: get(locations.generation),
      queuedEvents: get(locations.events),
      started: Array.from({ length: get(locations.started) }, (_, index) =>
        view().getBigInt64(get(locations.startedData) + index * 8, true).toString()),
      targets: [...targets.values()].map(targetState),
      contacts: Array.from({ length: count }, (_, index) => {
        const at = data + index * 48;
        return {
          id: view().getBigInt64(at, true).toString(),
          current: [view().getFloat32(at + 8, true), view().getFloat32(at + 12, true)],
          previous: [view().getFloat32(at + 16, true), view().getFloat32(at + 20, true)],
          newlyStarted: Boolean(bytes()[at + 24]),
          clickOwner: name(get(at + 28)),
          gestureOwner: name(get(at + 32)),
          timestamp: view().getFloat64(at + 40, true),
        };
      }),
      retainedMouseTarget: name(get(5438088)),
      secondaryMouseTarget: name(get(5438092)),
      focusedTarget: name(get(5438096)),
    };
  };
  const createTarget = ({ id, rect, kind = 'button' }) => {
    assert(typeof id === 'string' && id && !targets.has(id));
    assert(['button', 'gesture', 'focus-button'].includes(kind));
    assert(Array.isArray(rect) && rect.length === 4 && rect.every(Number.isFinite));
    const pointer = alloc(640), region = alloc(432);
    if (kind === 'gesture') e.observe_gestureTargetConstruct(pointer);
    else e.observe_buttonTargetConstruct(pointer, kind === 'button' ? 1 : 0);
    e.observe_rectangle(region, context, ...rect);
    const vtable = get(pointer);
    const callbacks = [4, 5, 6].map(slot => e.yg.get(get(vtable + slot * 4))(pointer));
    assert.deepEqual(callbacks, kind === 'gesture' ? [1, 1, 0] :
      kind === 'focus-button' ? [0, 0, 1] : [0, 0, 0]);
    const target = { id, kind, pointer, region, rect: [...rect], destroyed: false };
    targets.set(id, target);
    byPointer.set(pointer, id);
    return { id, kind, rect: [...rect], pointer, vtable, callbacks };
  };
  let frameNumber = 0;
  const frame = ({
    events = [], targets: order = [...targets.keys()].filter(id => !targets.get(id).destroyed),
    remove = [], mouse = {}, now = frameNumber * 16,
    rectangles = {}, blur = false, focus = {},
    width: frameWidth = width, height: frameHeight = height,
  } = {}) => {
    assert(Number.isInteger(frameWidth) && frameWidth > 0 && frameWidth <= 0x7fffffff);
    assert(Number.isInteger(frameHeight) && frameHeight > 0 && frameHeight <= 0x7fffffff);
    assert(events.length <= 256);
    assert.equal(new Set(order).size, order.length);
    put(window + 220, frameWidth);
    put(window + 224, frameHeight);
    view().setFloat64(6236048, now, true);
    put(5773976, mouse.x ?? -100000);
    put(5773980, mouse.y ?? -100000);
    bytes()[5774513] = Number(Boolean(mouse.primaryPressed));
    bytes()[5774514] = Number(Boolean(mouse.secondaryPressed));
    bytes()[5775025] = Number(Boolean(mouse.primaryReleased));
    bytes()[5774001] = Number(Boolean(mouse.primaryDown));
    put(5438100, 0);
    bytes()[5775561] = 1;
    bytes()[5775560] = Number(focus.desktopPointer === false);
    bytes()[5775536] = 0;
    put(6568132, 0);
    bytes()[5775537] = 0;
    bytes()[5774553] = Number(Boolean(focus.dismissPressed));
    for (const [key, index] of [['enter', 40], ['return2', 158], ['keypadEnter', 88]]) {
      const selected = (focus.activationKey ?? 'enter') === key;
      bytes()[5774512 + index] = Number(selected && Boolean(focus.activationPressed));
      bytes()[5774000 + index] = Number(selected && Boolean(focus.activationHeld));
    }
    for (const [id, rect] of Object.entries(rectangles)) {
      const target = targets.get(id);
      assert(target && !target.destroyed, `Unknown or destroyed target ${id}`);
      assert(Array.isArray(rect) && rect.length === 4 && rect.every(Number.isFinite));
      e.observe_rectangle(target.region, context, ...rect);
      target.rect = [...rect];
    }
    put(locations.targets, 0);
    for (const id of order) {
      const target = targets.get(id);
      assert(target && !target.destroyed, `Unknown or destroyed target ${id}`);
      e.observe_register(target.pointer, target.region);
    }
    for (const id of remove) {
      const target = targets.get(id);
      assert(target && !target.destroyed, `Unknown or destroyed target ${id}`);
      e.observe_targetDestroy(target.pointer);
      target.destroyed = true;
    }
    for (const [index, event] of events.entries()) {
      const type = eventTypes[event.type] ?? event.type;
      assert([1792, 1793, 1794].includes(type), 'Unsupported touch event');
      assert(Number.isFinite(event.x) && Number.isFinite(event.y));
      const at = eventStorage + index * 56;
      bytes().fill(0, at, at + 56);
      put(at, type);
      view().setBigInt64(at + 16, signedIdentifier(event.id), true);
      float(at + 24, event.x);
      float(at + 28, event.y);
    }
    put(locations.events, events.length);
    if (blur) e.observe_blur();
    e.observe_touchRouting();
    ++frameNumber;
    return { frame: frameNumber, dimensions: [frameWidth, frameHeight],
      registrationOrder: order.filter(id => !remove.includes(id)),
      removedTargets: [...remove],
      blur,
      mouseInput: { ...mouse },
      focusInput: { ...focus },
      events: events.map(event => ({ ...event, originalType: eventTypes[event.type] ?? event.type })),
      ...snapshot() };
  };
  return { createTarget, frame, snapshot, hostCalls, transformation: original.transformation };
}

export async function probeTouchRoutingEvidence() {
  const cases = [];
  const run = async (name, setup, steps) => {
    const original = await openTouchRoutingOriginal();
    const constructors = setup.map(target => original.createTarget(target));
    const frames = steps.map(step => original.frame(step));
    assert(original.hostCalls.every(call => call.module === 'a' && call.name === 'Ka'));
    cases.push({ name, constructors, frames, hostCalls: original.hostCalls });
    return original.transformation;
  };
  const twoButtons = [
    { id: 'left', rect: [100, 50, 200, 200] },
    { id: 'right', rect: [600, 50, 200, 200] },
  ];
  const touch = (type, id, x, y = 0.2) => ({ type, id, x, y });
  const transformation = await run('independent-multiple-touches', twoButtons, [
    { events: [touch('begin', '-9223372036854775808', 0.2),
      touch('begin', '9223372036854775807', 0.7)] },
    { events: [touch('end', '9223372036854775807', 0.7)] },
    { events: [touch('end', '-9223372036854775808', 0.2)] },
    {},
  ]);
  await run('cross-target-end', twoButtons, [
    { events: [touch('begin', '42', 0.2)] },
    { events: [touch('end', '42', 0.7)] },
  ]);
  await run('outside-end', twoButtons, [
    { events: [touch('begin', '43', 0.2)] },
    { events: [touch('end', '43', 0.9, 0.9)] },
  ]);
  await run('move-out-and-back', twoButtons, [
    { events: [touch('begin', '44', 0.2)] },
    { events: [touch('move', '44', 0.9, 0.9)] },
    { events: [touch('move', '44', 0.2)] },
    { events: [touch('end', '44', 0.2)] },
  ]);
  await run('same-frame-fast-tap', twoButtons, [
    { events: [touch('begin', '45', 0.2), touch('end', '45', 0.2)] },
    {},
  ]);
  await run('multi-frame-held-contact', twoButtons, [
    { events: [touch('begin', '46', 0.2)] },
    {},
    { width: 2000, height: 1000, events: [touch('move', '46', 0.1, 0.1)] },
    { width: 2000, height: 1000, events: [touch('end', '46', 0.1, 0.1)] },
  ]);
  await run('cancel-injected-as-original-end', twoButtons, [
    { events: [touch('begin', '47', 0.2)] },
    { events: [touch('cancel', '47', 0.2)] },
  ]);
  await run('missing-start', twoButtons, [
    { events: [touch('move', '48', 0.2), touch('end', '48', 0.2)] },
    { events: [touch('begin', '49', 0.95, 0.95)] },
    { events: [touch('end', '49', 0.2)] },
  ]);
  await run('target-destruction', twoButtons, [
    { events: [touch('begin', '50', 0.2)] },
    { remove: ['left'] },
    { events: [touch('end', '50', 0.7)] },
  ]);
  await run('overlapping-buttons-last-registered-wins', [
    { id: 'back', rect: [100, 50, 200, 200] },
    { id: 'front', rect: [100, 50, 200, 200] },
  ], [
    { events: [touch('begin', '51', 0.2)] },
    { events: [touch('end', '51', 0.2)] },
  ]);
  await run('click-front-gesture-back', [
    { id: 'back', kind: 'gesture', rect: [100, 50, 200, 200] },
    { id: 'front', rect: [100, 50, 200, 200] },
  ], [
    { events: [touch('begin', '52', 0.2), touch('begin', '53', 0.25)] },
    { events: [touch('move', '52', 0.21), touch('end', '53', 0.25)] },
    { events: [touch('end', '52', 0.2)] },
  ]);
  const burst = Array.from({ length: 40 }, (_, index) => String(100 + index));
  await run('contact-and-target-vector-growth', twoButtons, [
    { events: burst.map(id => touch('begin', id, 0.2)) },
    { events: burst.filter((_, index) => index % 2).map(id => touch('end', id, 0.2)) },
    { events: burst.filter((_, index) => !(index % 2)).map(id => touch('end', id, 0.2)) },
    {},
  ]);
  await run('current-target-geometry', twoButtons, [
    { events: [touch('begin', '201', 0.2)] },
    { rectangles: { left: [800, 400, 100, 100] },
      events: [touch('end', '201', 0.2)] },
    { rectangles: { left: [100, 50, 200, 200] },
      events: [touch('begin', '202', 0.2)] },
    { rectangles: { left: [800, 400, 100, 100] },
      events: [touch('end', '202', 0.85, 0.9)] },
  ]);
  await run('unregistered-owner-remains-stale', twoButtons, [
    { events: [touch('begin', '203', 0.2)] },
    { targets: ['right'] },
    { targets: ['right'], events: [touch('end', '203', 0.2)] },
    { targets: ['right'] },
    {},
  ]);
  await run('registration-order-changes-with-held-owner', [
    { id: 'back', rect: [100, 50, 200, 200] },
    { id: 'front', rect: [100, 50, 200, 200] },
  ], [
    { events: [touch('begin', '204', 0.2)] },
    { targets: ['front', 'back'], events: [
      touch('begin', '205', 0.2), touch('end', '204', 0.2)] },
    { events: [touch('end', '205', 0.2)] },
  ]);
  await run('blur-preserves-active-and-pending-touches', twoButtons, [
    { events: [touch('begin', '300', 0.2)] },
    { blur: true, events: [touch('begin', '301', 0.7)] },
    { events: [touch('end', '300', 0.2)] },
    { events: [touch('end', '301', 0.7)] },
  ]);
  const gesture = { id: 'gesture', kind: 'gesture', rect: [100, 50, 200, 200] };
  await run('gesture-only-also-owns-clicks', [gesture], [
    { events: [touch('begin', '-9223372036854775808', 0.2),
      touch('begin', '9223372036854775807', 0.25)] },
    { events: [touch('move', '-9223372036854775808', 0.3),
      touch('move', '-9223372036854775808', 0.4)] },
    {},
    { events: [touch('end', '-9223372036854775808', 0.9, 0.9)] },
    { events: [touch('end', '9223372036854775807', 0.25)] },
  ]);
  await run('front-gesture-also-wins-click', [
    { id: 'button', rect: [100, 50, 200, 200] }, gesture,
  ], [
    { events: [touch('begin', '400', 0.2)] },
    { targets: ['gesture', 'button'], events: [touch('begin', '401', 0.2)] },
    { events: [touch('end', '400', 0.2), touch('end', '401', 0.2)] },
  ]);
  await run('last-gesture-wins-and-held-owner-survives-reordering', [
    { id: 'back', kind: 'gesture', rect: [100, 50, 200, 200] },
    { id: 'front', kind: 'gesture', rect: [100, 50, 200, 200] },
  ], [
    { events: [touch('begin', '402', 0.2)] },
    { targets: ['front', 'back'], events: [touch('begin', '403', 0.2)] },
    { events: [touch('end', '402', 0.2), touch('end', '403', 0.2)] },
  ]);
  await run('gesture-frame-history-not-last-event-history', [gesture], [
    { events: [touch('begin', '404', 0.2), touch('move', '404', 0.21),
      touch('move', '404', 0.22)] },
    { events: [touch('move', '404', 0.23), touch('move', '404', 0.24)] },
    {},
    { events: [touch('move', '404', 0.25)] },
    { events: [touch('end', '404', 0.25)] },
  ]);
  for (const removed of ['button', 'gesture'])
    await run(`split-owners-destroy-${removed}`, [
      gesture, { id: 'button', rect: [100, 50, 200, 200] },
    ], [
      { events: [touch('begin', '405', 0.2)] },
      { remove: [removed], events: [touch('move', '405', 0.25)] },
      { events: [touch('end', '405', 0.25)] },
    ]);
  await run('unregistered-gesture-remains-stale', [gesture, twoButtons[1]], [
    { events: [touch('begin', '406', 0.2)] },
    { targets: ['right'], events: [touch('move', '406', 0.25)] },
    { targets: ['right'] },
    { targets: ['right'], events: [touch('end', '406', 0.25)] },
    {},
  ]);
  await run('gesture-current-geometry-end', [gesture], [
    { events: [touch('begin', '407', 0.2)] },
    { rectangles: { gesture: [800, 400, 100, 100] },
      events: [touch('end', '407', 0.2)] },
    { rectangles: { gesture: [100, 50, 200, 200] },
      events: [touch('begin', '408', 0.2)] },
    { rectangles: { gesture: [800, 400, 100, 100] },
      events: [touch('end', '408', 0.85, 0.9)] },
  ]);
  await run('gesture-vectors-grow-and-shrink-in-order', [gesture], [
    { events: burst.map(id => touch('begin', id, 0.2)) },
    { events: burst.filter((_, index) => index % 2).map(id => touch('end', id, 0.2)) },
    { events: burst.filter((_, index) => !(index % 2)).map(id => touch('end', id, 0.2)) },
    {},
  ]);
  await run('gesture-target-receives-ordinary-mouse-input', [gesture], [
    { mouse: { x: 200, y: 100, primaryDown: true, primaryPressed: true } },
    { mouse: { x: 200, y: 100, primaryReleased: true } },
    { mouse: { x: 200, y: 100, secondaryPressed: true } },
    { mouse: { x: 900, y: 450 } },
  ]);
  const overlap = [
    { id: 'back', kind: 'gesture', rect: [100, 50, 200, 200] },
    { id: 'front', kind: 'gesture', rect: [100, 50, 200, 200] },
    { id: 'button', rect: [100, 50, 200, 200] },
  ];
  await run('wheel-behind-ordinary-click-target', [gesture, overlap[2]], [
    { mouse: { x: 200, y: 100, primaryDown: true, primaryPressed: true } },
    { mouse: { x: 200, y: 100, primaryReleased: true } },
    { mouse: { x: 200, y: 100, secondaryPressed: true } },
  ]);
  await run('wheel-last-eligible-registration-wins', overlap, [
    { mouse: { x: 200, y: 100 } },
    { targets: ['front', 'back', 'button'], mouse: { x: 200, y: 100 } },
    { targets: ['back', 'button'], mouse: { x: 200, y: 100 } },
    { targets: ['button'], mouse: { x: 200, y: 100 } },
  ]);
  await run('wheel-current-geometry-includes-boundaries', [gesture], [
    { mouse: { x: 100, y: 50 } },
    { mouse: { x: 300, y: 250 } },
    { mouse: { x: 301, y: 250 } },
    { rectangles: { gesture: [800, 400, 100, 100] },
      mouse: { x: 200, y: 100 } },
    { mouse: { x: 850, y: 450 } },
  ]);
  await run('wheel-registration-and-destruction', [
    gesture, { ...twoButtons[1], kind: 'gesture' },
  ], [
    { mouse: { x: 200, y: 100 } },
    { targets: ['right'], mouse: { x: 200, y: 100 } },
    { mouse: { x: 200, y: 100 } },
    { remove: ['gesture'], mouse: { x: 200, y: 100 } },
    { mouse: { x: 700, y: 100 } },
    { targets: [], mouse: { x: 700, y: 100 } },
  ]);
  await run('wheel-owner-is-independent-of-touch-owner', [
    gesture, { ...twoButtons[1], kind: 'gesture' },
  ], [
    { mouse: { x: 700, y: 100 },
      events: [touch('begin', '500', 0.2)] },
    { mouse: { x: 200, y: 100 },
      events: [touch('move', '500', 0.7)] },
    { mouse: { x: 900, y: 450 },
      events: [touch('end', '500', 0.2)] },
  ]);
  const manyWheelTargets = Array.from({ length: 48 }, (_, index) => ({
    id: `wheel-${index}`, kind: 'gesture', rect: [100, 50, 200, 200],
  }));
  const reverseWheelOrder = manyWheelTargets.map(target => target.id).reverse();
  await run('wheel-target-registration-vector-growth', manyWheelTargets, [
    { mouse: { x: 200, y: 100 } },
    { targets: reverseWheelOrder, mouse: { x: 200, y: 100 } },
    { targets: ['wheel-17', 'wheel-42'], mouse: { x: 200, y: 100 } },
    { targets: [], mouse: { x: 200, y: 100 } },
  ]);
  const focusButtons = twoButtons.map(target => ({ ...target, kind: 'focus-button' }));
  const press = (x = 200) => ({
    x, y: 100, primaryDown: true, primaryPressed: true,
  });
  await run('focus-primary-press-not-hover-or-release', focusButtons, [
    { mouse: { x: 200, y: 100 } },
    { mouse: press() },
    { mouse: { x: 700, y: 100, primaryReleased: true } },
    { mouse: press(700) },
    { mouse: { x: 950, y: 450, primaryDown: true, primaryPressed: true } },
  ]);
  await run('focus-ineligible-front-clears-instead-of-falling-through', [
    focusButtons[0], { id: 'front', rect: [100, 50, 200, 200] },
  ], [
    { targets: ['left'], mouse: press() },
    { mouse: press() },
    { targets: ['front', 'left'], mouse: press() },
  ]);
  for (const activationKey of ['enter', 'return2', 'keypadEnter'])
    await run(`focus-keyboard-${activationKey}-edge-hold-release`, focusButtons, [
      { mouse: press() },
      { focus: { activationKey, activationPressed: true, activationHeld: true } },
      { focus: { activationKey, activationHeld: true } },
      { focus: { activationKey, activationPressed: true } },
      {},
    ]);
  await run('focus-escape-precedes-desktop-reacquisition', focusButtons, [
    { mouse: press() },
    { focus: { activationPressed: true, activationHeld: true } },
    { focus: { dismissPressed: true }, mouse: press(700) },
    { focus: { dismissPressed: true } },
  ]);
  await run('focus-stale-registration-and-destruction', focusButtons, [
    { mouse: press() },
    { focus: { activationPressed: true, activationHeld: true } },
    { targets: ['right'], focus: { activationHeld: true } },
    { mouse: press() },
    { remove: ['left'], focus: { activationPressed: true, activationHeld: true } },
  ]);
  await run('focus-touch-begin-not-held-move-or-end', focusButtons, [
    { focus: { desktopPointer: false }, events: [touch('begin', '601', 0.2)] },
    { focus: { desktopPointer: false, activationPressed: true, activationHeld: true },
      events: [touch('move', '601', 0.7)] },
    { focus: { desktopPointer: false }, events: [touch('end', '601', 0.7)] },
    { focus: { desktopPointer: false }, events: [touch('begin', '602', 0.7)] },
    { focus: { desktopPointer: false }, events: [touch('begin', '603', 0.95, 0.95)] },
  ]);
  await run('focus-touch-physics-ignores-desktop-press', focusButtons, [
    { focus: { desktopPointer: false }, mouse: press() },
    { mouse: press() },
    { focus: { desktopPointer: false }, mouse: press(700) },
    { focus: { desktopPointer: false, dismissPressed: true }, mouse: press() },
  ]);
  await run('focus-new-touch-then-desktop-press-order', focusButtons, [
    { mouse: press(), events: [touch('begin', '604', 0.7)] },
    { focus: { desktopPointer: false }, mouse: press(),
      events: [touch('begin', '605', 0.7)] },
    { events: [touch('begin', '606', 0.95, 0.95)] },
  ]);
  return {
    schema: 'world.client-touch-routing-original-evidence/1',
    build: BUILD,
    originalSha256: ORIGINAL_SHA,
    originalJsSha256: JS_SHA,
    producer: 'independent-WABT-static-boundaries-and-Node-WebAssembly-runtime',
    transformation,
    semantics: {
      targetConstruction: 'unchanged-f465-mode1-button-mode0-focus-button-and-f730-gesture',
      rectangleAndRegistration: 'unchanged-f418-and-f426',
      targetDestruction: 'unchanged-f370-including-f2444-owner-detachment',
      eventEncoding: 'original-56-byte-queue-i64-id-f32-normalized-coordinates',
      cancel: 'test-input-alias-for-1793-not-proof-of-browser-cancel-translation',
      routing: 'original-instructions-no-JavaScript-reference-algorithm',
      hostRuntimeCopy: {
        import: 'a.Ka',
        originalJsLine: 241,
        originalFunctionSha256: sha256(hostCopySource),
        implementation: 'verbatim-original-client.js-function-evaluated-with-only-P-heap-view',
      },
    },
    limits: [
      'SDL/browser event collection before f1925 instruction2365 is not executed.',
      'Pinch-distance/cursor code between instructions4064 and4296 is omitted.',
      'The appended focus region is complete, but only non-text targets and the cached desktop/touch selector are observed.',
      'Renderer traversal, next-frame target-list swapping, cursor host effects and gameplay are not executed.',
      'Rectangles are registered explicitly before each observed frame without an outer clipping path.',
      'The existing f375 cached clock is supplied deterministically; only verbatim original a.Ka is allowed.',
      'REA is unavailable in this session; these are independently retained WABT and Wasm-engine observations.',
    ],
    cases,
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const report = await probeTouchRoutingEvidence();
  process.stdout.write(`${JSON.stringify(report, null, 2)}\n`);
}
