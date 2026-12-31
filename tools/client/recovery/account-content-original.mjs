import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports } from './original-runner.mjs';
import { makeWorld } from './world-probe.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';
import { normalizeHomeReadyCommands } from './home-ready-composite-probe.mjs';
import { normalizeSettingsChromeResources } from './settings-chrome-probe.mjs';
import { accountContentImageDraws } from './account-content-commands.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const textProviders = [3060, 3108, 3156, 3212, 3896, 3944];
const providerNodes = [
  { id: 3, color: [255, 231, 99], target: 32, text: 664, extent: 720 },
  { id: 1, color: [88, 101, 242], target: 776, text: 1408, extent: 1464 },
  { id: 2, color: [0, 0, 0], target: 1496, text: 2128, extent: 2184 },
];

// All addresses in this file are analysis-fixture locators, never client ABI.
export async function openAccountContentOriginal() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_text: 402, observe_target: 834, observe_assign: 415,
    observe_document: 625, observe_line: 488, observe_draw: 2230,
    observe_constructWorld: 1514, observe_consumeWorld: 1568,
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
  const heap = () => new Uint8Array(e.Nf.buffer);
  const number = (at, value) => view().setFloat32(at, value, true);
  const string = value => {
    const data = Buffer.from(value), at = alloc(data.length + 1);
    heap().set(data, at);
    return at;
  };
  const assign = (at, value) => {
    const data = string(value);
    e.observe_assign(at, data, Buffer.byteLength(value));
    e.Pf(data);
  };
  const initializeContext = (at, surface) => {
    heap().fill(0, at, at + 240);
    for (const offset of [0, 12, 104, 116]) number(at + offset, 1);
    heap()[at + 48] = 1;
    view().setFloat64(at + 168, 1, true);
    put(at + 228, surface);
  };
  for (const at of [4649505, 4649482, 6244104, 5775561, 4648928,
    6236056, 5662552, 5662553, 5402656, 4655600])
    heap()[at] = 1;
  initializeContext(6243872, 9);
  const owner = alloc(4680), node = owner + 8;
  const white = alloc(3), black = alloc(3);
  heap().set([255, 255, 255], white);
  const text = (at, value, font = 16) => {
    e.observe_text(at, string(value), Buffer.byteLength(value), font,
      white, 0.12, black);
  };
  for (const provider of providerNodes) {
    e.observe_target(node + provider.target);
    heap().set(provider.color, node + provider.target - 8);
    heap()[node + provider.target - 5] = provider.id;
    text(node + provider.text, 'Provider', 18);
    number(node + provider.extent, 250);
    number(node + provider.extent + 4, 35);
  }
  e.observe_target(node + 2232);
  text(node + 2876, 'Sign out');
  put(node + 2940, 1);
  for (const offset of textProviders) text(node + offset, '');
  e.observe_target(node + 3264);
  put(node + 3996, 1);
  put(owner + 4604, 1);
  const documents = new Map();
  const documentFor = lines => {
    const key = JSON.stringify(lines);
    if (!documents.has(key)) {
      const document = alloc(16);
      for (const value of lines) {
        const atom = alloc(48), span = alloc(8), single = alloc(16);
        text(atom, value);
        put(span, atom);
        put(span + 4, 1);
        e.observe_document(single, span);
        e.observe_line(document + 4, get(single + 12));
      }
      documents.set(key, document);
    }
    return documents.get(key);
  };
  const context = alloc(240), constraints = alloc(64), paths = new Map();
  const targets = [...providerNodes.map(item => node + item.target),
    node + 2232, node + 3264];
  const previousLabels = providerNodes.map(() => 'Provider');
  const draw = ({
    limits = [640, 608, 640, 608], transform = [1, 0, 0, 1, 0, 0],
    clip = [-10000, -10000, 20000, 20000], origin = [0, 0],
    layoutProgress = 1, visualProgress = 1, available = true,
    buttonWidth = 250, profile = true, links = [false, false, false],
    mode = 0, revealed = false, eventGeneration = 0, pinReleased = false,
    providerLabels = ['Add a Passkey', 'Sign in with Discord', 'Sign in with Apple'],
    nickname = 'Test', handle = 'account', pin = '123456',
    hovered = -1, pressed = -1, activeTouches = 0,
    alignment = 1, outerAlignment = 1, preserveReveal = false,
    linkInfo = ['Link your accounts'],
  } = {}) => {
    heap()[owner + 4672] = 0;
    heap()[node + 4584] = 0;
    heap()[node + 3048] = 0;
    heap()[5662544] = Number(profile);
    if (!preserveReveal) heap()[4656689] = Number(revealed);
    heap()[5402655] = Number(available);
    heap()[5650720] = mode;
    put(node + 3996, alignment);
    put(owner + 4604, outerAlignment);
    links.forEach((value, index) =>
      heap()[5662360 + providerNodes[index].id] = Number(value));
    assign(5650736, handle);
    assign(5650748, pin);
    assign(5650760, nickname);
    number(4655596, buttonWidth);
    number(node + 732, layoutProgress);
    number(node + 736, visualProgress);
    const document = documentFor(linkInfo);
    heap().set(heap().slice(document, document + 16), node + 2196);
    heap()[node + 2196] = 1;
    for (const [index, provider] of providerNodes.entries()) {
      if (previousLabels[index] !== providerLabels[index]) {
        heap()[node + provider.text + 4] = 0;
        heap()[node + provider.text + 16] = 0;
        previousLabels[index] = providerLabels[index];
      }
      assign(node + provider.text + 20, providerLabels[index]);
    }
    put(5438104, 7);
    put(5438124, 0);
    for (const [index, target] of targets.entries()) {
      put(target + 448, eventGeneration);
      heap()[target + 440] = Number(index === 4 && pinReleased);
      heap()[target + 438] = Number(index === pressed);
      heap()[target + 442] = Number(index === hovered);
      put(target + 456, index === pressed ? activeTouches : 0);
      put(target + 512, 0);
    }
    initializeContext(context, 77);
    transform.forEach((value, index) => number(context + index * 4, value));
    limits.forEach((value, index) => number(constraints + index * 4, value));
    view().setFloat64(constraints + 16, 16, true);
    put(constraints + 24, context);
    [...clip, ...origin].forEach((value, index) =>
      number(constraints + 28 + index * 4, value));
    const before = measurements.length;
    put(4648944, 0);
    e.observe_draw(owner, constraints);
    const raw = Buffer.from(heap().slice(get(4648952), get(4648952) + get(4648944)));
    const commands = decodeCanvasCommands(raw).map(command => ({
      opcode: command.opcode, operands: command.operands.map(operand => operand.value),
    }));
    return {
      drawCommands: normalizeHomeReadyCommands(commands),
      resources: normalizeSettingsChromeResources(commands, 77, paths),
      imageDraws: accountContentImageDraws(commands),
      registrations: get(5438124), revealedAfter: Boolean(heap()[4656689]),
      registrationOrder: Array.from({ length: get(5438124) }, (_, index) => {
        const target = get(get(5438132) + index * 4);
        assert(targets.includes(target));
        return targets.indexOf(target) + 1;
      }),
      commandsSha256: sha256(raw), commands, measurements: measurements.slice(before),
      measured: Array.from({ length: 6 }, (_, index) =>
        view().getFloat32(owner + 4608 + index * 4, true)),
      content: Array.from({ length: 14 }, (_, index) =>
        Array.from({ length: 10 }, (__, component) =>
          view().getFloat32(node + 4024 + index * 40 + component * 4, true))),
      transformAfter: Array.from({ length: 6 }, (_, index) =>
        view().getFloat32(context + index * 4, true)),
    };
  };
  return { draw, transformation: patched.transformation };
}
