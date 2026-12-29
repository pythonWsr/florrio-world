import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { sections } from './original-runner.mjs';
import { Reader } from './wasm-inventory.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));

// Frozen-build coordinates are analysis inputs, never candidate object layout.
const rows = [
  { name: 'login', stage: -1, timing: 0, start: 0x21041a, end: 0x2106d2,
    initialized: 5456592, layout: 5456596, visual: 5456600, clock: 5456608 },
  { name: 'connecting', stage: 1, timing: 0, start: 0x2106d2, end: 0x21098a,
    initialized: 5456668, layout: 5456672, visual: 5456676, clock: 5456680 },
  { name: 'logging-in', stage: 2, timing: 0, start: 0x21098a, end: 0x210c42,
    initialized: 5456740, layout: 5456744, visual: 5456748, clock: 5456752 },
  { name: 'loading', stage: 5, timing: 0, start: 0x210c42, end: 0x210efa,
    initialized: 5456812, layout: 5456816, visual: 5456820, clock: 5456824 },
  { name: 'nickname', stage: 3, timing: 1, start: 0x210f0f, end: 0x2111c7,
    initialized: 5456836, layout: 5456840, visual: 5456844, clock: 5456848 },
  { name: 'passkey-required', stage: 6, timing: 1, start: 0x2111dc, end: 0x211494,
    initialized: 5456860, layout: 5456864, visual: 5456868, clock: 5456872 },
  { name: 'ready', stage: 0, timing: 1, start: 0x2114ae, end: 0x211761,
    initialized: 5456884, layout: 5456888, visual: 5456892, clock: 5456896 },
  { name: 'passkey-capability', timing: 0, function: 3610 },
];

function leb(value) {
  const output = [];
  do {
    const next = value % 128;
    value = Math.floor(value / 128);
    output.push(next | (value ? 128 : 0));
  } while (value);
  return Buffer.from(output);
}

function appendObservers(bytes) {
  const inventory = sections(bytes);
  const byId = id => {
    const section = inventory.find(item => item.id === id);
    assert(section, `Missing section ${id}`);
    return section;
  };
  const functions = byId(3), code = byId(10), exports = byId(7);
  const functionReader = new Reader(bytes, functions.payload, functions.end);
  const functionCount = functionReader.unsigned();
  const functionEntries = functionReader.offset;
  const codeReader = new Reader(bytes, code.payload, code.end);
  assert.equal(codeReader.unsigned(), functionCount);
  const originalBodies = codeReader.offset;
  let locals;
  const bodyIdentity = [];
  for (let index = 0; index < functionCount; ++index) {
    const length = codeReader.unsigned(), start = codeReader.offset;
    codeReader.take(length);
    bodyIdentity.push(sha256(bytes.subarray(start, start + length)));
    if (index + 362 === 2238) {
      assert.equal(start, 2112269);
      assert.equal(start + length, 2187688);
      const reader = new Reader(bytes, start, start + length);
      assert.deepEqual(reader.vector(item => [item.unsigned(), item.byte()]),
        [[78, 0x7f], [25, 0x7d], [7, 0x7c], [3, 0x7e]]);
      locals = bytes.subarray(start, reader.offset);
      assert.equal(reader.offset, 2112278);
    }
  }
  codeReader.done();
  assert(locals);
  const copied = rows.filter(item => item.start !== undefined).map((item, index) => {
    const instructions = bytes.subarray(item.start, item.end);
    assert.equal(instructions.subarray(0, 3).toString('hex'), '109905');
    const body = Buffer.concat([locals, instructions, Buffer.from([0x0b])]);
    return { ...item, function: 362 + functionCount + index,
      instructionSha256: sha256(instructions), bodySha256: sha256(body),
      encodedBody: Buffer.concat([leb(body.length), body]) };
  });
  const observed = [...copied, rows.at(-1)];
  const exportReader = new Reader(bytes, exports.payload, exports.end);
  const exportCount = exportReader.unsigned(), exportEntries = exportReader.offset;
  const additions = observed.map(item => {
    const name = Buffer.from(`observe_${item.name}`);
    return Buffer.concat([leb(name.length), name, Buffer.from([0]), leb(item.function)]);
  });
  const replacements = new Map([
    [3, Buffer.concat([leb(functionCount + copied.length),
      bytes.subarray(functionEntries, functions.end), ...copied.map(() => leb(21))])],
    [7, Buffer.concat([leb(exportCount + additions.length),
      bytes.subarray(exportEntries, exports.end), ...additions])],
    [10, Buffer.concat([leb(functionCount + copied.length),
      bytes.subarray(originalBodies, code.end), ...copied.map(item => item.encodedBody)])],
  ]);
  const patched = Buffer.concat([bytes.subarray(0, 8), ...inventory.map(section => {
    const payload = replacements.get(section.id);
    return payload ? Buffer.concat([Buffer.from([section.id]), leb(payload.length), payload])
      : bytes.subarray(section.start, section.end);
  })]);
  const patchedInventory = sections(patched);
  const preservedSections = inventory.filter(item => !replacements.has(item.id)).map(section => {
    const after = patchedInventory.find(item => item.id === section.id);
    assert(after);
    const digest = sha256(bytes.subarray(section.start, section.end));
    assert.equal(sha256(patched.subarray(after.start, after.end)), digest);
    return { section: section.id, sha256: digest };
  });
  const patchedCode = patchedInventory.find(item => item.id === 10);
  const reader = new Reader(patched, patchedCode.payload, patchedCode.end);
  assert.equal(reader.unsigned(), functionCount + copied.length);
  for (const expected of bodyIdentity) {
    assert.equal(sha256(reader.take(reader.unsigned())), expected);
  }
  return { bytes: patched, observed, transformation: {
    kind: 'append-unchanged-instruction-slices-and-test-exports',
    originalFunctionBodiesUnchanged: true,
    originalBodyCount: bodyIdentity.length,
    originalBodyIdentitiesSha256: sha256(Buffer.from(bodyIdentity.join('\n'))),
    instrumentedSha256: sha256(patched),
    preservedSections,
    slices: copied.map(({ name, start, end, function: index,
      instructionSha256, bodySha256 }) => ({
      name, start, end, function: index, instructionSha256, bodySha256,
    })),
    capabilityFunctionUnchanged: 3610,
  } };
}

function doubleBits(value) {
  const bytes = Buffer.alloc(8);
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString(16).padStart(16, '0');
}

function floatBits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE().toString(16).padStart(8, '0');
}

export function rowTransitionCases() {
  const cases = [];
  const progress = [
    '80000000', '00000000', '00000001',
    '38d1b716', '38d1b717', '38d1b718',
    floatBits(0.25), floatBits(0.5),
    '3f7ff971', '3f7ff972', '3f7ff973',
    floatBits(1), floatBits(-1), floatBits(2),
    '7f800000', 'ff800000', '7fc01234',
  ];
  const deltas = [
    -Infinity, -16, -0, 0, Number.MIN_VALUE, 2 ** -149,
    0.000001, 1, 16, 16.000000953674316, 16.000001907348633,
    1000, 2 ** 128, Infinity, NaN,
  ];
  for (const row of rows) {
    const add = (name, initialized, visible, layoutBits, visualBits, deltaMs) =>
      cases.push({ name: `${row.name}-${name}`, row: row.name, timing: row.timing,
        initialized, visible, layoutBits, visualBits, deltaBits: doubleBits(deltaMs) });
    for (const visible of [false, true]) {
      for (const delta of deltas) {
        add(`initial-${Number(visible)}-${String(delta)}`, false, visible,
          '7fc01234', 'ff800000', delta);
      }
      for (const layout of progress) for (const visual of ['00000000', '3f000000', '3f800000']) {
        for (const [index, delta] of deltas.entries()) {
          add(`layout-${layout}-${visual}-${Number(visible)}-${index}`, true, visible,
            layout, visual, delta);
        }
      }
      for (const visual of progress) for (const layout of ['00000000', '3f000000', '3f800000']) {
        for (const [index, delta] of deltas.entries()) {
          add(`visual-${layout}-${visual}-${Number(visible)}-${index}`, true, visible,
            layout, visual, delta);
        }
      }
    }
  }
  return cases;
}

export function rowTransitionInputLine(item) {
  return [item.timing, Number(item.initialized), Number(item.visible),
    item.layoutBits, item.visualBits, item.deltaBits].join(' ');
}

export function normalizeRowTransitionBits(bits) {
  const value = Number.parseInt(bits, 16) >>> 0;
  return (value & 0x7f800000) === 0x7f800000 && (value & 0x007fffff)
    ? 'nan' : bits;
}

export async function probeRowTransition() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = appendObservers(wasm);
  const module = await WebAssembly.compile(patched.bytes);
  const imports = {}, hostCalls = [];
  for (const item of WebAssembly.Module.imports(module)) {
    assert.equal(item.kind, 'function');
    imports[item.module] ??= {};
    imports[item.module][item.name] = (...args) => {
      hostCalls.push({ name: `${item.module}.${item.name}`, args: args.map(String) });
      throw new Error(`Undeclared row-transition import ${item.module}.${item.name}`);
    };
  }
  const exports = (await WebAssembly.instantiate(module, imports)).exports;
  const heap = new Uint8Array(exports.Nf.buffer), view = new DataView(heap.buffer);
  const put32 = (at, value) => view.setUint32(at, value, true);
  const allocate = size => {
    const pointer = exports.Qf(size);
    assert(pointer > 0 && pointer + size <= heap.length);
    heap.fill(0, pointer, pointer + size);
    return pointer;
  };
  const entries = allocate(4), firstView = allocate(168), capability = allocate(3217);
  const owner = 5440336;
  heap[5650640] = 1;
  heap[5662552] = 1;
  heap[5662553] = 1;
  heap[5402656] = 1;
  heap[4648928] = 1;
  heap[6236056] = 1;
  put32(584, 0);
  put32(592, 0);
  put32(owner + 592, entries);
  put32(entries, firstView);

  const selectStage = stage => {
    heap[5650632] = 0;
    heap[4655652] = 0;
    heap[5650720] = 0;
    heap[4655592] = stage === -1 ? 0 : 1;
    heap[5440332] = 1;
    put32(owner + 584, stage === 1 ? 0 : 1);
    heap[firstView + 164] = stage === 5 ? 2 : 4;
    heap[5662554] = stage === 2 ? 0 : 1;
    heap[5662544] = 1;
    put32(5650764, 1);
    heap[5650771] = stage === 3 ? 0 : 1;
    heap[5662361] = 0;
    heap[5662362] = 0;
    put32(5662388, stage === 6 ? 50 : stage === 3 ? 11 : 1);
    heap[5402655] = stage === 6 ? 1 : 0;
    heap[4663825] = 0;
    heap[5662363] = 0;
    heap[6263088] = 0;
  };
  const observations = [];
  const observe = item => {
    const row = rows.find(entry => entry.name === item.row);
    const locations = row.function ? {
      initialized: capability + 1464, layout: capability + 1468,
      visual: capability + 1472, clock: capability + 1480,
    } : row;
    selectStage(item.visible ? row.stage : row.stage === 0 ? -1 : 0);
    if (row.function) heap[5402655] = Number(item.visible);
    heap[locations.initialized] = item.initialized ? 0 : 1;
    put32(locations.layout, Number.parseInt(item.layoutBits, 16));
    put32(locations.visual, Number.parseInt(item.visualBits, 16));
    view.setFloat64(locations.clock, 0, true);
    view.setBigUint64(6236048, BigInt(`0x${item.deltaBits}`), true);
    const observer = exports[`observe_${row.name}`];
    if (row.function) observer(capability);
    else observer(0, 0, 0, 0);
    assert.equal(heap[locations.initialized], 0, item.name);
    observations.push({ name: item.name,
      layoutBits: view.getUint32(locations.layout, true).toString(16).padStart(8, '0'),
      visualBits: view.getUint32(locations.visual, true).toString(16).padStart(8, '0'),
      initialized: true });
    return observations.at(-1);
  };
  const cases = rowTransitionCases();
  for (const item of cases) observe(item);
  for (const row of rows) {
    let state = { layoutBits: '00000000', visualBits: '00000000', initialized: false };
    for (let frame = 0; frame < 120; ++frame) {
      const item = { ...state, name: `${row.name}-sequence-${frame}`,
        row: row.name, timing: row.timing,
        visible: frame < 5 || frame >= 9 && frame < 80 || frame >= 100,
        deltaBits: doubleBits([0, 8, 16, 33][frame % 4]) };
      cases.push(item);
      state = observe(item);
    }
  }
  exports.Pf(capability);
  exports.Pf(firstView);
  exports.Pf(entries);
  assert.deepEqual(hostCalls, []);
  return {
    schema: 'client.row-transition-original/1', build: BUILD,
    originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    transformation: patched.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    casesSha256: sha256(Buffer.from(JSON.stringify(cases))),
    cases, observations, hostCalls,
    preconditions: [
      'Identity, account, passkey capability and cached clock initializers have completed.',
      'Seven observers append unchanged complete update blocks from original f2238.',
      'The eighth observer directly exports the unchanged capability updater f3610.',
    ],
    scope: 'Row transition updates only; complete parent rendering, input actions, browser '
      + 'clock lifecycle and authorization are not accepted by this differential probe.',
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  process.stdout.write(`${JSON.stringify(await probeRowTransition(), null, 2)}\n`);
}
