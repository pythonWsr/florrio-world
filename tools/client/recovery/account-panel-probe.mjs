import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { addFunctionExports } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = [
  'client/ui/account_panel.cpp', 'client/ui/checkbox.cpp',
  'client/render/canvas_commands.cpp', 'client/render/text_measurement.cpp',
  'client/input/registry.cpp', 'client/input/rectangle.cpp',
];
const driver = 'tests/client/account-panel-probe-driver.cpp';
const bits = value => {
  const buffer = Buffer.alloc(4);
  buffer.writeFloatLE(value);
  return buffer.readUInt32LE();
};
const limits = [
  [0, 0, 640, 608], [640, 608, 640, 608], [0, 0, 844, 390],
  [0, 0, 100, 20], [20, 50, 640, 655], [200, 130, 320, 160],
  [0, 0, 0, 0], [-10, -50, 100, 100], [1000, 2000, 1200, 3000],
];

function execute(command, args, input) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
    maxBuffer: 32 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function probeAccountPanel({
  emscripten = false, sanitize = false,
} = {}) {
  assert(!(emscripten && sanitize));
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_header: 723, observe_desktop: 1214, observe_touch: 1498,
  });
  const module = await WebAssembly.compile(patched.bytes), imports = {};
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      throw new Error(`Undeclared original import ${entry.module}.${entry.name}: ${args}`);
    };
  }
  const e = (await WebAssembly.instantiate(module, imports)).exports;
  const heap = new Uint8Array(e.Nf.buffer), view = new DataView(e.Nf.buffer);
  const alloc = size => {
    const at = e.Qf(size);
    assert(at && at + size <= heap.length);
    heap.fill(0, at, at + size);
    return at;
  };
  const number = (at, value) => view.setFloat32(at, value, true);
  const put = (at, value) => view.setUint32(at, value, true);
  const words = (at, count) => Array.from({ length: count }, (_, index) =>
    view.getUint32(at + index * 4, true));
  const header = alloc(808), owner = alloc(4680);
  const constraints = alloc(16), result = alloc(24), observations = [];
  heap[5775561] = 1;
  heap[owner + 4672] = 1;
  for (const mobile of [false, true]) {
    for (const touchObserved of [false, true]) {
      for (const desktopControls of [false, true]) {
        for (const devices of [0, 2]) {
          const touch = mobile ||
            ((touchObserved || devices > 0) && !desktopControls);
          heap[5775560] = Number(mobile);
          heap[5775536] = Number(touchObserved);
          heap[5775537] = Number(desktopControls);
          put(6568132, devices);
          for (const available of limits) {
            for (const width of [0, 10, 100, 500]) {
              for (const font of [0, 16, 24]) {
                for (const outline of [0, 0.12, 0.25]) {
                  const title = [width, font, outline].map(Math.fround);
                  const inner = available.map(value => Math.fround(
                    Math.max(Math.fround(value + -20), 0)));
                  inner.forEach((value, index) => number(constraints + index * 4, value));
                  number(header + 4, width);
                  heap[header + 8] = 1;
                  number(header + 44, outline);
                  number(header + 48, font);
                  heap[header + 796] = 0;
                  e.observe_header(result, header, constraints);
                  assert.equal(heap[header + 796], 1);
                  const row = words(result, 6);
                  // The renderer's enclosing translation/constraints use a 10px
                  // inset per edge. Padded size is derived, not an extra export.
                  const padded = Array.from({ length: 6 }, (_, index) =>
                    bits(Math.fround(view.getFloat32(result + index * 4, true) + 20)));
                  observations.push({
                    kind: 'H', touch, mobile, touchObserved, desktopControls,
                    devices, limits: available, title,
                    expected: [...row, ...words(header + 748, 6),
                      ...words(header + 772, 6), ...padded],
                  });
                }
              }
            }
          }
        }
      }
    }
  }
  for (const touch of [false, true]) {
    const base = touch ? 4662032 : 4662824;
    for (const available of limits) {
      for (const reserved of [
        [0, 0], [400, 65], [500, 70], [100, 2000],
        [-10, -20], [0.125, 45.25], [800, 50], [20, 10],
      ]) {
        for (let variant = 0; variant < 8; ++variant) {
          const scalar = axis => Math.fround(
            ((variant * 117 + axis * 71) % 997) / 3.7);
          const content = [0, 1, 2, 3, 4, 5].map(scalar);
          reserved.forEach((value, index) => number(base + 4 + index * 4, value));
          put(base + 12, owner);
          content.forEach((value, index) => number(owner + 4608 + index * 4, value));
          available.forEach((value, index) => number(constraints + index * 4, value));
          heap[base + 128] = 0;
          e[touch ? 'observe_touch' : 'observe_desktop'](result, constraints);
          assert.equal(heap[base + 128], 1);
          observations.push({
            kind: 'P', touch, limits: available, reserved, content,
            expected: [
              ...words(result, 6), ...words(base + 48, 4),
              ...words(base + 64, 6), ...words(base + 88, 4),
              ...words(base + 104, 6),
            ],
          });
        }
      }
    }
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-account-panel-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', sanitize ? '-O1' : '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', driver, ...sources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const input = observations.map(item => [
      item.kind, Number(item.touch),
      ...[...item.limits, ...(item.kind === 'H'
        ? item.title : [...item.reserved, ...item.content])].map(bits),
    ].join(' ')).join('\n') + '\n';
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], input).trimEnd().split('\n')
      .map(line => JSON.parse(line).slice(1));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = output[index];
      row.matches = isDeepStrictEqual(row.expected, row.candidate);
      if (!row.matches) mismatches.push(row);
    }
    return {
      schema: 'client.account-panel-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      candidateSources: await Promise.all([
        ...sources, 'client/ui/account_panel.hpp', driver,
      ].map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'The unchanged header and two wrapper measurements execute outside natural Account startup.',
        'Text width, font, outline, input facts, reserved header and cached padded content are declared inputs.',
        'Header padding is derived from the observed enclosing 10px inset, not independently executed here.',
        'Constructor capture, full wrapper cache lifetime, placement, paint and input are not accepted.',
        'Only finite geometry is covered; no browser font/pixel or complete Account claim.',
        'No live credential, external request, Ready action, gameplay or integrity routine is exercised.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeAccountPanel({
    emscripten: process.argv.includes('--emscripten'),
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
