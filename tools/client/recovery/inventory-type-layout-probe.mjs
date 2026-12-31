import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports } from './original-runner.mjs';
import { openAccountTextOriginal } from './account-text-probe.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = [
  'client/ui/inventory_type_layout.cpp', 'client/ui/inventory_cell.cpp',
  'client/ui/inventory_content.cpp', 'client/ui/inventory_owned_types.cpp',
];
const driver = 'tests/client/inventory-type-layout-probe-driver.cpp';

function bits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
}

function scenarios(types) {
  const cases = [];
  const dense = types.map(type => [type, 0, 1, 0, 1]);
  const add = (name, overrides = {}) => cases.push({
    name, invalidate: true, present: true, baseMatch: true,
    constraints: [140, 400, 560, 800].map(bits), entries: dense, ...overrides,
  });
  for (const width of [-Infinity, -1, -0, 0, 69.99999, 70, 70.00001,
    139.99998, 140, 140.00002, 210, 560, Infinity, NaN])
    for (const height of [-1, 0, 69.99999, 140, Infinity, NaN])
      add(`wrap-${width}-${height}`, { constraints: [width, height, 1, height].map(bits) });
  add('cache-retains-dense', { invalidate: false, entries: [], present: false });
  add('invalidate-absent', { present: false });
  add('cache-retains-absent', { invalidate: false });
  add('invalidate-empty', { entries: [] });
  for (let rarity = 0; rarity < 10; ++rarity)
    for (const quantity of [0, 1, 2, 0x7fffffff, 0x80000000, 0xffffffff])
      for (const used of [0, 2])
        for (const matching of [0, 1])
          add(`gate-${rarity}-${quantity}-${used}-${matching}`, {
            entries: types.map(type => [type, rarity, quantity, used, matching]),
          });
  add('empty-after-visible-first', { constraints: [0, 100, 1000, 300].map(bits),
    entries: dense.filter((_, index) => index % 3 === 0) });
  add('all-reserved-still-shows-backdrop', {
    entries: types.map(type => [type, 9, 1, 1, 1]),
  });
  let seed = 0x52618cae;
  const random = () => (seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0);
  for (let frame = 0; frame < 32; ++frame)
    add(`mixed-${frame}`, {
      invalidate: frame % 4 !== 3,
      present: frame % 7 !== 6,
      constraints: [random() % 700, random() % 300,
        random() % 100, random() % 800].map(bits),
      entries: types.flatMap(type => Array.from({ length: 10 }, (_, rarity) =>
        [type, rarity, random() % 4, random() % 3, Number(random() % 3 !== 0)])),
    });
  return cases;
}

function execute(command, args, env, stdin) {
  const run = spawnSync(command, args, {
    cwd: root, env, stdio: [stdin ?? 'ignore', 'pipe', 'pipe'],
    encoding: 'utf8', maxBuffer: 64 * 1024 * 1024,
  });
  assert.equal(run.status, 0, run.stderr || run.error?.message);
  assert.equal(run.stderr, '');
  return run.stdout;
}

function equivalent(expected, actual) {
  if (expected === actual) return true;
  if (typeof expected === 'number' && typeof actual === 'number')
    return (expected & 0x7fffffff) > 0x7f800000 &&
      (actual & 0x7fffffff) > 0x7f800000;
  if (Array.isArray(expected))
    return Array.isArray(actual) && expected.length === actual.length &&
      expected.every((value, index) => equivalent(value, actual[index]));
  if (expected && actual && typeof expected === 'object' && typeof actual === 'object')
    return Object.keys(expected).length === Object.keys(actual).length &&
      Object.entries(expected).every(([key, value]) => equivalent(value, actual[key]));
  return false;
}

export async function probeInventoryTypeLayout({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = addFunctionExports(wasm, {
    observe_assign: 415, observe_content: 2227,
    observe_grid: 1457, observe_backdrop: 2052,
  });
  const original = await openAccountTextOriginal(
    await WebAssembly.compile(patched.bytes), 'en-US');
  const { e, heap, view, get, allocate, assign } = original;
  const all = Array.from({ length: 118 }, (_, index) => index + 1);
  heap()[5721064] = 1;
  heap()[5721185] = 1;
  heap()[5721048] = 0;
  heap()[5721065] = 118;
  heap()[5708536] = 1;
  heap()[5440332] = 0;
  assign(5669052, 'hit');
  const controllers = allocate(384 * 2400);
  view().setUint32(5189052, controllers, true);
  const output = allocate(24), constraints = allocate(16);
  const inputs = [], observations = [], suites = [];
  const tree = store => {
    const values = [];
    const visit = node => {
      const count = heap()[node + 6], leaf = heap()[node + 7] !== 0;
      assert(count <= 3);
      for (let index = 0; index < count; ++index) {
        if (!leaf) visit(get(node + 28616 + index * 4));
        values.push(node + 8 + index * 9536);
      }
      if (!leaf) visit(get(node + 28616 + count * 4));
    };
    visit(get(store));
    assert.equal(values.length, get(store + 8));
    return values;
  };
  for (const types of [[], [1], [118, 1], [4, 3, 2, 1],
    [118, 59, 1, 2, 117, 60, 3, 58], all]) {
    const order = [...types, ...all.filter(type => !types.includes(type))];
    heap().set(order, 5721066);
    for (const [rank, type] of order.entries())
      view().setUint32(5708060 + type * 4, rank, true);
    heap().fill(0, 5650824, 5650824 + 1190 * 4);
    heap()[5662544] = 1;
    for (const type of types) view().setUint32(5650824 + type * 40, 1, true);
    const owner = allocate(80), rarityStore = allocate(3000), grid = allocate(80);
    view().setUint32(owner + 16, rarityStore, true);
    view().setUint32(owner + 20, grid, true);
    view().setUint32(grid, 4521312, true);
    view().setUint32(grid + 4, 4521312, true);
    e.observe_content(owner);
    assert.deepEqual(tree(grid).map(at => heap()[at]), types);
    const cases = scenarios(types);
    suites.push({ types, cases });
    inputs.push(`${types.length} ${cases.length}\n${types.join(' ')}\n`);
    for (const item of cases) {
      if (item.invalidate) heap()[grid + 56] = 0;
      heap()[5662544] = Number(item.present);
      heap().fill(0, 5650824, 5650824 + 1190 * 4);
      let usedCount = 0;
      const matching = Array.from({ length: 119 }, () => Array(10).fill(item.baseMatch));
      for (const [type, rarity, quantity, used, match] of item.entries) {
        view().setUint32(5650824 + (type * 10 + rarity) * 4, quantity, true);
        matching[type][rarity] = match;
        for (let index = 0; index < used; ++index) {
          assert(usedCount < 2400);
          const at = controllers + usedCount++ * 384;
          heap()[at] = type; heap()[at + 1] = rarity; heap()[at + 376] = 2;
        }
      }
      view().setUint32(5189044, usedCount, true);
      for (const type of types)
        for (let rarity = 0; rarity < 10; ++rarity)
          assign(5669920 + (type * 10 + rarity) * 12,
            matching[type][rarity] ? 'hit' : 'miss');
      item.constraints.forEach((value, index) =>
        view().setUint32(constraints + index * 4, value, true));
      e.observe_grid(output, grid, constraints);
      const words = (at, count) => Array.from({ length: count }, (_, index) =>
        view().getUint32(at + index * 4, true));
      observations.push({ suite: types.length, name: item.name, expected: {
        size: words(output, 6),
        cells: Array.from({ length: get(grid + 44) }, (_, index) =>
          words(get(grid + 52) + index * 40, 10)),
        rows: Array.from({ length: get(grid + 60) }, (_, index) =>
          words(get(grid + 68) + index * 16, 4)),
        backdrops: types.map(type => e.observe_backdrop(type)),
      } });
      inputs.push([Number(item.invalidate), Number(item.present), Number(item.baseMatch),
        ...item.constraints, item.entries.length, ...item.entries.flat()].join(' ') + '\n');
    }
  }
  assert(original.calls.every(([module, name]) => module === 'a' && name === 'Ka'),
    'Only the original standard memcpy import is declared');
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-inventory-type-layout-'));
  try {
    const env = { ...process.env };
    if (sdk) {
      env.EM_CACHE ??= path.join(root, 'build/client/emscripten-cache');
      env.EM_FROZEN_CACHE ??= '1';
    }
    const compiler = sdk ?? process.env.CXX ?? 'c++';
    const compilerVersion = execute(compiler, ['--version'], env).trim();
    const toolchain = sdk ? await verifyProbeSdk(compiler, compilerVersion, env) : null;
    const executable = path.join(temporary, sdk ? 'candidate.cjs' : 'candidate');
    execute(compiler, ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
      '-fno-exceptions', '-fno-rtti', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', driver, ...sources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const inputPath = path.join(temporary, 'cases.txt');
    await fs.writeFile(inputPath, inputs.join(''));
    const input = await fs.open(inputPath, 'r');
    let candidate;
    try {
      candidate = execute(sdk ? process.execPath : executable,
        sdk ? [executable] : [], env, input.fd)
        .trimEnd().split('\n').map(line => JSON.parse(line));
    } finally { await input.close(); }
    assert.equal(candidate.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = candidate[index];
      row.matches = equivalent(row.expected, row.candidate);
      if (!row.matches) mismatches.push(index);
    }
    return {
      schema: 'client.inventory-type-layout-differential/1', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      originalImports: {
        memcpyCalls: original.calls.length,
        otherCalls: 0,
      },
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain, suites, observations, mismatches,
      candidateSources: await Promise.all([
        ...sources, 'client/ui/inventory_type_layout.hpp', 'client/ui/inventory_cell.hpp',
        'client/ui/inventory_grid_layout.hpp',
        driver, 'tools/client/recovery/inventory-type-layout-probe.mjs',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Whole unchanged f1457 and f2052 execute; f2227 constructs declared type groups.',
        'All original bodies remain unchanged; only function exports are added.',
        'Original btree layouts are inspected only in this analysis tool, not production.',
        'Initialized search/profile caches, immutable type order and reservations are declared inputs.',
        'Every float field compares exact bits except equivalent NaN payloads.',
        'Type-grid measurement and backdrop visibility do not establish card drawing, input, page ownership or full homepage acceptance.',
        'No server implementation, external request, authorization or gameplay supplies semantics.',
      ],
    };
  } finally { await fs.rm(temporary, { recursive: true, force: true }); }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeInventoryTypeLayout({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), `${JSON.stringify(report, null, 2)}\n`,
    { flag: 'wx' });
  console.log(`${report.observations.length} frames; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
