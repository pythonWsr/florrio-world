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

function functionHashes(wasm) {
  const code = sections(wasm).find(item => item.id === 10);
  const reader = new Reader(wasm, code.payload, code.end);
  const hashes = [];
  for (let count = reader.unsigned(); count; --count)
    hashes.push(sha256(reader.take(reader.unsigned())));
  reader.done();
  return hashes;
}

export async function openSettingsWrapperOriginal({
  title = 'Settings', labels = ['Game', 'Graphics', 'Controls', 'Credits'],
} = {}) {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_descriptor: 882,
    observe_descriptors: 2189,
    observe_wrapper: 2188,
    observe_wrapperFrame: 2186,
    observe_wrapperMeasure: 3801,
    observe_wrapperDraw: 3800,
    observe_headerMeasure: 3791,
    observe_headerDraw: 3790,
    observe_headerCopy: 842,
    observe_constructWorld: 1514,
    observe_consumeWorld: 1568,
  });
  const originalBodies = functionHashes(wasm);
  assert.deepEqual(functionHashes(patched.bytes), originalBodies);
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
  const floats = (at, count) => Array.from({ length: count }, (_, index) =>
    view().getFloat32(at + index * 4, true));
  const initializeContext = (at, surface) => {
    bytes.fill(0, at, at + 240);
    for (const offset of [0, 12, 104, 116]) number(at + offset, 1);
    bytes[at + 48] = 1;
    view().setFloat64(at + 168, 1, true);
    put(at + 228, surface);
  };
  bytes[4649505] = 1;
  bytes[4649482] = 1;
  bytes[6244104] = 1;
  bytes[5775561] = 1;
  bytes[5775560] = 0;
  initializeContext(6243872, 9);
  const text = value => {
    const data = Buffer.from(value, 'utf8'), pointer = alloc(data.length + 1);
    bytes.set(data, pointer);
    return [pointer, data.length];
  };
  const output = alloc(16), descriptors = alloc(128), vector = alloc(12);
  const callback = alloc(8), color = alloc(3), flag = alloc(1);
  const empty = alloc(8);
  put(empty, 4429932);
  bytes.set([80, 120, 160], color);
  assert.equal(labels.length, 4);
  for (const [index, label] of labels.entries()) {
    bytes[flag] = Number(index === 3);
    e.observe_descriptor(descriptors + index * 32, ...text(title),
      ...text(label), empty, flag);
  }
  e.observe_descriptors(vector, descriptors, 4);
  e.observe_wrapper(output, callback, 1, color, vector, 0);
  const owner = get(output + 12), logical = get(output + 8);
  assert.equal(logical, owner + 12);
  const header = get(owner + 100), wrapper = get(owner + 112);
  e.observe_headerCopy(logical + 40, get(owner + 36));
  const context = alloc(240), constraints = alloc(64), measured = alloc(24);
  const draw = ({ touch = false, extent = [640, 608], selected = 0,
    limits = [extent[0], extent[1], extent[0], extent[1]],
    clip = [-10000, -10000, 20000, 20000], headerOnly = false } = {}) => {
    bytes[5775561] = 1;
    bytes[5775560] = Number(touch);
    bytes[5775536] = 0;
    put(6568132, 0);
    put(logical + 32, selected);
    put(logical + 36, selected);
    e.observe_headerCopy(logical + 40, get(owner + 36) + selected * 32);
    initializeContext(context, 77);
    limits.forEach((value, index) => number(constraints + index * 4, value));
    view().setFloat64(constraints + 16, 16, true);
    put(constraints + 24, context);
    [...clip, 0, 0]
      .forEach((value, index) => number(constraints + 28 + index * 4, value));
    const beforeMeasurements = measurements.length, beforeImports = state.calls.length;
    const node = headerOnly ? header : wrapper;
    const table = get(node);
    assert.equal(table, headerOnly ? 4430016 : 4430100);
    const invalidate = e.yg.get(get(table + 16));
    invalidate(node);
    const measure = headerOnly ? e.observe_headerMeasure : e.observe_wrapperMeasure;
    const render = headerOnly ? e.observe_headerDraw : e.observe_wrapperDraw;
    measure(measured, node, constraints);
    put(4648944, 0);
    render(node, constraints);
    const raw = Buffer.from(bytes.slice(get(4648952),
      get(4648952) + get(4648944)));
    const commands = decodeCanvasCommands(raw).map(command => ({
      opcode: command.opcode, operands: command.operands.map(operand => operand.value),
    }));
    return {
      touch, extent, limits, clip, selected, headerOnly, measured: floats(measured, 6),
      commands, commandsHex: raw.toString('hex'), commandsSha256: sha256(raw),
      drawCommands: normalizeHomeReadyCommands(commands),
      measurements: measurements.slice(beforeMeasurements),
      imports: state.calls.slice(beforeImports),
      headerLayout: floats(header + 768, 46),
      wrapperLayout: floats(wrapper + 664, 64),
    };
  };
  return {
    draw, state, owner, logical, header, wrapper,
    transformation: {
      kind: 'original-settings-wrapper-export-only',
      originalFunctionBodiesUnchanged: true, originalBodyCount: originalBodies.length,
      originalBodyIdentitiesSha256: sha256(Buffer.from(originalBodies.join('\n'))),
      instrumentedSha256: sha256(patched.bytes),
    },
  };
}

export async function probeSettingsWrapper() {
  const original = await openSettingsWrapperOriginal();
  const observations = [];
  for (const touch of [false, true]) {
    for (const extent of [[640, 608], [1280, 655], [844, 390], [100, 20]]) {
      for (const selected of [0, 1, 2, 3])
        observations.push(original.draw({ touch, extent, selected }));
    }
  }
  return {
    schema: 'client.settings-wrapper-original/1',
    build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    transformation: original.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    fixture: {
      descriptorLabels: ['Game', 'Graphics', 'Controls', 'Credits'],
      header: 'Settings', content: 'original empty node',
      color: [80, 120, 160], textMetric: 'half-font-size-per-codepoint',
    },
    observations,
    result: 'bounded-original-observed',
    limitations: [
      'Explicit descriptor construction, not the natural Settings entry.',
      'Empty content isolates shared-wrapper behavior.',
      'No candidate, browser pixels, focus, scrolling or dropdown acceptance.',
    ],
  };
}

if (process.argv[1] &&
    path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const report = await probeSettingsWrapper();
  const output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Observed ${report.observations.length} original Settings wrappers.`);
}
