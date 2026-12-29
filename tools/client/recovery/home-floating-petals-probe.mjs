import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports, sections } from './original-runner.mjs';
import { Reader } from './wasm-inventory.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));

function leb(value) {
  const output = [];
  do {
    const byte = value % 128;
    value = Math.floor(value / 128);
    output.push(byte | (value ? 128 : 0));
  } while (value);
  return Buffer.from(output);
}

function appendPetalSlice(wasm) {
  const inventory = sections(wasm);
  const functions = inventory.find(item => item.id === 3);
  const code = inventory.find(item => item.id === 10);
  const functionReader = new Reader(wasm, functions.payload, functions.end);
  const count = functionReader.unsigned(), entries = functionReader.offset;
  const reader = new Reader(wasm, code.payload, code.end);
  assert.equal(reader.unsigned(), count);
  const bodiesBegin = reader.offset, bodyHashes = [];
  let locals;
  for (let index = 0; index < count; ++index) {
    const length = reader.unsigned(), start = reader.offset;
    const body = reader.take(length);
    bodyHashes.push(sha256(body));
    if (index + 362 === 2238) {
      assert.equal(start, 2112269);
      assert.equal(start + length, 2187688);
      const bodyReader = new Reader(wasm, start, start + length);
      assert.deepEqual(bodyReader.vector(item => [item.unsigned(), item.byte()]),
        [[78, 0x7f], [25, 0x7d], [7, 0x7c], [3, 0x7e]]);
      locals = wasm.subarray(start, bodyReader.offset);
    }
  }
  reader.done();
  const ranges = [
    { begin: 0x203b16, end: 0x203b20, role: 'original stack prologue' },
    { begin: 0x203f5b, end: 0x204a9e, role: 'petal generation, sort, update, removal and drawing' },
    { begin: 0x21619f, end: 0x2161a8, role: 'original stack epilogue and return' },
  ];
  const body = Buffer.concat([locals, ...ranges.map(item =>
    wasm.subarray(item.begin, item.end))]);
  const samplingRanges = [
    { begin: 0x204144, end: 0x204263, role: 'original two shared-engine draws' },
    { begin: 0x20427f, end: 0x2042af, role: 'original weighted threshold arithmetic' },
  ];
  const samplingBody = Buffer.concat([
    locals, wasm.subarray(ranges[0].begin, ranges[0].end),
    Buffer.from([0x20, 0x00, 0x2b, 0x03, 0x00, 0x21, 0x6b]),
    ...samplingRanges.map(item => wasm.subarray(item.begin, item.end)),
    Buffer.from([0x20, 0x00, 0x20, 0x6c, 0x39, 0x03, 0x08]),
    wasm.subarray(ranges[2].begin, ranges[2].end),
  ]);
  const replacement = new Map([
    [3, Buffer.concat([leb(count + 2), wasm.subarray(entries, functions.end), leb(21), leb(21)])],
    [10, Buffer.concat([leb(count + 2), wasm.subarray(bodiesBegin, code.end),
      leb(body.length), body, leb(samplingBody.length), samplingBody])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(item => {
    const payload = replacement.get(item.id);
    return payload ? Buffer.concat([Buffer.from([item.id]), leb(payload.length), payload])
      : wasm.subarray(item.start, item.end);
  })]);
  const patched = addFunctionExports(appended, {
    observe_homePetals: count + 362,
    observe_homePetalThreshold: count + 363,
    observe_petalDefinitions: 429,
    observe_clearHomePetals: 3922,
  });
  const after = sections(patched.bytes);
  const nextCode = after.find(item => item.id === 10);
  const verification = new Reader(patched.bytes, nextCode.payload, nextCode.end);
  assert.equal(verification.unsigned(), count + 2);
  for (const expected of bodyHashes) {
    assert.equal(sha256(verification.take(verification.unsigned())), expected);
  }
  const preservedSections = inventory.filter(item => ![3, 7, 10].includes(item.id))
    .map(item => {
      const next = after.find(candidate => candidate.id === item.id);
      const digest = sha256(wasm.subarray(item.start, item.end));
      assert.equal(sha256(patched.bytes.subarray(next.start, next.end)), digest);
      return { section: item.id, sha256: digest };
    });
  return { bytes: patched.bytes, transformation: {
    kind: 'append-unchanged-home-petal-slice-and-observation-exports',
    originalFunctionBodiesUnchanged: true,
    originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(bodyHashes.join('\n'))),
    sourceFunction: 2238,
    ranges: ranges.map(item => ({ ...item,
      instructionsSha256: sha256(wasm.subarray(item.begin, item.end)) })),
    samplingRanges: samplingRanges.map(item => ({ ...item,
      instructionsSha256: sha256(wasm.subarray(item.begin, item.end)) })),
    samplingAdapter: 'typed total input and output value around unchanged original draw and mapping instructions',
    instrumentedSha256: sha256(patched.bytes),
    preservedSections,
    exports: patched.transformation.exports,
  } };
}

export async function openHomeFloatingPetalsOriginal() {
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = appendPetalSlice(wasm);
  const module = await WebAssembly.compile(patched.bytes);
  let exports;
  const imports = {}, calls = [];
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      calls.push({ name: `${entry.module}.${entry.name}`, args });
      if (entry.module === 'a' && entry.name === 'Ka') {
        new Uint8Array(exports.Nf.buffer).copyWithin(args[0], args[1], args[1] + args[2]);
        return args[0];
      }
      if (entry.module === 'a' && entry.name === 'a' && args[0] === 4614591) return 0;
      throw new Error(`Undeclared home petal import ${entry.module}.${entry.name}(${args})`);
    };
  }
  ({ exports } = await WebAssembly.instantiate(module, imports));
  const view = () => new DataView(exports.Nf.buffer);
  const put = (at, value) => view().setUint32(at, value, true);
  const float = (at, value) => view().setFloat32(at, value, true);
  const byte = (at, value) => view().setUint8(at, value);
  const get = at => view().getUint32(at, true);
  const allocate = size => {
    const at = exports.Qf(size);
    assert(at > 0 && at + size <= exports.Nf.buffer.byteLength);
    new Uint8Array(exports.Nf.buffer).fill(0, at, at + size);
    return at;
  };
  const context = allocate(240);
  exports.observe_petalDefinitions();
  const definitions = Array.from({ length: 119 }, (_, type) => ({
    type, excluded: Boolean(view().getUint8(5716260 + type * 40)),
    constructorSlot: get(5716288 + type * 40),
  }));
  const setInventory = ({ inventory = [], profilePresent = false } = {}) => {
    byte(5662544, Number(profilePresent));
    new Uint8Array(exports.Nf.buffer).fill(0, 5650824, 5650824 + 1190 * 4);
    for (const { type, rarity, count } of inventory) {
      assert(type >= 0 && type < 119 && rarity >= 0 && rarity < 10);
      put(5650824 + (type * 10 + rarity) * 4, count);
    }
  };
  const reset = ({ seed = 1, inventory = [], profilePresent = false } = {}) => {
    exports.observe_clearHomePetals(0);
    float(5460036, 0);
    byte(5460032, 1);
    byte(5662552, 1);
    byte(5662553, 1);
    setInventory({ inventory, profilePresent });
    byte(5221888, 1);
    put(5221884, seed);
    byte(6236056, 1);
    byte(4648928, 1);
    view().setFloat64(4648920, 1000, true);
  };
  const frame = ({ now = 1000, delta = 0, width = 1280, height = 720,
    transform = [1, 0, 0, 1, 0, 0], inventoryUpdate } = {}) => {
    if (inventoryUpdate) setInventory(inventoryUpdate);
    new Uint8Array(exports.Nf.buffer).fill(0, context, context + 240);
    transform.forEach((value, index) => float(context + index * 4, value));
    for (const offset of [104, 116]) float(context + offset, 1);
    byte(context + 48, 1);
    view().setFloat64(context + 168, 1, true);
    put(context + 228, 77);
    view().setFloat64(6236048, now, true);
    put(4648944, 0);
    const beforeCalls = calls.length;
    exports.observe_homePetals(context, delta, width, height);
    const count = view().getUint8(5459068);
    const petals = Array.from({ length: count }, (_, index) => {
      const at = 5459072 + index * 24;
      const renderer = get(at + 20);
      return {
        descriptor: view().getUint16(renderer + 4, true),
        fields: Array.from({ length: 5 }, (_, field) => get(at + field * 4)),
      };
    });
    const raw = Buffer.from(new Uint8Array(exports.Nf.buffer, get(4648952), get(4648944)));
    const commands = decodeCanvasCommands(raw).map(command => ({
      opcode: command.opcode, operands: command.operands.map(item => item.value),
    }));
    return { input: { now, delta, width, height, transform, inventoryUpdate },
      timerBits: get(5460036), randomState: get(5221884), petals, commands,
      commandsSha256: sha256(raw),
      calls: calls.slice(beforeCalls) };
  };
  const threshold = ({ seed, total }) => {
    put(5221884, seed);
    byte(5221888, 1);
    view().setFloat64(context, total, true);
    exports.observe_homePetalThreshold(context, 0, 0, 0);
    return { bits: view().getBigUint64(context + 8, true).toString(),
      randomState: get(5221884) };
  };
  return { reset, frame, threshold, definitions, transformation: patched.transformation };
}

export async function probeHomeFloatingPetals() {
  const runtime = await openHomeFloatingPetalsOriginal();
  const scenarios = [];
  for (const seed of [1, 42, 123456, 2147483646]) {
    runtime.reset({ seed });
    const frames = [];
    let now = 1000;
    for (const delta of [0, 16, 484, 0, 1, 999, 16, 3000, 16, 10000, 16, 100000]) {
      now += delta;
      frames.push(runtime.frame({ now, delta }));
    }
    scenarios.push({ seed, frames });
  }
  return { schema: 'client.home-floating-petals-original/1',
    build: BUILD, originalSha256: ORIGINAL_SHA,
    transformation: runtime.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    definitions: runtime.definitions, scenarios,
    limitations: [
      'The original function slice is invoked outside natural homepage startup.',
      'Time, random engine state, account inventory and transform are controlled inputs.',
      'The original functions and data remain unchanged; the appended observer copies three declared instruction ranges.',
      'No complete homepage, real-browser pixels or server authorization acceptance is established.',
    ] };
}

if (process.argv[1] &&
    path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const result = await probeHomeFloatingPetals();
  const output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(result, null, 2)}\n`, { flag: 'wx' });
  console.log(JSON.stringify({ output, excludedTypes: result.definitions.filter(item =>
    item.excluded).map(item => item.type), scenarios: result.scenarios.length }));
}
