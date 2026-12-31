import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports } from './original-runner.mjs';
import { makeWorld } from './world-probe.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';
import { normalizeHomeReadyCommands } from './home-ready-composite-probe.mjs';
import { normalizeSettingsChromeResources } from './settings-chrome-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));

export async function openAccountHeaderOriginal({ title = 'Account' } = {}) {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_text: 402,
    observe_target: 834,
    observe_close: 890,
    observe_paddedClose: 889,
    observe_header: 888,
    observe_measure: 723,
    observe_draw: 2231,
    observe_constructWorld: 1514,
    observe_consumeWorld: 1568,
  });
  const measurements = [];
  const state = await makeWorld(await WebAssembly.compile(patched.bytes), {
    hostImport({ module, name, args, exports }) {
      if (module === 'a' && name === 'c' && args[0] === 4614462) {
        const view = new DataView(exports.Nf.buffer), descriptor = args[2];
        const font = view.getFloat64(descriptor, true);
        const pointer = view.getUint32(descriptor + 8, true);
        const length = view.getUint32(descriptor + 12, true);
        const text = Buffer.from(new Uint8Array(exports.Nf.buffer, pointer, length))
          .toString('utf8');
        const width = [...text].length * font * 0.5;
        measurements.push({ text, font, width });
        return width;
      }
      return undefined;
    },
  });
  const { e, alloc, put, get, view } = state;
  const bytes = new Uint8Array(e.Nf.buffer);
  const number = (at, value) => view().setFloat32(at, value, true);
  const initializeContext = (at, surface) => {
    bytes.fill(0, at, at + 240);
    for (const offset of [0, 12, 104, 116]) number(at + offset, 1);
    bytes[at + 48] = 1;
    view().setFloat64(at + 168, 1, true);
    put(at + 228, surface);
  };
  for (const at of [4649505, 4649482, 6244104, 5775561, 4648928, 6236056])
    bytes[at] = 1;
  initializeContext(6243872, 9);
  const text = Buffer.from(title), data = alloc(text.length + 1);
  bytes.set(text, data);
  const color = alloc(3), outline = alloc(3);
  bytes.set([255, 255, 255], color);
  const textHolder = alloc(64), target = alloc(640);
  const close = alloc(648), paddedClose = alloc(656), header = alloc(816);
  e.observe_text(textHolder + 4, data, text.length, 24, color, 0.12, outline);
  e.observe_target(target);
  e.observe_close(close, target);
  e.observe_paddedClose(paddedClose, close);
  e.observe_header(header + 8, textHolder, paddedClose);
  const context = alloc(240), constraints = alloc(64), inner = alloc(16);
  const result = alloc(24), paths = new Map();
  const draw = ({
    limits = [640, 608, 640, 608], touch = false,
    generation = 7, eventGeneration = 0,
    primaryReleased = false, releasedTouches = 0, page = 2,
    primaryDown = false, hovered = false, activeTouches = 0,
    invalidate = true,
    transform = [1, 0, 0, 1, 0, 0],
    clip = [-10000, -10000, 20000, 20000],
  } = {}) => {
    bytes[5775560] = Number(touch);
    bytes[5775536] = 0;
    bytes[5775537] = 0;
    put(6568132, 0);
    if (invalidate) bytes[header + 804] = 0;
    put(5438104, generation);
    put(header + 528, eventGeneration);
    bytes[header + 520] = Number(primaryReleased);
    bytes[header + 518] = Number(primaryDown);
    bytes[header + 522] = Number(hovered);
    put(header + 536, activeTouches);
    put(header + 592, releasedTouches);
    put(4643876, page);
    initializeContext(context, 77);
    transform.forEach((value, index) => number(context + index * 4, value));
    limits.forEach((value, index) => {
      number(constraints + index * 4, value);
      number(inner + index * 4, Math.fround(Math.max(Math.fround(value + -20), 0)));
    });
    view().setFloat64(constraints + 16, 16, true);
    put(constraints + 24, context);
    [...clip, 0, 0].forEach((value, index) => number(constraints + 28 + index * 4, value));
    const beforeMeasurements = measurements.length, beforeImports = state.calls.length;
    e.observe_measure(result, header + 8, inner);
    const measured = Array.from({ length: 6 }, (_, index) =>
      Math.fround(view().getFloat32(result + index * 4, true) + 20));
    put(4648944, 0);
    e.observe_draw(header, constraints);
    const raw = Buffer.from(bytes.slice(get(4648952), get(4648952) + get(4648944)));
    const commands = decodeCanvasCommands(raw).map(command => ({
      opcode: command.opcode, operands: command.operands.map(operand => operand.value),
    }));
    return {
      input: { limits, touch, generation, eventGeneration, primaryReleased,
        releasedTouches, primaryDown, hovered, activeTouches, invalidate,
        page, transform, clip },
      measured, pageAfter: get(4643876),
      drawCommands: normalizeHomeReadyCommands(commands),
      resources: normalizeSettingsChromeResources(commands, 77, paths),
      commands, commandsSha256: sha256(raw),
      measurements: measurements.slice(beforeMeasurements),
      imports: state.calls.slice(beforeImports),
      transformAfter: Array.from({ length: 6 }, (_, index) =>
        view().getFloat32(context + index * 4, true)),
      targetGenerationAfter: get(header + 528),
    };
  };
  return { draw, transformation: patched.transformation };
}

export async function observeAccountHeader() {
  const original = await openAccountHeaderOriginal(), observations = [];
  for (const touch of [false, true]) {
    for (const limits of [[640, 608, 640, 608], [1280, 655, 1280, 655],
      [844, 390, 844, 390], [100, 20, 100, 20], [0, 0, 0, 0],
      [10, 0, 1000, 1000], [8, 20, 20, 40]]) {
      for (const transform of [[1, 0, 0, 1, 0, 0], [2, 0, 0, 2, 30, -20]])
        observations.push(original.draw({ touch, limits, transform }));
    }
    for (const page of [0, 1, 2, 4]) {
      for (const eventGeneration of [6, 7]) {
        for (const event of [
          {}, { primaryReleased: true }, { releasedTouches: 1 },
        ]) {
          const observation = original.draw({ touch, page, eventGeneration, ...event });
          const closed = page === 2 && eventGeneration === 7 &&
            (event.primaryReleased || event.releasedTouches);
          assert.equal(observation.pageAfter, closed ? 0 : page);
          observations.push(observation);
        }
      }
    }
  }
  return {
    schema: 'client.account-header-original/1', build: BUILD,
    originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    transformation: original.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    fixture: { title: 'Account', textMetric: 'half-font-size-per-codepoint' },
    observations, result: 'bounded-original-observed',
    limitations: [
      'Original constructor helpers and entire unchanged header renderer execute; natural root construction is not exercised.',
      'Text, input facts, constraints, generation/release state and transform are declared fixture inputs.',
      'Synthetic width measurements are not browser font/pixel observations.',
      'No candidate comparison, full page clipping, provider action, live credential, Ready or integrity routine is exercised.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await observeAccountHeader();
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} original header observations; not candidate acceptance`);
}
