import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports, root } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';

// Original object locators are confined to this offline observation boundary.
const original = Object.freeze({
  profilePresent: 5662544,
  profileGuard: 5662552,
  profileInitialized: 5662553,
  biomeMask: 5661164,
  lockDeadline: 5661288,
  lockPresent: 5661296,
  biomeResourcesInitialized: 6474500,
  sharedWidth: 5636012,
  ownerPresent: 5440332,
  owner: 5440336,
  grid: {
    capacity: 16, bytes: 12784, count: 0, options: 8, optionStride: 744,
    cache: 11920, valid: 12584, rowCount: 12588, rows: 12592,
  },
  group: { bytes: 136, grid: 12, cache: 28, valid: 132 },
});
const functions = { observe_biome_grid: 1443, observe_biome_group: 2008 };
const float = new DataView(new ArrayBuffer(4));
function bits(value) {
  float.setFloat32(0, value, true);
  return Number.isNaN(value) ? 0x7fc00000 : float.getUint32(0, true);
}

export function biomeChoiceGridCases() {
  const cases = [];
  const add = (name, changes = {}) => cases.push({
    name, mode: 'grid', invalidateGrid: true, invalidateGroup: true,
    options: [0, 1, 2, 3, 4], mask: 31, profilePresent: true,
    worldPresent: true, deadline: 'absent', sharedWidth: 90,
    constraints: [300, 200, 600, 400], ...changes,
  });
  for (let mask = 0; mask < 256; ++mask)
    for (const deadline of ['absent', 'before', 'equal', 'after'])
      add(`mask-${mask}-${deadline}`, { mask, deadline });
  for (const width of [-1, -0, 0, 5, 99.99999237060547, 100,
    199.99998474121094, 200, 299.9999694824219, 300, 1000, Infinity, NaN])
    add(`width-${String(width)}-${bits(width)}`, {
      constraints: [width, 1, 600, 2],
    });
  for (const sharedWidth of [-Infinity, -1, -0, 0, 90, Infinity, NaN])
    for (const constraints of [
      [0, 0, 0, 0], [5, -1, 15, 33], [300, 34, 600, 35],
      [NaN, NaN, Infinity, -Infinity],
    ])
      add(`cell-width-${bits(sharedWidth)}-${constraints.map(bits).join('-')}`,
        { sharedWidth, constraints });
  add('empty-source', { options: [] });
  add('all-hidden-source', { mask: 0 });
  add('invalid-option-domain', { options: [5, 0xffffffff, 4, 0] });
  add('maximum-capacity', { options: Array.from({ length: 16 }, (_, i) => i % 5),
    constraints: [100, 0, 600, 1] });
  for (const profilePresent of [false, true])
    for (const worldPresent of [false, true])
      add(`presence-${profilePresent}-${worldPresent}`,
        { profilePresent, worldPresent });
  for (const width of [0, 9, 10, 109.99999237060547, 110,
    209.99998474121094, 210, 309.9999694824219, 310, 1000, Infinity, NaN])
    for (const sharedWidth of [90, -1, -0, Infinity, -Infinity, NaN])
      add(`wrapper-${bits(width)}-${bits(sharedWidth)}`, {
        mode: 'group', sharedWidth, constraints: [width, 20, 1000, 1000],
      });
  add('wrapper-empty-source', { mode: 'group', options: [] });
  add('wrapper-hidden-source', { mode: 'group', mask: 0 });
  add('cache-grid-fill');
  add('cache-grid-stale', { options: [], mask: 0, sharedWidth: 1,
    constraints: [1, 1, 1, 1], invalidateGrid: false });
  add('cache-grid-refill', { options: [], mask: 0 });
  add('cache-wrapper-fill', { mode: 'group' });
  const changed = { mode: 'group', sharedWidth: 10, mask: 2,
    constraints: [100, 10, 200, 20] };
  add('cache-wrapper-stale', { ...changed, invalidateGrid: false,
    invalidateGroup: false });
  add('cache-wrapper-only-invalidated', { ...changed, invalidateGrid: false });
  add('cache-grid-only-invalidated', { ...changed, invalidateGroup: false });
  add('cache-both-invalidated', changed);
  return cases;
}

function permits(fixture, option) {
  if (!fixture.profilePresent || !fixture.worldPresent) return false;
  if (fixture.deadline === 'after') return option === 4;
  return option <= 4 && (option === 0
    ? (fixture.mask & 31) !== 0 : (fixture.mask & (1 << option)) !== 0);
}

export async function probeBiomeChoiceGrid() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, functions);
  const module = await WebAssembly.compile(patched.bytes);
  const imports = {};
  const hostCalls = {};
  let e;
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      const name = `${entry.module}.${entry.name}`;
      hostCalls[name] = (hostCalls[name] ?? 0) + 1;
      assert.equal(name, 'a.Ka', `Undeclared grid import ${name}`);
      const [destination, source, length] = args;
      const bytes = new Uint8Array(e.Nf.buffer);
      assert(destination >= 0 && source >= 0 && length >= 0);
      assert(destination + length <= bytes.length && source + length <= bytes.length);
      bytes.copyWithin(destination, source, source + length);
      return 0;
    };
  }
  e = (await WebAssembly.instantiate(module, imports)).exports;
  const bytes = new Uint8Array(e.Nf.buffer);
  const view = new DataView(bytes.buffer);
  const allocate = size => {
    const at = e.Qf(size);
    assert(at > 0 && at + size <= bytes.length);
    bytes.fill(0, at, at + size);
    return at;
  };
  const world = allocate(1024);
  const grid = allocate(original.grid.bytes);
  const group = allocate(original.group.bytes);
  const constraints = allocate(16);
  const result = allocate(24);
  view.setFloat64(world + 536, 100, true);
  view.setUint32(original.owner + 1396, world, true);
  view.setUint32(group + original.group.grid, grid, true);
  bytes[original.profileGuard] = 1;
  bytes[original.profileInitialized] = 1;
  bytes[original.biomeResourcesInitialized] = 1;
  bytes[original.ownerPresent] = 1;
  const readFloats = (at, count) => Array.from({ length: count }, (_, i) => {
    const value = view.getFloat32(at + i * 4, true);
    return Number.isNaN(value) ? 0x7fc00000 : view.getUint32(at + i * 4, true);
  });
  const observations = [];
  const fixtures = biomeChoiceGridCases();
  for (const fixture of fixtures) {
    assert(fixture.options.length <= original.grid.capacity);
    bytes[grid + original.grid.count] = fixture.options.length;
    fixture.options.forEach((option, i) =>
      view.setUint32(grid + original.grid.options + i * original.grid.optionStride,
        option, true));
    fixture.constraints.forEach((value, i) =>
      view.setFloat32(constraints + i * 4, value, true));
    view.setFloat32(original.sharedWidth, fixture.sharedWidth, true);
    bytes[original.biomeMask] = fixture.mask;
    bytes[original.profilePresent] = Number(fixture.profilePresent);
    bytes[original.owner + 12] = Number(fixture.worldPresent);
    bytes[original.lockPresent] = Number(fixture.deadline !== 'absent');
    view.setFloat64(original.lockDeadline,
      { absent: 101, before: 99, equal: 100, after: 101 }[fixture.deadline], true);
    if (fixture.invalidateGrid) bytes[grid + original.grid.valid] = 0;
    if (fixture.invalidateGroup) bytes[group + original.group.valid] = 0;
    e[fixture.mode === 'grid' ? 'observe_biome_grid' : 'observe_biome_group'](
      result, fixture.mode === 'grid' ? grid : group, constraints);
    const rowCount = bytes[grid + original.grid.rowCount];
    const rows = Array.from({ length: rowCount }, (_, i) => {
      const at = grid + original.grid.rows + i * 12;
      return [bytes[at], bytes[at + 1], ...readFloats(at + 4, 2)];
    });
    const cellCount = rows.length ? rows.at(-1)[1] : 0;
    const snapshot = [
      bytes[grid + original.grid.valid], bytes[group + original.group.valid],
      cellCount, rowCount, ...readFloats(result, 6),
      ...readFloats(grid + original.grid.cache, 6),
      ...Array.from({ length: cellCount }, (_, i) =>
        readFloats(grid + original.grid.cache + 24 + i * 40, 10)).flat(),
      ...rows.flat(),
      ...readFloats(group + original.group.cache, 26),
    ];
    observations.push({ name: fixture.name, snapshot });
  }
  for (const at of [world, grid, group, constraints, result]) e.Pf(at);

  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-biome-grid-'));
  let native;
  try {
    const executable = path.join(temporary, 'driver');
    const built = spawnSync(process.env.CXX || 'c++', [
      '-std=c++20', '-O2', '-ffp-contract=off', '-Iclient',
      'client/ui/biome_choice_grid.cpp',
      'tests/client/biome-choice-grid-probe-driver.cpp', '-o', executable,
    ], { cwd: root, encoding: 'utf8' });
    assert.equal(built.status, 0, built.stderr);
    const input = [fixtures.length, ...fixtures.map(fixture => [
      Number(fixture.mode === 'group'), Number(fixture.invalidateGrid),
      Number(fixture.invalidateGroup), bits(fixture.sharedWidth), fixture.options.length,
      ...fixture.options.flatMap(option => [option, Number(permits(fixture, option))]),
      ...fixture.constraints.map(bits),
    ].join(' '))].join('\n');
    native = spawnSync(executable, [], { input, cwd: root,
      encoding: 'utf8', maxBuffer: 8 * 1024 * 1024 });
    assert.equal(native.status, 0, native.stderr);
    const candidate = native.stdout.trim().split('\n').map(line => JSON.parse(line));
    assert.equal(candidate.length, observations.length);
    observations.forEach((observation, index) => {
      assert.deepEqual(candidate[index], observation.snapshot, observation.name);
      observation.exact = true;
    });
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
  return {
    schema: 'world.client-biome-grid-observation/1',
    build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    transformation: patched.transformation,
    probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    candidateSources: Object.fromEntries(await Promise.all([
      'client/ui/biome_choice_grid.hpp',
      'client/ui/biome_choice_grid.cpp',
      'tests/client/biome-choice-grid-probe-driver.cpp',
    ].map(async source => [source, sha256(await fs.readFile(path.join(root, source)))]))),
    functions, hostCalls,
    declaredHostImports: { 'a.Ka': 'original client.js complete-memory copyWithin' },
    caseCount: observations.length, exact: true,
    floatComparison: 'float32 bit patterns; NaN payloads canonicalized, signed zero retained',
    observationFields: [
      'grid-valid, group-valid, cached-cell-count, row-count',
      'returned-size[6], grid-size[6], cells[constraints4+size6], rows[first,end,width,height]',
      'group-size[6], padded-grid[constraints4+size6], spacer[constraints4+size6]',
    ],
    observations,
    limits: [
      'Isolated original measurement, not natural startup or browser rendering.',
      'Profile/owner/resource guards, options and shared measured label width are fixture inputs.',
      'Placement/culling follows static WAT evidence and native unit tests, not original render execution.',
      'No automatic cache invalidation is inferred; callers must invalidate dependent caches.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 || (args.length === 2 && args[0] === '--out' && args[1]),
    'Usage: node tools/client/recovery/biome-choice-grid-probe.mjs [--out report.json]');
  const report = await probeBiomeChoiceGrid();
  if (args.length) {
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`);
  }
  console.log(`Compared ${report.caseCount} original/candidate biome grid cases exactly.`);
}
