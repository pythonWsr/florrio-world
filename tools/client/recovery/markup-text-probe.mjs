import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports } from './original-runner.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));

export async function openMarkupTextOriginal() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, { observe_markup_parse: 528 });
  const module = await WebAssembly.compile(patched.bytes);
  const imports = {}, hostCalls = [];
  let exports;
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      hostCalls.push({ module: entry.module, name: entry.name, args });
      if (entry.module === 'a' && entry.name === 'Ka') {
        const [destination, source, length] = args;
        new Uint8Array(exports.Nf.buffer).copyWithin(destination, source, source + length);
        return destination;
      }
      throw new Error(`Undeclared markup import ${entry.module}.${entry.name}(${args})`);
    };
  }
  exports = (await WebAssembly.instantiate(module, imports)).exports;
  const memory = new Uint8Array(exports.Nf.buffer), view = new DataView(memory.buffer);
  const get32 = at => view.getUint32(at, true);
  const allocate = size => {
    const pointer = exports.Qf(Math.max(size, 16));
    assert(pointer > 0 && pointer + size <= memory.length);
    memory.fill(0, pointer, pointer + size);
    return pointer;
  };
  const text = pointer => {
    const long = memory[pointer + 11] > 127;
    const length = long ? get32(pointer + 4) : memory[pointer + 11];
    const data = long ? get32(pointer) : pointer;
    return Buffer.from(memory.subarray(data, data + length)).toString('utf8');
  };
  const parse = (source, {
    fontSize = 16, fill = [255, 255, 255], stroke = [0, 0, 0],
    vertical = 2, horizontal = 0,
  } = {}) => {
    const encoded = Buffer.from(source), input = allocate(encoded.length + 1),
      span = allocate(8), document = allocate(16), style = allocate(16);
    memory.set(encoded, input);
    view.setUint32(span, input, true);
    view.setUint32(span + 4, encoded.length, true);
    view.setFloat32(style, fontSize, true);
    memory.set(fill, style + 4);
    memory.set(stroke, style + 7);
    memory[style + 11] = vertical;
    memory[style + 12] = horizontal;
    exports.observe_markup_parse(span, document, style);
    return Array.from({ length: get32(document + 4) }, (_, index) => {
      const line = get32(document + 12) + index * 32;
      return {
        minimumHeight: view.getFloat32(line + 24, true),
        vertical: memory[line + 28], horizontal: memory[line + 29],
        runs: Array.from({ length: get32(line) }, (_, runIndex) => {
          const run = get32(line + 8) + runIndex * 56;
          assert.equal(memory[run + 52], 0, 'Probe covers plain-text markup output only.');
          const atom = run + 4;
          return {
            text: text(atom + 20), fontSize: view.getFloat32(atom + 44, true),
            fill: Array.from(memory.subarray(atom + 32, atom + 35)),
            outlineRatio: view.getFloat32(atom + 40, true),
            stroke: Array.from(memory.subarray(atom + 35, atom + 38)),
          };
        }),
      };
    });
  };
  return { parse, hostCalls, transformation: patched.transformation };
}

export async function observeMarkupText() {
  const original = await openMarkupTextOriginal();
  const data = await fs.readFile(path.join(root, 'client/core/localization_data.cpp'), 'utf8');
  const translatorCredits = [...data.matchAll(/^UI\/Language\/Credits=(.*)$/gm)]
    .map((match, index) => ({ name: `translator-credits-${index}`, text: match[1] }));
  const fixtures = [
    { name: 'empty', text: '' }, { name: 'literal-newline', text: 'A\nB' },
    { name: 'new-line-tag', text: 'A<n/>B' },
    { name: 'leading-new-line-tag', text: '<n/>B' },
    { name: 'trailing-new-line-tag', text: 'A<n/>' },
    { name: 'consecutive-new-line-tags', text: 'A<n/><n/>B' },
    { name: 'new-line-tag-whitespace', text: ' A <n /> B ' },
    { name: 'entities', text: '&lt;&gt;&amp;&quot;&#65;' },
    { name: 'comment', text: 'A<!-- ignored -->B' },
    { name: 'processing-instruction', text: 'A<? ignored ?>B' },
    { name: 'scale', text: 'A<s val="1.5">B</s>C' },
    { name: 'color', text: 'A<c val="#123456">B</c>C' },
    ...translatorCredits,
  ];
  return {
    schema: 'client.markup-text-observation/1',
    build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    translatorDataSha256: sha256(Buffer.from(data)),
    transformation: original.transformation,
    observations: fixtures.map(fixture => ({ ...fixture, lines: original.parse(fixture.text) })),
    hostCalls: original.hostCalls,
    limitations: [
      'Original-only parser evidence; no candidate markup parser is supplied.',
      'Plain-text parser variants only; symbol runs are outside this probe.',
      'Malformed-input diagnostics and parser style attribute coverage remain unresolved.',
      'Translator strings come from the retained extracted localization data.',
      'No browser frame, Ready action, gameplay entry or server operation is invoked.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const report = await observeMarkupText(), output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Observed ${report.observations.length} original markup cases.`);
}
