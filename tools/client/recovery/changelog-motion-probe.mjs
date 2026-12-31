import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports, sections } from './original-runner.mjs';
import { Reader } from './wasm-inventory.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
export const changelogPageSources = [
  'client/ui/text_document.cpp', 'client/render/text_measurement.cpp',
  'client/ui/checkbox.cpp', 'client/input/registry.cpp',
  'client/input/rectangle.cpp', 'client/render/canvas_commands.cpp',
  'client/ui/changelog_page.cpp', 'client/core/changelog.cpp',
  'client/core/localization_data.cpp', 'client/ui/wrapped_text.cpp',
  'client/core/byte_memory.cpp', 'client/ui/settings_scroll.cpp',
  'client/ui/settings_scrollbars.cpp', 'client/ui/settings_scroll_input.cpp',
  'client/ui/button.cpp', 'client/render/vector_icon_path.cpp',
  'client/ui/viewport.cpp', 'client/input/keyboard.cpp',
  'client/ui/navigation.cpp',
];

function leb(value) {
  const result = [];
  do {
    const byte = value & 127;
    value = Math.floor(value / 128);
    result.push(byte | (value ? 128 : 0));
  } while (value);
  return Buffer.from(result);
}

function instrument(wasm) {
  const inventory = sections(wasm);
  const functions = inventory.find(row => row.id === 3);
  const code = inventory.find(row => row.id === 10);
  const functionReader = new Reader(wasm, functions.payload, functions.end);
  const count = functionReader.unsigned(), typesBegin = functionReader.offset;
  const types = Array.from({ length: count }, () => functionReader.unsigned());
  const reader = new Reader(wasm, code.payload, code.end);
  assert.equal(reader.unsigned(), count);
  const bodiesBegin = reader.offset, identities = [];
  let locals;
  for (let index = 0; index < count; ++index) {
    const size = reader.unsigned(), begin = reader.offset;
    reader.take(size);
    identities.push(sha256(wasm.subarray(begin, begin + size)));
    if (index + 362 !== 3969) continue;
    const body = new Reader(wasm, begin, begin + size);
    body.vector(item => [item.unsigned(), item.byte()]);
    locals = wasm.subarray(begin, body.offset);
  }
  reader.done();
  assert(locals);
  const begin = 0x3c964d, end = 0x3c96db;
  const slice = wasm.subarray(begin, end);
  const setup = Buffer.concat([
    Buffer.from([0x20, 3, 0x21]), leb(81),
    Buffer.from([0x20, 2, 0x21]), leb(257),
  ]);
  const body = Buffer.concat([locals, setup, slice, Buffer.from([0x0b])]);
  const replacements = new Map([
    [3, Buffer.concat([leb(count + 1), wasm.subarray(typesBegin, functions.end),
      leb(types[3969 - 362])])],
    [10, Buffer.concat([leb(count + 1), wasm.subarray(bodiesBegin, code.end),
      leb(body.length), body])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(row => {
    const payload = replacements.get(row.id);
    return payload ? Buffer.concat([Buffer.from([row.id]), leb(payload.length), payload])
      : wasm.subarray(row.start, row.end);
  })]);
  const patched = addFunctionExports(appended, { observe_changelogAlpha: 362 + count });
  const after = sections(patched.bytes);
  const preservedSections = inventory.filter(row => ![3, 7, 10].includes(row.id))
    .map(row => {
      const patchedRow = after.find(other => other.id === row.id);
      const digest = sha256(wasm.subarray(row.start, row.end));
      assert.equal(sha256(patched.bytes.subarray(patchedRow.start, patchedRow.end)), digest);
      return { section: row.id, sha256: digest };
    });
  const verifiedCode = after.find(row => row.id === 10);
  const verifier = new Reader(patched.bytes, verifiedCode.payload, verifiedCode.end);
  assert.equal(verifier.unsigned(), count + 1);
  for (const digest of identities)
    assert.equal(sha256(verifier.take(verifier.unsigned())), digest);
  return { bytes: patched.bytes, transformation: {
    kind: 'append-original-changelog-alpha-expression-slice-and-test-export',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(identities.join('\n'))),
    preservedSections,
    slice: { function: 3969, begin, end, sha256: sha256(slice),
      setup: 'copy open parameter3 to local81 and elapsed f32 parameter2 to local257',
      bodySha256: sha256(body) },
    instrumentedSha256: sha256(patched.bytes),
  } };
}

function bits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE().toString(16);
}

function sameBits(left, right) {
  if (left === right) return true;
  const number = value => {
    const bytes = Buffer.alloc(4);
    bytes.writeUInt32LE(Number.parseInt(value, 16));
    return bytes.readFloatLE();
  };
  return Number.isNaN(number(left)) && Number.isNaN(number(right));
}

function execute(command, args, input) {
  const run = spawnSync(command, args, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 16 * 1024 * 1024,
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
  });
  assert.equal(run.status, 0, run.stderr || run.error?.message);
  return run.stdout;
}

export async function probeChangelogMotion({ emscripten = false } = {}) {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = instrument(wasm);
  const module = await WebAssembly.compile(patched.bytes), imports = {};
  for (const row of WebAssembly.Module.imports(module)) {
    imports[row.module] ??= {};
    imports[row.module][row.name] = () => {
      throw new Error(`Unexpected original import ${row.module}.${row.name}`);
    };
  }
  const { exports: e } = await WebAssembly.instantiate(module, imports);
  const view = new DataView(e.Nf.buffer), input = [], observations = [];
  const observe = (name, alpha, elapsed, open) => {
    view.setFloat32(5702832, alpha, true);
    e.observe_changelogAlpha(0, 0, elapsed, Number(open), 0);
    const next = view.getFloat32(5702832, true);
    const original = [view.getUint32(5702832, true).toString(16),
      Number(next > 0).toString(), Number(open && !(next < 0.9)).toString()];
    input.push(`${bits(alpha)} ${bits(elapsed)} ${Number(open)}`);
    observations.push({ name, alpha: bits(alpha), elapsed: bits(elapsed), open, original });
    return next;
  };
  for (const alpha of [-Infinity, -1, -0, 0, 2 ** -149, 1e-8,
    0.5, Math.fround(0.9), 0.9000000357627869, 1, 2, Infinity, NaN])
    for (const elapsed of [-Infinity, -1, -0, 0, 2 ** -149, 1e-8, 1, 16,
      1000, Infinity, NaN])
      for (const open of [false, true])
        observe('edge', alpha, elapsed, open);
  let alpha = 0;
  for (let index = 0; index < 320; ++index)
    alpha = observe('open-close-sequence', alpha, 16, index < 100);
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-changelog-motion-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    const driver = 'tests/client/changelog-motion-probe-driver.cpp';
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror', '-fno-exceptions',
      '-fno-rtti', '-fno-fast-math', '-ffp-contract=off',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-Iclient', ...changelogPageSources,
      driver, ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], input.join('\n') + '\n').trim().split('\n');
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = output[index].split(' ');
      row.matches = sameBits(row.candidate[0], row.original[0]) &&
        row.candidate[1] === row.original[1] && row.candidate[2] === row.original[2];
      if (!row.matches) mismatches.push(row);
    }
    return {
      schema: 'client.changelog-motion-slice-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : 'native',
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all([...changelogPageSources, driver].map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'The original contiguous alpha-update instruction slice executes with original math functions; the full root is not executed.',
        'Visibility and interaction predicates follow separately confirmed original WAT comparisons, not a captured full widget traversal.',
        'This does not accept page layout, drawing order, storage effects, scrolling or browser pixels.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const output = process.argv[2];
  assert(output, 'Expected a new report path');
  const report = await probeChangelogMotion({ emscripten: process.argv.includes('--emscripten') });
  await fs.writeFile(output, JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
