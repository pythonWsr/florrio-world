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
const sources = ['client/ui/inventory_rarity_layout.cpp', 'client/ui/inventory_cell.cpp'];
const driver = 'tests/client/inventory-rarity-layout-probe-driver.cpp';
function bits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
}

function scenarios(types) {
  const result = [];
  const dense = types.flatMap(type =>
    Array.from({ length: 10 }, (_, rarity) => [type, rarity, 1, 0, 1]));
  const add = (name, overrides = {}) => result.push({
    name, invalidate: true, present: true, baseMatch: true,
    constraints: [140, 400, 560, 800].map(bits), entries: dense, ...overrides,
  });
  for (const width of [-Infinity, -1, -0, 0, 19.999998, 20, 69.99999, 70,
    139.99998, 140, 210, Infinity, NaN])
    for (const height of [-1, 0, 25, 95, Infinity, NaN])
      add(`wrap-${width}-${height}`, {
        constraints: [width, height, 10, height].map(bits),
      });
  add('cached-dense', { invalidate: false, present: false, entries: [] });
  add('invalidate-absent', { present: false });
  add('cached-absent', { invalidate: false });
  add('invalidate-empty', { entries: [] });
  for (let rarity = 0; rarity < 10; ++rarity)
    for (const owned of [0, 1, 0x7fffffff, 0x80000000, 0xffffffff])
      for (const used of [0, 1, 2])
        for (const match of [0, 1])
          add(`gate-${rarity}-${owned}-${used}-${match}`, {
            entries: types.map(type => [type, rarity, owned, used, match]),
          });
  add('header-with-no-member-cell', { entries: [[117, 9, 1, 0, 1]] });
  add('search-excludes-every-cell', { baseMatch: false,
    entries: dense.map(row => [...row.slice(0, 4), 0]) });
  let seed = 0x52618cae;
  const random = () => (seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0);
  for (let index = 0; index < 32; ++index)
    add(`mixed-${index}`, {
      invalidate: index % 4 !== 3, present: index % 7 !== 6,
      constraints: [random() % 700, random() % 300,
        random() % 500, random() % 800].map(bits),
      entries: dense.map(([type, rarity]) =>
        [type, rarity, random() % 4, random() % 3, Number(random() % 3 !== 0)]),
    });
  return result;
}

function execute(command, args, env, stdin) {
  const run = spawnSync(command, args, { cwd: root, env,
    stdio: [stdin ?? 'ignore', 'pipe', 'pipe'],
    encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 });
  assert.equal(run.status, 0, run.stderr || run.error?.message);
  assert.equal(run.stderr, '');
  return run.stdout;
}

function equivalent(a, b) {
  if (a === b) return true;
  if (typeof a === 'number' && typeof b === 'number')
    return (a & 0x7fffffff) > 0x7f800000 && (b & 0x7fffffff) > 0x7f800000;
  if (Array.isArray(a))
    return Array.isArray(b) && a.length === b.length &&
      a.every((value, index) => equivalent(value, b[index]));
  return a && b && typeof a === 'object' && typeof b === 'object' &&
    Object.keys(a).length === Object.keys(b).length &&
    Object.entries(a).every(([key, value]) => equivalent(value, b[key]));
}

export async function probeInventoryRarityLayout({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = addFunctionExports(wasm, {
    observe_assign: 415, observe_content: 2227,
    observe_store: 1456, observe_header: 2050,
  });
  const original = await openAccountTextOriginal(
    await WebAssembly.compile(patched.bytes), 'en-US');
  const { e, heap, view, get, allocate, assign } = original;
  const base = [118, 1, 59, 2, 60, 3, 58, 4];
  const order = [...base, ...Array.from({ length: 118 }, (_, index) => index + 1)
    .filter(type => !base.includes(type))];
  heap()[5721064] = 1; heap()[5721185] = 1;
  heap()[5721048] = 0; heap()[5721065] = 118;
  heap()[5708536] = 1; heap()[5440332] = 0;
  heap().set(order, 5721066);
  for (const [rank, type] of order.entries())
    view().setUint32(5708060 + type * 4, rank, true);
  assign(5669052, 'hit');
  const controllers = allocate(384 * 200);
  view().setUint32(5189052, controllers, true);
  const output = allocate(24), constraints = allocate(16);
  const words = (at, count) => Array.from({ length: count }, (_, index) =>
    view().getUint32(at + index * 4, true));
  const suites = [], observations = [], inputs = [];
  for (const [count, groupCount] of [[0, 0], [0, 10], [1, 1], [2, 3], [8, 10]]) {
    const types = base.slice(0, count), cases = scenarios(types);
    suites.push({ types, groupCount, cases });
    const owner = allocate(80), store = allocate(3000), typeStore = allocate(80);
    view().setUint32(owner + 16, store, true);
    view().setUint32(owner + 20, typeStore, true);
    view().setUint32(typeStore, 4521312, true);
    view().setUint32(typeStore + 4, 4521312, true);
    heap()[store] = groupCount;
    for (let index = 0; index < groupCount; ++index) {
      const group = store + 4 + index * 256;
      heap()[group] = 9 - index;
      heap()[group + 68] = 9 - index;
      heap()[group + 69] = 9 - index;
      view().setUint32(group + 72, 4521304, true);
      view().setUint32(group + 76, 4521304, true);
    }
    heap()[5662544] = 1;
    heap().fill(0, 5650824, 5650824 + 1190 * 4);
    for (const type of types)
      for (let rarity = 0; rarity < 10; ++rarity)
        view().setUint32(5650824 + (type * 10 + rarity) * 4, 1, true);
    e.observe_content(owner);
    inputs.push(`${count} ${groupCount} ${cases.length}\n${order.join(' ')}\n`);
    for (const item of cases) {
      if (item.invalidate) {
        heap()[store + 2992] = 0;
        for (let index = 0; index < groupCount; ++index) {
          const group = store + 4 + index * 256;
          heap()[group + 252] = 0;
          heap()[group + 128] = 0;
        }
      }
      heap()[5662544] = Number(item.present);
      heap().fill(0, 5650824, 5650824 + 1190 * 4);
      const matching = Array.from({ length: 119 }, () => Array(10).fill(item.baseMatch));
      let reserved = 0;
      for (const [type, rarity, owned, used, match] of item.entries) {
        view().setUint32(5650824 + (type * 10 + rarity) * 4, owned, true);
        matching[type][rarity] = match;
        for (let index = 0; index < used; ++index) {
          assert(reserved < 200);
          const at = controllers + reserved++ * 384;
          heap()[at] = type; heap()[at + 1] = rarity; heap()[at + 376] = 2;
        }
      }
      view().setUint32(5189044, reserved, true);
      for (const type of [...types, 117])
        for (let rarity = 0; rarity < 10; ++rarity)
          assign(5669920 + (type * 10 + rarity) * 12,
            matching[type][rarity] ? 'hit' : 'miss');
      item.constraints.forEach((value, index) =>
        view().setUint32(constraints + index * 4, value, true));
      e.observe_store(output, store, constraints);
      observations.push({ suite: `${count}-${groupCount}`, name: item.name, expected: {
        size: words(output, 6),
        groups: Array.from({ length: groupCount }, (_, index) => {
          const group = store + 4 + index * 256, grid = group + 68;
          return {
            group: words(store + 2568 + 24 + index * 40, 10),
            header: words(group + 172, 10),
            grid: words(group + 212, 10),
            cells: Array.from({ length: get(grid + 48) }, (_, cell) =>
              words(get(grid + 56) + cell * 40, 10)),
            rows: Array.from({ length: get(grid + 64) }, (_, row) =>
              words(get(grid + 72) + row * 16, 4)),
          };
        }),
        headers: Array.from({ length: groupCount }, (_, index) => e.observe_header(9 - index)),
      } });
      inputs.push([Number(item.invalidate), Number(item.present), Number(item.baseMatch),
        ...item.constraints, item.entries.length, ...item.entries.flat()].join(' ') + '\n');
    }
  }
  assert(original.calls.every(([module, name]) => module === 'a' && name === 'Ka'));
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-inventory-rarity-layout-'));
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
      '-fno-exceptions', '-fno-rtti', '-fno-fast-math', '-ffp-contract=off', '-Iclient',
      driver, ...sources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const inputPath = path.join(temporary, 'cases.txt');
    await fs.writeFile(inputPath, inputs.join(''));
    const input = await fs.open(inputPath, 'r');
    let candidate;
    try {
      candidate = execute(sdk ? process.execPath : executable,
        sdk ? [executable] : [], env, input.fd).trimEnd().split('\n').map(JSON.parse);
    } finally { await input.close(); }
    assert.equal(candidate.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = candidate[index];
      row.matches = equivalent(row.expected, row.candidate);
      if (!row.matches) mismatches.push(index);
    }
    return {
      schema: 'client.inventory-rarity-layout-differential/1', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain, suites, observations, mismatches,
      originalImports: { memcpyCalls: original.calls.length, otherCalls: 0 },
      candidateSources: await Promise.all([
        ...sources, 'client/ui/inventory_rarity_layout.hpp',
        'client/ui/inventory_grid_layout.hpp', 'client/ui/inventory_cell.hpp',
        driver, 'tools/client/recovery/inventory-rarity-layout-probe.mjs',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Whole original f1456/f2049/f2050/f2051 execute unchanged; f2227 constructs declared stores.',
        'Original tree and cache layouts are inspected only by this analysis tool.',
        'Initialized profile, immutable type order, search caches and controller reservations are declared inputs.',
        'Float fields compare exact bits except equivalent NaN payloads; explicit invalidation and retained cache frames are exercised.',
        'The natural page owner, rendering, scroller, equip/drag input and complete homepage remain unaccepted.',
        'No server implementation, external request, authorization or gameplay supplies semantics.',
      ],
    };
  } finally { await fs.rm(temporary, { recursive: true, force: true }); }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeInventoryRarityLayout({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), `${JSON.stringify(report, null, 2)}\n`,
    { flag: 'wx' });
  console.log(`${report.observations.length} frames; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
