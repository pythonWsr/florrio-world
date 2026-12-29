#!/usr/bin/env node

import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports } from './original-runner.mjs';
import { extractHomeIconResources } from './import-home-icons.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const wasmSha256 = '049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42';
const jsSha256 = 'bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef';
const hash = bytes => createHash('sha256').update(bytes).digest('hex');

// Original-only evidence fixtures. These locations never enter candidate code.
const original = {
  commandSize: 4648944,
  commandData: 4648952,
  cacheEntryBytes: 240,
  surface: 228,
  density: 232,
  grayscale: 236,
  lastUsed: 208,
};

export async function openVectorIconOriginal(extraExports = {}) {
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  const js = await fs.readFile(path.join(root, 'reference/52618cae/client.js'));
  assert.equal(hash(wasm), wasmSha256);
  assert.equal(hash(js), jsSha256);
  const patched = addFunctionExports(wasm, {
    observe_svg_path: 410,
    observe_materialize_path: 382,
    observe_fill_path: 385,
    observe_vector_icon_cache: 787,
    ...extraExports,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const imports = {}, hostCalls = [];
  let exports, clock = 100;
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      hostCalls.push({ module: entry.module, name: entry.name, args });
      if (entry.module === 'a' && entry.name === 'Ka') {
        const [destination, source, length] = args;
        const bytes = new Uint8Array(exports.Nf.buffer);
        assert(destination + length <= bytes.length && source + length <= bytes.length);
        bytes.copyWithin(destination, source, source + length);
        return 0;
      }
      if (entry.module === 'a' && entry.name === 'a') {
        const [selector] = args;
        if (selector === 4614591) return 0;
        if (selector === 4614215) return 1;
      }
      if (entry.module === 'a' && entry.name === 'c' && args[0] === 4614279) {
        return clock++;
      }
      throw new Error(`Undeclared vector-icon import ${entry.module}.${entry.name}(${args})`);
    };
  }
  exports = (await WebAssembly.instantiate(module, imports)).exports;
  const bytes = new Uint8Array(exports.Nf.buffer);
  const view = new DataView(bytes.buffer);
  const allocate = size => {
    const pointer = exports.Qf(Math.max(size, 16));
    assert(pointer > 0 && pointer + size <= bytes.length);
    bytes.fill(0, pointer, pointer + size);
    return pointer;
  };
  const put32 = (at, value) => view.setUint32(at, value >>> 0, true);
  const putFloat = (at, value) => view.setFloat32(at, value, true);
  const commands = () => {
    const size = view.getUint32(original.commandSize, true);
    const pointer = view.getUint32(original.commandData, true);
    return Buffer.from(bytes.slice(pointer, pointer + size));
  };
  const clearCommands = () => put32(original.commandSize, 0);

  const parsePath = text => {
    const encoded = Buffer.from(`${text}\0`, 'ascii');
    const source = allocate(encoded.length);
    bytes.set(encoded, source);
    const nativePath = allocate(512);
    exports.observe_svg_path(nativePath, source);
    clearCommands();
    const handlePointer = exports.observe_materialize_path(nativePath);
    const handle = view.getUint32(handlePointer, true);
    const decoded = decodePathCommands(commands(), handle);
    clearCommands();
    exports.observe_fill_path(0, handle, bytes[nativePath + 388] === 0 ? 1 : 0);
    const fill = commands();
    assert.equal(fill.length, 10);
    assert.equal(fill[0], 10);
    assert.equal(fill.readUInt32LE(1), 0);
    assert.equal(fill.readUInt32LE(5), handle);
    return {
      pointer: nativePath, handle, commands: decoded,
      fillRule: fill[9] & 1 ? 'nonzero' : 'even_odd',
    };
  };

  const cacheCase = ({ densities, requested, grayscale = false,
    entryGrayscale = [], invalid = [] }) => {
    clearCommands();
    const cache = allocate(32);
    const entries = allocate(original.cacheEntryBytes * densities.length);
    put32(cache, densities.length);
    put32(cache + 4, densities.length);
    put32(cache + 8, entries);
    putFloat(cache + 20, 512);
    putFloat(cache + 24, 512);
    densities.forEach((density, index) => {
      const entry = entries + index * original.cacheEntryBytes;
      put32(entry + original.surface, invalid.includes(index) ? -1 : index + 20);
      putFloat(entry + original.density, density);
      bytes[entry + original.grayscale] = entryGrayscale[index] ? 1 : 0;
    });
    const context = allocate(240);
    putFloat(context, requested);
    putFloat(context + 12, requested);
    putFloat(context + 104, 1);
    putFloat(context + 116, 1);
    put32(context + original.surface, 0);
    bytes[context + 192] = grayscale ? 1 : 0;
    exports.observe_vector_icon_cache(cache, context, 0);
    const compactedLength = view.getUint32(cache, true);
    const compacted = view.getUint32(cache + 8, true);
    let chosen = null;
    const remaining = [];
    for (let index = 0; index < compactedLength; ++index) {
      const entry = compacted + index * original.cacheEntryBytes;
      const surface = view.getUint32(entry + original.surface, true);
      remaining.push(surface);
      if (view.getFloat64(entry + original.lastUsed, true)) chosen = surface;
    }
    assert(chosen !== null, 'Fixture must select an existing original cache entry');
    return { densities, requested, grayscale, entryGrayscale, invalid,
      chosen: chosen - 20, remaining: remaining.map(surface => surface - 20) };
  };
  const floatBits = value => {
    const encoded = Buffer.alloc(4);
    encoded.writeFloatLE(value);
    return encoded.readUInt32LE();
  };
  let rasterPath;
  const rasterCase = ({ local, densityParent = [1, 0, 0, 1, 0, 0],
    compose = false }) => {
    rasterPath ??= parsePath('M0 0L512 512Z');
    clearCommands();
    const cache = allocate(32);
    const context = allocate(240);
    const drawing = allocate(8);
    const color = allocate(3);
    bytes.fill(255, color, color + 3);
    put32(drawing, color);
    put32(drawing + 4, rasterPath.pointer);
    local.forEach((value, index) => putFloat(context + index * 4, value));
    densityParent.forEach((value, index) => putFloat(context + 80 + index * 4, value));
    putFloat(context + 104, 1);
    putFloat(context + 116, 1);
    bytes[context + 144] = compose ? 1 : 0;
    put32(context + original.surface, 0);
    exports.observe_vector_icon_cache(cache, context, drawing);
    const count = view.getUint32(cache, true);
    assert(count <= 1);
    const entry = view.getUint32(cache + 8, true);
    const raster = count ? {
      cachedDensityBits: view.getUint32(entry + original.density, true),
      width: view.getUint32(entry + 220, true),
      height: view.getUint32(entry + 224, true),
    } : null;
    // Exercise the original invalidation path to detach the created surface.
    bytes[cache + 28] = 1;
    bytes[context + 144] = 0;
    bytes.fill(0, context, context + 24);
    exports.observe_vector_icon_cache(cache, context, 0);
    assert.equal(view.getUint32(cache, true), 0);
    return { localBits: local.map(floatBits),
      densityParentBits: densityParent.map(floatBits), compose, raster };
  };
  return { exports, parsePath, cacheCase, rasterCase, commands, hostCalls,
    transformation: patched.transformation };
}

export function decodePathCommands(bytes, handle) {
  const counts = new Map([[63, ['move', 2]], [64, ['line', 2]],
    [68, ['quadratic', 4]], [69, ['cubic', 6]], [70, ['close', 0]]]);
  const commands = [];
  let created = false;
  for (let at = 0; at < bytes.length;) {
    const opcode = bytes[at++];
    assert(at + 4 <= bytes.length);
    assert.equal(bytes.readUInt32LE(at), handle);
    at += 4;
    if (opcode === 61) {
      assert(!created);
      created = true;
      continue;
    }
    assert(created, 'Path command precedes original path allocation');
    const [verb, count] = counts.get(opcode) ?? [];
    assert(verb, `Unexpected original path opcode ${opcode}`);
    assert(at + count * 4 <= bytes.length);
    const bits = [];
    for (let index = 0; index < count; ++index, at += 4) {
      bits.push(bytes.readUInt32LE(at));
    }
    commands.push({ verb, bits });
  }
  assert(created && commands.length > 0);
  return commands;
}

export async function normalizedHomeIconPaths() {
  const runtime = await openVectorIconOriginal();
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  const paths = extractHomeIconResources(wasm).map(resource => {
    const parsed = runtime.parsePath(resource.text);
    return { name: resource.name, resourceSha256: resource.sha256,
      fillRule: parsed.fillRule, commands: parsed.commands };
  });
  return { paths, transformation: runtime.transformation,
    hostCalls: runtime.hostCalls };
}

export async function probeVectorIconCache() {
  const runtime = await openVectorIconOriginal();
  const cases = [
    { densities: [0.9, 1.4, 1.05, 1, 1.09], requested: 1 },
    { densities: [1.2, 1.4, 1.3], requested: 1 },
    { densities: [0.9, 0.99, 0.95], requested: 1 },
    { densities: [1.1, 1], requested: 1 },
    { densities: [1, 1], requested: 1 },
    { densities: [1, 1.05], requested: 1, grayscale: true,
      entryGrayscale: [false, true] },
    { densities: [1, 1.05, 1.09], requested: 1, invalid: [0] },
  ].map(value => runtime.cacheCase(value));
  assert.deepEqual(cases.map(value => value.chosen), [4, 1, 1, 1, 0, 1, 2]);
  const rasterCases = [
    { local: [1, 0, 0, 1, 0, 0] },
    { local: [-2, 3, -4, 1, Infinity, NaN] },
    { local: [2, 3, 4, 5, 30, 40], densityParent: [6, 7, 8, 9, 100, 200],
      compose: true },
    { local: [1, 0, 0, 1, 0, 0], densityParent: [1, 0, 0, 1, Infinity, 0],
      compose: true },
    { local: [0.5 / 512, 0, 0, 0, 0, 0] },
    { local: [0.0009765624417923391, 0, 0, 0, 0, 0] },
    { local: [Infinity, 0, 0, 1, 0, 0] },
  ].map(value => runtime.rasterCase(value));
  assert.equal(rasterCases[0].raster.cachedDensityBits, 0x3f8ccccd);
  assert.equal(rasterCases[0].raster.width, 564);
  assert.equal(rasterCases[2].raster.cachedDensityBits, 0x42a0999a);
  assert.equal(rasterCases[2].raster.width, 41114);
  assert.equal(rasterCases[4].raster.width, 1);
  assert.equal(rasterCases[5].raster, null);
  assert.equal(rasterCases[6].raster.width, 1);
  return { schema: 'client.vector-icon-cache-probe/1',
    originalSha256: wasmSha256, jsSha256, cases, rasterCases,
    hostCalls: runtime.hostCalls, transformation: runtime.transformation,
    semanticAcceptance: false,
    scope: 'Original existing-entry selection and fresh-raster metadata fixtures only; no frozen homepage or shared LRU acceptance.' };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 ||
    (args.length === 2 && args[0] === '--out' && args[1]),
  'Usage: node tools/client/recovery/vector-icon-cache-probe.mjs [--out report.json]');
  const text = `${JSON.stringify(await probeVectorIconCache(), null, 2)}\n`;
  if (args.length) {
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, text);
    console.log(output);
  } else {
    console.log(text.trimEnd());
  }
}
