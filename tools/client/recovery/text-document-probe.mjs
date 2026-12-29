#!/usr/bin/env node

import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports } from './original-runner.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const wasmSha256 = '049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42';
const jsSha256 = 'bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef';
const hash = bytes => createHash('sha256').update(bytes).digest('hex');

// Original-only evidence locators. Candidate modules do not use these layouts.
const original = {
  commandSize: 4648944,
  commandData: 4648952,
  cacheMeasurements: 4649505,
  nativeBoundsInitialized: 4649482,
  measurementContextInitialized: 6244104,
  measurementContext: 6243872,
  measurementSurface: 6244100,
};

export async function openTextDocumentOriginal() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(hash(wasm), wasmSha256);
  assert.equal(hash(js), jsSha256);
  const patched = addFunctionExports(wasm, {
    observe_text_atom: 402,
    observe_text_document: 625,
    observe_text_add_line: 488,
    observe_text_append: 683,
    observe_text_line_measure: 562,
    observe_text_document_draw: 612,
    observe_text_font_bounds: 2487,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const imports = {}, hostCalls = [], measurements = [];
  let exports;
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
        return destination;
      }
      if (entry.module === 'a' && entry.name === 'c' && args[0] === 4614462) {
        const view = new DataView(exports.Nf.buffer);
        const descriptor = args[2];
        const fontSize = view.getFloat64(descriptor, true);
        const pointer = view.getUint32(descriptor + 8, true);
        const length = view.getUint32(descriptor + 12, true);
        const text = Buffer.from(new Uint8Array(exports.Nf.buffer, pointer, length))
          .toString('utf8');
        const width = [...text].length * fontSize * 0.5;
        measurements.push({ text, fontSize, width });
        return width;
      }
      throw new Error(`Undeclared text-document import ${entry.module}.${entry.name}(${args})`);
    };
  }
  exports = (await WebAssembly.instantiate(module, imports)).exports;
  const bytes = new Uint8Array(exports.Nf.buffer);
  const view = new DataView(bytes.buffer);
  const get32 = at => view.getUint32(at, true);
  const put32 = (at, value) => view.setUint32(at, value >>> 0, true);
  const putFloat = (at, value) => view.setFloat32(at, value, true);
  const allocate = size => {
    const pointer = exports.Qf(Math.max(size, 16));
    assert(pointer > 0 && pointer + size <= bytes.length);
    bytes.fill(0, pointer, pointer + size);
    return pointer;
  };
  const initializeContext = (pointer, surface) => {
    for (const offset of [0, 12, 24, 36, 104, 116]) putFloat(pointer + offset, 1);
    view.setFloat64(pointer + 168, 1, true);
    put32(pointer + 228, surface);
  };
  bytes[original.cacheMeasurements] = 1;
  bytes[original.nativeBoundsInitialized] = 1;
  bytes[original.measurementContextInitialized] = 1;
  initializeContext(original.measurementContext, 9);
  const nativeString = pointer => {
    const long = bytes[pointer + 11] > 127;
    const count = long ? get32(pointer + 4) : bytes[pointer + 11];
    const data = long ? get32(pointer) : pointer;
    return Buffer.from(bytes.slice(data, data + count)).toString('utf8');
  };
  const snapshot = document => Array.from({ length: get32(document + 4) }, (_, index) => {
    const line = get32(document + 12) + index * 32;
    return {
      minimumHeight: view.getFloat32(line + 24, true),
      vertical: bytes[line + 28], horizontal: bytes[line + 29],
      runs: Array.from({ length: get32(line) }, (_, runIndex) => {
        const run = get32(line + 8) + runIndex * 56;
        assert.equal(bytes[run + 52], 0, 'Probe expects original plain-text variant');
        const atom = run + 4;
        return {
          text: nativeString(atom + 20),
          fontSize: view.getFloat32(atom + 44, true),
          fill: Array.from(bytes.slice(atom + 32, atom + 35)),
          outlineRatio: view.getFloat32(atom + 40, true),
          stroke: Array.from(bytes.slice(atom + 35, atom + 38)),
        };
      }),
    };
  });
  const make = atoms => {
    const atomStorage = allocate(Math.max(atoms.length * 48, 16));
    for (const [index, atom] of atoms.entries()) {
      const text = Buffer.from(atom.text, 'utf8');
      const source = allocate(text.length + 1);
      bytes.set(text, source);
      const fill = allocate(3), stroke = allocate(3);
      bytes.set(atom.fill ?? [255, 255, 255], fill);
      bytes.set(atom.stroke ?? [0, 0, 0], stroke);
      exports.observe_text_atom(atomStorage + index * 48, source, text.length,
        atom.fontSize ?? 18, fill, atom.outlineRatio ?? 0.12, stroke);
    }
    const span = allocate(8), document = allocate(16);
    put32(span, atomStorage); put32(span + 4, atoms.length);
    exports.observe_text_document(document, span);
    return document;
  };
  const makeLines = lines => {
    const document = allocate(16);
    for (const line of lines) {
      const source = make(line.atoms);
      const sourceLine = get32(source + 12);
      if (line.horizontal !== undefined) bytes[sourceLine + 29] = line.horizontal;
      if (line.vertical !== undefined) bytes[sourceLine + 28] = line.vertical;
      if (line.minimumHeight !== undefined) {
        putFloat(sourceLine + 24, line.minimumHeight);
      }
      exports.observe_text_add_line(document + 4, sourceLine);
    }
    return document;
  };
  const measure = (document, index = 0) => {
    const result = allocate(8);
    exports.observe_text_line_measure(result, document, index);
    return { width: view.getFloat32(result, true), height: view.getFloat32(result + 4, true) };
  };
  const measureDocument = document => {
    let width = 0, height = 0;
    for (let index = 0; index < get32(document + 4); ++index) {
      const line = measure(document, index);
      if (width < line.width) width = line.width;
      height = Math.fround(line.height + height);
    }
    return { width, height };
  };
  const fontBounds = document => {
    const lines = get32(document + 12);
    return Array.from({ length: get32(document + 4) }, (_, index) => {
      const line = lines + index * 32;
      return Array.from({ length: get32(line) }, (_, runIndex) => {
        const run = get32(line + 8) + runIndex * 56 + 4;
        const result = allocate(8);
        exports.observe_text_font_bounds(result, run);
        return [view.getFloat32(result, true), view.getFloat32(result + 4, true)];
      });
    });
  };
  const draw = (document, { x = 10, y = 20, horizontal, vertical, minimumHeight,
    transform = [1, 0, 0, 1, 0, 0] } = {}) => {
    for (let index = 0; index < get32(document + 4); ++index) {
      const line = get32(document + 12) + index * 32;
      if (horizontal !== undefined) bytes[line + 29] = horizontal;
      if (vertical !== undefined) bytes[line + 28] = vertical;
      if (minimumHeight !== undefined) {
        putFloat(line + 24, minimumHeight);
        bytes[line + 20] = 0;
      }
    }
    const context = allocate(240);
    initializeContext(context, 77);
    transform.forEach((value, index) => putFloat(context + index * 4, value));
    put32(original.commandSize, 0);
    exports.observe_text_document_draw(document, context, x, y);
    const raw = Buffer.from(bytes.slice(get32(original.commandData),
      get32(original.commandData) + get32(original.commandSize)));
    const commands = decodeCanvasCommands(raw).map(command => ({
      opcode: command.opcode, operands: command.operands.map(operand => operand.value),
    }));
    return { commands, commandsSha256: hash(raw), hex: raw.toString('hex') };
  };
  return { make, makeLines, measure, measureDocument, fontBounds, draw, snapshot, hostCalls, measurements,
    transformation: patched.transformation };
}

export async function probeTextDocuments() {
  const runtime = await openTextDocumentOriginal();
  const fixtures = [
    { name: 'empty-span', atoms: [] },
    { name: 'literal-markup-newline', atoms: [{ text: 'A<c>red</c>\nB' }] },
    { name: 'matching-style-merges', atoms: [{ text: 'one ' }, { text: 'two' }] },
    { name: 'stroke-ignored-with-zero-outline', atoms: [
      { text: 'a', outlineRatio: 0, stroke: [1, 2, 3] },
      { text: 'b', outlineRatio: 0, stroke: [9, 8, 7] },
    ] },
    { name: 'positive-outline-keeps-stroke', atoms: [
      { text: 'a', stroke: [1, 2, 3] }, { text: 'b', stroke: [9, 8, 7] },
    ] },
    { name: 'mixed-sizes', atoms: [
      { text: 'A', fontSize: 18 }, { text: 'BC', fontSize: 12 },
    ] },
    { name: 'toolbar-title-16px', atoms: [{ text: 'Settings', fontSize: 16 }] },
    { name: 'empty-atom', atoms: [{ text: '' }] },
    { name: 'negative-outline-ignores-stroke', atoms: [
      { text: 'a', outlineRatio: -0.25, stroke: [1, 2, 3] },
      { text: 'b', outlineRatio: -0.25, stroke: [9, 8, 7] },
    ] },
    { name: 'fill-keeps-runs', atoms: [
      { text: 'a', fill: [1, 2, 3] }, { text: 'b', fill: [9, 8, 7] },
    ] },
    { name: 'explicit-lines', lines: [
      { atoms: [{ text: 'LONG' }] },
      { atoms: [{ text: 'A' }], horizontal: 1 },
      { atoms: [{ text: 'BC' }], horizontal: 2 },
    ] },
    { name: 'affine-placement', atoms: [
      { text: 'A', fontSize: 18 }, { text: 'BC', fontSize: 12 },
    ], transform: [2, 1, 3, 4, 5, 7] },
  ];
  const cases = fixtures.map(fixture => {
    const document = fixture.lines ? runtime.makeLines(fixture.lines)
      : runtime.make(fixture.atoms);
    const lines = runtime.snapshot(document);
    const extent = runtime.measureDocument(document);
    const repeatedExtent = runtime.measureDocument(document);
    const draws = [0, 1, 2, 3].map(vertical => ({
      vertical, ...runtime.draw(document,
        { vertical, minimumHeight: 36, transform: fixture.transform }),
    }));
    return { ...fixture, lines, extent, repeatedExtent, draws };
  });
  assert.equal(cases[0].lines.length, 1);
  assert.equal(cases[0].lines[0].runs.length, 0);
  assert.equal(cases[1].lines[0].runs[0].text, fixtures[1].atoms[0].text);
  assert.equal(cases[2].lines[0].runs.length, 1);
  assert.equal(cases[2].lines[0].runs[0].text, 'one two');
  assert.equal(cases[3].lines[0].runs.length, 1);
  assert.equal(cases[4].lines[0].runs.length, 2);
  assert.deepEqual(cases[5].extent, { width: 21, height: Math.fround(25.2) });
  assert.equal(cases[6].lines[0].runs[0].fontSize, 16);
  assert.equal(cases[7].lines[0].runs[0].text, '');
  assert.equal(cases[8].lines[0].runs.length, 1);
  assert.equal(cases[9].lines[0].runs.length, 2);
  assert.equal(cases[10].lines.length, 3);
  return {
    schema: 'florr.text-document-observation/1',
    originalSha256: wasmSha256, originalJsSha256: jsSha256,
    transformation: runtime.transformation,
    authority: 'Original code and data unchanged; deterministic measurement host fixture',
    cases, measurements: runtime.measurements, hostCalls: runtime.hostCalls,
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 ||
    (args.length === 2 && args[0] === '--out' && args[1]),
  'Usage: node tools/client/recovery/text-document-probe.mjs [--out report.json]');
  const text = `${JSON.stringify(await probeTextDocuments(), null, 2)}\n`;
  if (args.length) {
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, text);
    console.log(output);
  } else {
    process.stdout.write(text);
  }
}
