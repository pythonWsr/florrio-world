import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

import { openOriginal } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/inventory-owned-types-probe-driver.cpp';
const quantityCount = 119 * 10;

function execute(command, arguments_, input = undefined, env = process.env) {
  const result = spawnSync(command, arguments_, {
    cwd: root, input, env, encoding: 'utf8', maxBuffer: 16 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function encodeQuantities(quantities) {
  assert.equal(quantities.length, quantityCount);
  const bytes = Buffer.alloc(quantityCount * 4);
  quantities.forEach((value, index) => bytes.writeUInt32LE(value >>> 0, index * 4));
  return bytes.toString('hex');
}

function makeQuantities() {
  return new Uint32Array(quantityCount);
}

function setQuantity(quantities, type, rarity, value) {
  assert(type >= 0 && type < 119);
  assert(rarity >= 0 && rarity < 10);
  quantities[type * 10 + rarity] = value >>> 0;
}

function cases(sortedTypes) {
  assert.equal(sortedTypes.length, 118);
  const rows = [];
  const add = (name, cursor, edits) => {
    const quantities = makeQuantities();
    for (const [type, rarity, value] of edits) setQuantity(quantities, type, rarity, value);
    rows.push({ name, cursor, quantities });
  };

  add('empty-from-zero', 0, []);
  add('empty-from-middle', 37, []);
  add('empty-from-last', 118, []);
  add('type-zero-is-not-legal', 0, [[0, 0, 1], [0, 9, 0xffffffff]]);
  add('first-sorted-type-each-rarity', 0,
    Array.from({ length: 10 }, (_, rarity) => [sortedTypes[0], rarity, 1]));
  for (let rarity = 0; rarity < 10; ++rarity)
    add(`single-rarity-${rarity}`, 0, [[sortedTypes[67], rarity, 1]]);
  add('middle-sorted-type', 0, [[sortedTypes[59], 4, 1]]);
  add('last-sorted-type', 0, [[sortedTypes[117], 9, 1]]);
  add('skip-current-to-later', 12, [[sortedTypes[12], 0, 0], [sortedTypes[13], 0, 7]]);
  add('current-is-owned', 12, [[sortedTypes[12], 0, 7], [sortedTypes[13], 0, 9]]);
  add('nonzero-high-bit', 0, [[sortedTypes[41], 6, 0x80000000]]);
  add('nonzero-maximum', 0, [[sortedTypes[83], 1, 0xffffffff]]);
  add('multiple-rarities-same-type', 0, [[sortedTypes[22], 0, 1], [sortedTypes[22], 9, 2]]);
  add('multiple-types', 0, [[sortedTypes[4], 1, 1], [sortedTypes[17], 2, 1],
    [sortedTypes[99], 3, 1]]);
  add('cursor-before-owned', 4, [[sortedTypes[4], 0, 1]]);
  add('cursor-after-owned', 5, [[sortedTypes[4], 0, 1]]);
  add('all-types', 0, sortedTypes.map((type, index) => [type, index % 10, index + 1]));
  for (let cursor = 0; cursor <= sortedTypes.length; ++cursor)
    add(`every-cursor-${cursor}`, cursor, [
      [sortedTypes[0], 0, 1], [sortedTypes[27], 5, 2],
      [sortedTypes[72], 9, 3], [sortedTypes[117], 1, 4],
    ]);
  return rows;
}

function readU32(view, pointer) {
  return view.getUint32(pointer, true);
}

async function observeOriginal(orderName, sortedTypes) {
  assert.equal(new Set(sortedTypes).size, 118);
  assert(sortedTypes.every(type => type >= 1 && type <= 118));
  const original = await openOriginal({ observe_inventory_owned_type: 833 });
  const exports = original.instance.exports;
  const heap = new Uint8Array(exports.Nf.buffer);
  const view = new DataView(heap.buffer);
  const allocate = size => {
    const pointer = exports.Qf(size);
    assert(pointer > 0 && pointer + size <= heap.length);
    heap.fill(0, pointer, pointer + size);
    return pointer;
  };
  const profile = allocate(96 + quantityCount * 4 + 64);
  const cursor = allocate(8);
  const sortedAddresses = { count: 5721065, values: 5721066 };
  const observations = [];
  const originalCases = cases(sortedTypes);
  // f462/f_uq's already-sorted cache is a fixture input, not a JS sort oracle.
  // The unchanged f833 calls unchanged f462 while its localization sort is clean.
  heap[5721048] = 0;
  heap[5721064] = 1;
  heap[5721185] = 1;
  heap[sortedAddresses.count] = sortedTypes.length;
  heap.set(sortedTypes, sortedAddresses.values);

  for (const item of originalCases) {
    heap.fill(0, profile, profile + 96 + quantityCount * 4 + 64);
    item.quantities.forEach((value, index) =>
      view.setUint32(profile + 96 + index * 4, value, true));
    view.setUint32(cursor, profile, true);
    view.setUint32(cursor + 4, item.cursor, true);
    const before = heap.slice(profile, profile + 96 + quantityCount * 4 + 64);
    assert.equal(exports.observe_inventory_owned_type(cursor), cursor);
    assert.equal(readU32(view, cursor), profile);
    assert.deepEqual(heap.subarray(profile, profile + before.length), before);
    assert.equal(heap[5721048], 0);
    const output = readU32(view, cursor + 4);
    observations.push({
      name: `${orderName}/${item.name}`,
      cursor: item.cursor,
      output,
      quantitiesHex: encodeQuantities(item.quantities),
    });
  }

  const sortedCount = heap[sortedAddresses.count];
  assert.equal(sortedCount, 118);
  const extractedSorted = Array.from(heap.subarray(sortedAddresses.values,
    sortedAddresses.values + sortedCount));
  assert.deepEqual(extractedSorted, sortedTypes);
  assert(original.transformation.codeAndDataUnchanged);
  assert.deepEqual(original.hostCalls, []);
  exports.Pf(cursor);
  exports.Pf(profile);
  return {
    build: BUILD,
    originalSha256: ORIGINAL_SHA,
    transformation: original.transformation,
    orderName,
    sortedTypes: extractedSorted,
    observations,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
  };
}

function candidateInput(original) {
  return original.observations.map(item => {
    const bytes = Buffer.from(item.quantitiesHex, 'hex');
    const quantities = Array.from({ length: quantityCount }, (_, index) =>
      bytes.readUInt32LE(index * 4));
    return [item.cursor, ...original.sortedTypes, ...quantities].join(' ');
  }).join('\n') + '\n';
}

export async function probeInventoryOwnedTypes({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize), 'Sanitizer mode uses the native toolchain');
  const ascending = Array.from({ length: 118 }, (_, index) => index + 1);
  const originals = [];
  for (const [name, sorted] of [
    ['ascending', ascending],
    ['descending', [...ascending].reverse()],
    ['permuted', ascending.map((_, index) => (index * 37) % 118 + 1)],
  ]) originals.push(await observeOriginal(name, sorted));
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-inventory-owned-types-'));
  try {
    const executable = path.join(temporary, sdk ? 'candidate.mjs' : 'candidate');
    const compiler = sdk ?? process.env.CXX ?? 'c++';
    const options = [
      '-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', driver, 'client/ui/inventory_owned_types.cpp', '-o', executable,
    ];
    const environment = { ...process.env };
    if (sdk) {
      environment.EM_CACHE ??= path.join(root, 'build/client/emscripten-cache');
      environment.EM_FROZEN_CACHE ??= '1';
      options.push('-fno-exceptions', '-fno-rtti', '-sENVIRONMENT=node',
        '-sSTACK_SIZE=1048576', '-sSTACK_OVERFLOW_CHECK=2',
        '-sINITIAL_MEMORY=16777216', '-sALLOW_MEMORY_GROWTH=1');
    }
    if (sanitize)
      options.push('-fsanitize=address,undefined', '-fno-omit-frame-pointer');
    const compilerVersion = execute(compiler, ['--version'], undefined, environment).trim();
    const toolchain = sdk ? await verifyProbeSdk(compiler, compilerVersion, environment) : null;
    execute(compiler, options, undefined, environment);
    const input = originals.map(candidateInput).join('');
    const output = sdk
      ? execute(process.execPath, ['--input-type=module', '-e',
        `import Module from ${JSON.stringify(pathToFileURL(executable).href)}; await Module();`],
      input, environment)
      : execute(executable, [], input, environment);
    const lines = output.trimEnd().split('\n');
    const expectedObservations = originals.flatMap(original => original.observations);
    assert.equal(lines.length, expectedObservations.length);
    const mismatches = [];
    const observations = expectedObservations.map((expected, index) => {
      const candidate = Number(lines[index]);
      const expectedPosition = expected.output - 1;
      const matches = candidate === expectedPosition;
      if (!matches) mismatches.push({
        index, name: expected.name, cursor: expected.cursor,
        expected: expectedPosition, candidate,
      });
      return {
        name: expected.name, cursor: expected.cursor,
        quantitiesSha256: sha256(Buffer.from(expected.quantitiesHex, 'hex')),
        originalPosition: expected.output, expectedPosition, candidate, matches,
      };
    });
    return {
      schema: 'client.inventory-owned-types-differential/1',
      build: BUILD,
      originalSha256: ORIGINAL_SHA,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-address-undefined-sanitizers' : 'native',
      compilerVersion,
      toolchain,
      transformation: originals[0].transformation,
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all([
        driver, 'client/ui/inventory_owned_types.hpp', 'client/ui/inventory_owned_types.cpp',
      ].map(async source => ({
        path: source,
        sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      orders: originals.map(original => ({
        name: original.orderName, sortedTypes: original.sortedTypes,
      })),
      comparison: {
        originalFunction: 833,
        unchangedDependency: 462,
        originalCursorMapping: 'candidate input is original cursor; candidate output is original output minus one',
        endSentinel: 118,
        quantities: '119 actual type IDs, each with exactly ten uint32 cells',
        preconditions: '118 unique sorted type IDs in [1,118]; cursor in [0,118]',
      },
      observations,
      mismatches,
      result: mismatches.length ? 'mismatched' : 'differential-passed',
      limitations: [
        'The original probe seeds f462 sorting cache and the owned quantity table consumed by f833.',
        'Localized petal-name sorting and invalidation are not accepted by this probe.',
        'Controller/world used-count logic in f581 is intentionally outside this typed boundary.',
        'Rendering, item ownership lifetime, drag operations and natural homepage entry remain outside this probe.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] &&
    path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const arguments_ = process.argv.slice(2);
  let output, sdk = null, sanitize = false;
  for (let index = 0; index < arguments_.length; ++index) {
    const option = arguments_[index];
    if (option === '--out') output = arguments_[++index];
    else if (option === '--sdk') sdk = arguments_[++index];
    else if (option === '--sanitize') sanitize = true;
    else assert.fail(`Unknown option ${option}`);
  }
  assert(output, 'Expected --out <new-file> [--sdk <em++> | --sanitize]');
  const result = await probeInventoryOwnedTypes({ sdk, sanitize });
  await fs.mkdir(path.dirname(path.resolve(output)), { recursive: true });
  await fs.writeFile(path.resolve(output), `${JSON.stringify(result, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${result.observations.length} owned-type cases; ${result.mismatches.length} mismatches.`);
  if (result.mismatches.length) process.exitCode = 1;
}
