import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { addFunctionExports } from './original-runner.mjs';
import { openAccountTextOriginal } from './account-text-probe.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
export const accountContentLayoutSources = [
  'client/ui/account_content_layout.cpp', 'client/ui/row_transition.cpp',
  'client/ui/checkbox.cpp',
  'client/render/canvas_commands.cpp', 'client/render/text_measurement.cpp',
  'client/input/registry.cpp', 'client/input/rectangle.cpp',
];
const providers = [
  ['display_name', 2042, 3060], ['account_id_label', 2041, 3108],
  ['account_id', 2040, 3156], ['support_pin', 1453, 3212],
  ['support_pin_instructions1', 2039, 3896],
  ['support_pin_instructions2', 2038, 3944],
];
const bits = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
};
const float = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(value);
  return bytes.readFloatLE();
};

function execute(command, args, input) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
    maxBuffer: 32 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function openAccountContentLayoutOriginal(module, { ownerAddress } = {}) {
  const state = await openAccountTextOriginal(module, 'en-US');
  const { e, allocate, get, heap, view } = state;
  const owner = ownerAddress ?? allocate(4680), node = owner + 8;
  const constraints = allocate(16), result = allocate(24);
  const lines = allocate(16 * 32);
  const put = (at, value) => view().setUint32(at, value, true);
  const number = (at, value) => view().setFloat32(at, value, true);
  heap()[5662544] = 0;
  for (const [name, , offset] of providers) e[`observe_${name}`](node + offset);
  heap()[5402656] = 1;
  heap()[4655600] = 1;
  heap()[4649505] = 1;
  heap()[node + 2196] = 1;
  put(node + 2204, 16);
  put(node + 2208, lines);
  const seed = input => {
    input.limits.forEach((value, index) => number(constraints + index * 4, value));
    for (const [values, offset] of [
      [input.passkey, 720], [input.discord, 1464], [input.apple, 2184],
    ]) values.forEach((value, index) => number(node + offset + index * 4, value));
    number(node + 732, input.progress);
    heap()[5402655] = Number(input.available);
    number(4655596, input.buttonWidth);
    put(node + 2200, input.lines.length);
    input.lines.forEach(([width, height], index) => {
      number(lines + index * 32 + 12, width);
      number(lines + index * 32 + 16, height);
      heap()[lines + index * 32 + 20] = 1;
    });
    input.text.forEach(([width, outline], index) => {
      const offset = node + providers[index][2];
      number(offset, width);
      number(offset + 40, outline);
      heap()[offset + 4] = 1;
    });
  };
  const read_content = () => [
      ...Array.from({ length: 6 }, (_, index) => get(node + 4000 + index * 4)),
      ...Array.from({ length: 14 * 10 }, (_, index) => get(node + 4024 + index * 4)),
    ];
  const measure = input => {
    seed(input);
    heap()[node + 3048] = 0;
    heap()[node + 4584] = 0;
    e.observe_measure(result, node, constraints);
    assert.equal(heap()[node + 4584], 1);
    return [
      ...Array.from({ length: 6 }, (_, index) => get(result + index * 4)),
      ...Array.from({ length: 14 * 10 }, (_, index) => get(node + 4024 + index * 4)),
    ];
  };
  return { measure, seed, read_content, state, owner, node, constraints, result };
}

export async function probeAccountContentLayout({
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
    observe_assign: 415, observe_measure: 2043,
    ...Object.fromEntries(providers.map(([name, fn]) => [`observe_${name}`, fn])),
  });
  const { measure: observe } = await openAccountContentLayoutOriginal(
    await WebAssembly.compile(patched.bytes));
  const cases = [];
  for (const available of [false, true]) {
    for (const progress of [0, 0.00001, Math.fround(0.0001),
      float(bits(0.0001) + 1), 0.125, 0.5, 0.9999, 1]) {
      for (const limits of [
        [0, 0, 640, 608], [400, 600, 800, 900],
        [20, 10, 20, 10], [-20, -10, 0, 0],
      ]) {
        for (const buttonWidth of [-1, 0, 150, 800]) {
          for (const lines of [[], [[50, 10]], [[80, 22.4], [300, 31.75]]]) {
            cases.push({ available, progress, limits, buttonWidth, lines,
              passkey: [200, 30], discord: [190, 30], apple: [180, 30],
              text: [[0, 0.12], [80, 0], [160.5, -0.25], [300, 0.125],
                [500, 0.12], [400, 0.12]] });
          }
        }
      }
    }
  }
  // Deterministic finite fractional inputs expose accumulation/rounding order.
  for (let index = 0; index < 64; ++index) {
    const scalar = axis => Math.fround(((index * 117 + axis * 71) % 997) / 3.7);
    cases.push({
      available: Boolean(index & 1), progress: Math.fround(index / 63),
      limits: [scalar(0), scalar(1), scalar(2), scalar(3)],
      buttonWidth: index % 3 ? scalar(4) : -1,
      lines: [[scalar(5), scalar(6)], [scalar(7), scalar(8)]],
      passkey: [scalar(9), scalar(10)], discord: [scalar(11), scalar(12)],
      apple: [scalar(13), scalar(14)],
      text: Array.from({ length: 6 }, (_, axis) => [scalar(axis + 15),
        Math.fround(((index + axis) % 5) / 11)]),
    });
  }
  const observations = cases.map(input => ({ input, expected: observe(input) }));
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-account-layout-'));
  const driver = 'tests/client/account-content-layout-probe-driver.cpp';
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', sanitize ? '-O1' : '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', driver, ...accountContentLayoutSources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], cases.map(input => [
        Number(input.available),
        ...[...input.limits, ...input.passkey, ...input.discord, ...input.apple,
          input.progress, input.buttonWidth].map(bits),
        input.lines.length, ...input.lines.flat().map(bits),
        ...input.text.flat().map(bits),
      ].join(' ')).join('\n') + '\n').trimEnd().split('\n')
      .map(line => JSON.parse(line).slice(1));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = output[index];
      row.matches = isDeepStrictEqual(row.expected, row.candidate);
      if (!row.matches) mismatches.push(row);
    }
    return {
      schema: 'client.account-content-layout-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      candidateSources: await Promise.all([
        ...accountContentLayoutSources, 'client/ui/account_content_layout.hpp', driver,
      ].map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      comparedFields: ['six root float components',
        'four constraints and six size components for each of fourteen cells'],
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'The unchanged original content measurement function executes outside natural Account startup.',
        'Provider extents, availability, layout progress, button width and cached line/text measurements are explicit inputs.',
        'Profiles, provider actions, shell padding, animation update, cache lifetimes, rendering and input are not accepted.',
        'No live credential, external request, Ready action, gameplay or integrity routine is exercised.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeAccountContentLayout({
    emscripten: process.argv.includes('--emscripten'),
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
