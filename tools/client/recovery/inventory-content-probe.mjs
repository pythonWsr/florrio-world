import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';

import { addFunctionExports } from './original-runner.mjs';
import { openAccountTextOriginal } from './account-text-probe.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = ['client/ui/inventory_content.cpp', 'client/ui/inventory_owned_types.cpp'];

function execute(command, args, env, input) {
  const run = spawnSync(command, args, {
    cwd: root, env, input, encoding: 'utf8', maxBuffer: 64 * 1024 * 1024,
  });
  assert.equal(run.status, 0, run.stderr || run.error?.message);
  assert.equal(run.stderr, '');
  return run.stdout;
}

function scenarios() {
  const frames = [];
  const add = (name, entries, present = true) => frames.push({
    name, present, entries,
    marker: String(0x3fe8000000000000n + BigInt(frames.length + 1) * 0x100000n),
  });
  add('absent-initial', [[1, 0, 1]], false);
  add('empty-initial', []);
  add('sparse-initial', [[1, 0, 1], [3, 9, 1], [5, 5, 1], [118, 8, 1]]);
  add('absent-keeps-every-node', [], false);
  add('empty-keeps-every-node', []);
  add('equal-keys-keep-scale', [[1, 0, 2], [3, 9, 0x80000000], [5, 5, 1], [118, 8, 1]]);
  add('interior-key-insertion', [[1, 0, 1], [2, 0, 1], [3, 9, 1], [6, 5, 1]]);
  add('one-key-removes-predecessors-not-successors', [[6, 5, 1]]);
  add('all-types-and-rarities', Array.from({ length: 1190 }, (_, index) =>
    [Math.floor(index / 10), index % 10, 1]));
  add('one-type-all-rarities', Array.from({ length: 10 }, (_, rarity) => [59, rarity, 1]));
  add('empty-after-dense', []);
  add('all-types-one-rarity', Array.from({ length: 118 }, (_, index) =>
    [index + 1, 3, 1]));
  let seed = 0x52618cae;
  const random = () => (seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0);
  for (let frame = 0; frame < 12; ++frame) {
    const entries = Array.from({ length: 64 }, () =>
      [1 + random() % 118, random() % 10, [1, 0x80000000, 0xffffffff][random() % 3]]);
    add(`mixed-${frame}`, entries, frame % 5 !== 4);
  }
  add('type-zero-only-is-excluded', Array.from({ length: 10 }, (_, rarity) => [0, rarity, 1]));
  add('maximum-type-final', [[118, 9, 1]]);
  return frames;
}

export async function probeInventoryContent({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = addFunctionExports(wasm, { observe_assign: 415, observe_content: 2227 });
  const module = await WebAssembly.compile(patched.bytes);
  const frames = scenarios();
  const observations = [], calls = [], inputs = [];
  const ascending = Array.from({ length: 118 }, (_, index) => index + 1);
  for (const [orderName, order] of [
    ['ascending', ascending], ['descending', [...ascending].reverse()],
    ['permuted', [...ascending].sort((a, b) => (a * 71 % 119) - (b * 71 % 119))],
  ]) {
    const original = await openAccountTextOriginal(module, 'en-US');
    const { e, heap, view, get, allocate } = original;
    heap()[5721064] = 1;
    heap()[5721185] = 1;
    heap()[5721048] = 0;
    heap()[5721065] = 118;
    heap().set(order, 5721066);
    heap()[5708536] = 1;
    for (const [rank, type] of order.entries())
      view().setUint32(5708060 + type * 4, rank, true);
    const owner = allocate(80), rarityStore = allocate(3000), typeStore = allocate(64);
    view().setUint32(owner + 16, rarityStore, true);
    view().setUint32(owner + 20, typeStore, true);
    heap()[rarityStore] = 10;
    for (let index = 0; index < 10; ++index) {
      const group = rarityStore + 4 + index * 256;
      heap()[group + 68] = 9 - index;
      heap()[group + 69] = 9 - index;
      view().setUint32(group + 72, 4521304, true);
      view().setUint32(group + 76, 4521304, true);
    }
    view().setUint32(typeStore, 4521312, true);
    view().setUint32(typeStore + 4, 4521312, true);
    const tree = (store, stride, children) => {
      const values = [];
      const visit = node => {
        const count = heap()[node + 6], leaf = heap()[node + 7] !== 0;
        assert(count <= 3, 'Observed original btree capacity');
        for (let index = 0; index < count; ++index) {
          if (!leaf) visit(get(node + children + index * 4));
          values.push(node + 8 + index * stride);
        }
        if (!leaf) visit(get(node + children + count * 4));
      };
      visit(get(store));
      assert.equal(values.length, get(store + 8));
      return values;
    };
    const inspectCell = (at, marker) => {
      const type = heap()[at], rarity = heap()[at + 1], stacked = heap()[at + 26];
      const bits = view().getBigUint64(at + 944, true);
      view().setBigUint64(at + 944, BigInt(marker) + BigInt(type * 10 + rarity), true);
      return [type, rarity, stacked, String(bits)];
    };
    inputs.push(`${frames.length}\n${order.join(' ')}\n`);
    for (const frame of frames) {
      const quantities = Array(1190).fill(0);
      for (const [type, rarity, count] of frame.entries) quantities[type * 10 + rarity] = count;
      heap()[5662544] = Number(frame.present);
      for (const [index, quantity] of quantities.entries())
        view().setUint32(5650824 + index * 4, quantity, true);
      e.observe_content(owner);
      const rarities = Array.from({ length: 10 }, (_, index) =>
        tree(rarityStore + 4 + index * 256 + 72, 960, 2888)
          .map(at => inspectCell(at + 8, frame.marker)));
      const types = tree(typeStore, 9536, 28616).map(at => [
        heap()[at], Array.from({ length: 10 }, (_, index) =>
          inspectCell(at + 16 + index * 952, frame.marker)),
      ]);
      observations.push({ order: orderName, frame: frame.name, expected: { rarities, types } });
      inputs.push(`${Number(frame.present)} ${frame.marker} ${quantities.join(' ')}\n`);
    }
    calls.push({ order: orderName, calls: original.calls });
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-inventory-content-'));
  const driver = 'tests/client/inventory-content-probe-driver.cpp';
  try {
    const env = { ...process.env };
    if (sdk) {
      env.EM_CACHE ??= path.join(root, 'build/client/emscripten-cache');
      env.EM_FROZEN_CACHE ??= '1';
    }
    const compiler = sdk ?? process.env.CXX ?? 'c++';
    const version = execute(compiler, ['--version'], env).trim();
    const toolchain = sdk ? await verifyProbeSdk(compiler, version, env) : null;
    const executable = path.join(temporary, sdk ? 'candidate.cjs' : 'candidate');
    execute(compiler, ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
      '-fno-exceptions', '-fno-rtti', '-Iclient', driver, ...sources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const output = execute(sdk ? process.execPath : executable, sdk ? [executable] : [],
      env, inputs.join('')).trimEnd().split('\n').map(line => JSON.parse(line));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, observation] of observations.entries()) {
      observation.candidate = output[index];
      observation.matches = isDeepStrictEqual(observation.expected, observation.candidate);
      if (!observation.matches) mismatches.push(index);
    }
    return {
      schema: 'client.inventory-content-differential/1', build: BUILD,
      evidenceKind: 'local-original-wasm-execution-not-REA-Evidence',
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion: version, toolchain, frames, observations, originalCalls: calls,
      mismatches,
      candidateSources: await Promise.all([
        ...sources, 'client/ui/inventory_content.hpp', driver,
        'tools/client/recovery/inventory-content-probe.mjs',
      ].map(async file => ({ path: file,
        sha256: sha256(await fs.readFile(path.join(root, file))) }))),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Whole f2227 executes unchanged with declared initialized stores, profile presence, raw quantities and immutable type order.',
        'Native btree storage is inspected only in this analysis tool; candidate ownership uses typed unique_ptr containers.',
        'Cell descriptor, stacked flag and persistent double scale are compared, not all child renderer/controller members.',
        'Scale markers are synthetic inputs to verify retained-state behavior across insertion, deletion and btree rebalancing.',
        'Measurement caches, input deregistration effects, complete cell rendering and the natural Inventory page remain unaccepted.',
        'No server implementation, external request, authorization or gameplay supplies semantics.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeInventoryContent({
    sdk: process.argv.includes('--emscripten') ? process.env.EMXX ?? 'em++' : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(path.resolve(process.argv[2]), `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`${report.observations.length} frames; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
