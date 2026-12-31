import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports, sections } from './original-runner.mjs';
import { Reader } from './wasm-inventory.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = [
  'client/ui/account_panel.cpp', 'client/ui/checkbox.cpp',
  'client/render/canvas_commands.cpp', 'client/render/text_measurement.cpp',
  'client/input/registry.cpp', 'client/input/rectangle.cpp',
];
const driver = 'tests/client/account-panel-motion-probe-driver.cpp';
const bits = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
};
const canonical = value => (value & 0x7fffffff) > 0x7f800000
  ? 0x7fc00000 : value;

function leb(value) {
  const output = [];
  do {
    const byte = value & 127;
    value = Math.floor(value / 128);
    output.push(byte | (value ? 128 : 0));
  } while (value);
  return Buffer.from(output);
}

function instrument(wasm) {
  const inventory = sections(wasm);
  const functions = inventory.find(row => row.id === 3);
  const code = inventory.find(row => row.id === 10);
  const typesReader = new Reader(wasm, functions.payload, functions.end);
  const count = typesReader.unsigned(), typesBegin = typesReader.offset;
  const types = Array.from({ length: count }, () => typesReader.unsigned());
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
  const get = index => Buffer.concat([Buffer.from([0x20]), leb(index)]);
  const set = index => Buffer.concat([Buffer.from([0x21]), leb(index)]);
  const slice = (begin, end) => wasm.subarray(begin, end);
  const definitions = [
    {
      name: 'alpha',
      ranges: [[0x3d00a3, 0x3d014e], [0x3d0150, 0x3d0161],
        [0x3d016a, 0x3d017d]],
      setup: 'parameter2 elapsed -> local257; current page and alpha are declared fixture state',
      body: [get(2), set(257), slice(0x3d00a3, 0x3d014e),
        get(0), slice(0x3d0150, 0x3d0161),
        Buffer.from([0x45, 0x36, 2, 0]),
        get(0), slice(0x3d016a, 0x3d017d),
        Buffer.from([0x45, 0x36, 2, 4, 0x0b])],
    },
    {
      name: 'touch',
      ranges: [[0x3d36e1, 0x3d3726]],
      setup: 'parameter2 alpha -> local262; parameter3 viewport height -> local98; write translation scalar',
      body: [get(2), set(262), get(3), set(98), get(0),
        slice(0x3d36e1, 0x3d3726), Buffer.from([0x38, 2, 0, 0x0b])],
    },
    {
      name: 'desktop',
      ranges: [[0x3d430f, 0x3d431a], [0x3d43c3, 0x3d440b]],
      setup: 'parameter2 measured width -> local256; alpha is declared fixture state; write translation scalar',
      body: [get(2), set(256), slice(0x3d430f, 0x3d431a), get(0),
        slice(0x3d43c3, 0x3d440b), Buffer.from([0x38, 2, 0, 0x0b])],
    },
  ];
  for (const item of definitions)
    item.bytes = Buffer.concat([locals, ...item.body]);
  const replacements = new Map([
    [3, Buffer.concat([leb(count + definitions.length),
      wasm.subarray(typesBegin, functions.end),
      ...definitions.map(() => leb(types[3969 - 362]))])],
    [10, Buffer.concat([leb(count + definitions.length),
      wasm.subarray(bodiesBegin, code.end),
      ...definitions.flatMap(item => [leb(item.bytes.length), item.bytes])])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(row => {
    const payload = replacements.get(row.id);
    return payload ? Buffer.concat([Buffer.from([row.id]), leb(payload.length), payload])
      : wasm.subarray(row.start, row.end);
  })]);
  const patched = addFunctionExports(appended, Object.fromEntries(
    definitions.map((item, index) => [`observe_${item.name}`, 362 + count + index])));
  const after = sections(patched.bytes);
  const preservedSections = inventory.filter(row => ![3, 7, 10].includes(row.id))
    .map(row => {
      const next = after.find(item => item.id === row.id);
      const digest = sha256(wasm.subarray(row.start, row.end));
      assert.equal(sha256(patched.bytes.subarray(next.start, next.end)), digest);
      return { section: row.id, sha256: digest };
    });
  const updatedCode = after.find(row => row.id === 10);
  const verifier = new Reader(patched.bytes, updatedCode.payload, updatedCode.end);
  assert.equal(verifier.unsigned(), count + definitions.length);
  for (const digest of identities)
    assert.equal(sha256(verifier.take(verifier.unsigned())), digest);
  return { bytes: patched.bytes, transformation: {
    kind: 'append-original-account-motion-expression-slices-and-test-exports',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(identities.join('\n'))),
    preservedSections,
    slices: definitions.map(item => ({
      name: item.name, function: 3969, setup: item.setup,
      ranges: item.ranges.map(([begin, end]) => ({
        begin, end, sha256: sha256(slice(begin, end)),
      })), bodySha256: sha256(item.bytes),
    })),
    instrumentedSha256: sha256(patched.bytes),
  } };
}

function execute(command, args, input) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
    maxBuffer: 16 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function probeAccountPanelMotion({
  emscripten = false, sanitize = false,
} = {}) {
  assert(!(emscripten && sanitize));
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = instrument(wasm);
  const module = await WebAssembly.compile(patched.bytes), imports = {};
  for (const row of WebAssembly.Module.imports(module)) {
    assert.equal(row.kind, 'function');
    imports[row.module] ??= {};
    imports[row.module][row.name] = () => {
      throw new Error(`Undeclared original import ${row.module}.${row.name}`);
    };
  }
  const e = (await WebAssembly.instantiate(module, imports)).exports;
  const view = new DataView(e.Nf.buffer), result = e.Qf(16);
  assert(result);
  const observations = [], input = [];
  const observeAlpha = (name, alpha, elapsed, open) => {
    view.setFloat32(5702836, alpha, true);
    view.setInt32(4643876, open ? 2 : 0, true);
    e.observe_alpha(result, 0, elapsed, 0, 0);
    observations.push({
      kind: 'A', name, alpha: bits(alpha), elapsed: bits(elapsed), open,
      expected: [canonical(view.getUint32(5702836, true)),
        view.getUint32(result, true), view.getUint32(result + 4, true)],
    });
    input.push(`A ${bits(alpha)} ${bits(elapsed)} ${Number(open)}`);
    return view.getFloat32(5702836, true);
  };
  const alphas = [-Infinity, -1, -0, 0, 2 ** -149, 1e-8,
    Math.fround(0.00001), 0.5, Math.fround(0.9),
    0.9000000357627869, 1, 2, Infinity, NaN];
  for (const alpha of alphas)
    for (const elapsed of [-Infinity, -1, -0, 0, 2 ** -149, 1e-8, 1, 16,
      1000, Infinity, NaN])
      for (const open of [false, true])
        observeAlpha('edge', alpha, elapsed, open);
  let alpha = 0;
  for (let frame = 0; frame < 400; ++frame)
    alpha = observeAlpha('open-close-reopen', alpha, 16,
      frame < 100 || frame >= 300);
  for (const alpha of alphas) {
    view.setFloat32(5702836, alpha, true);
    for (const touch of [false, true]) {
      for (const [width, height] of [[1280, 720], [844, 390], [640, 608],
        [0, 0], [10, 20], [300, 65], [16777217, 16777219]]) {
        for (const measured of [0, 400, -50, 0.125, 16777217]) {
          e[touch ? 'observe_touch' : 'observe_desktop'](
            result, 0, touch ? alpha : measured, height, 0);
          observations.push({ kind: 'P', alpha: bits(alpha), touch, width, height,
            measured: bits(measured),
            expected: [canonical(view.getUint32(result, true))] });
          input.push(`P ${bits(alpha)} ${Number(touch)} ${width} ${height} ${bits(measured)}`);
        }
      }
    }
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-account-motion-'));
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
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], input.join('\n') + '\n').trimEnd()
      .split('\n').map(line => line.split(' ').map((word, index) => {
        const value = Number(word);
        return index === 0 ? canonical(value) : value;
      }));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = output[index];
      row.matches = isDeepStrictEqual(row.expected, row.candidate);
      if (!row.matches) mismatches.push(row);
    }
    return {
      schema: 'client.account-panel-motion-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all([
        ...sources, 'client/ui/account_panel.hpp', driver,
      ].map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'The original root alpha, visible/interactive gates and placement scalar slices execute, not its full page traversal.',
        'Page, alpha, elapsed time, viewport height and measured width are declared fixture inputs.',
        'Placement compares translation scalars before affine composition; viewport constraints are checked separately in core tests.',
        'Viewport dimensions are nonnegative; overflowing signed subtraction and arbitrary affine matrices are outside this slice.',
        'NaN payloads are canonicalized; all other float bits and gates are compared exactly.',
        'No Account construction, drawing, clipping, provider action, browser pixel, credential, Ready or protection routine is accepted.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeAccountPanelMotion({
    emscripten: process.argv.includes('--emscripten'),
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
