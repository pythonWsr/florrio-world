import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

import { addFunctionExports, openOriginal } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = [
  'tests/client/inventory-used-quantities-probe-driver.cpp',
  'client/ui/inventory_used_quantities.cpp',
];

function execute(command, args, input, env = process.env, stdin) {
  const result = spawnSync(command, args, {
    cwd: root, input, env, encoding: 'utf8', maxBuffer: 32 * 1024 * 1024,
    ...(stdin === undefined ? {} : { stdio: [stdin, 'pipe', 'pipe'] }),
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function player(flags = 0, sixth = false) {
  return { flags, sixth, equipment: Array.from({ length: 20 }, () => [0, 0]) };
}

function encodePlayer(value) {
  return [Number(value.sixth), ...[1, 2, 4, 8].map(bit => Number(!!(value.flags & bit))),
    ...value.equipment.flat()];
}

function encodeCase(item) {
  if (item.operation === 'E')
    return ['E', ...encodePlayer(item.player), item.index].join(' ');
  return ['C', ...item.query.map(value => value & 255), item.controllers.length,
    ...item.controllers.flatMap(({ descriptor, tag }) =>
      [...descriptor, tag === 255 ? 2 : Number(tag >= 2)]),
    Number(item.world !== null), Number(!!item.world?.active),
    Number(!!item.world?.reference), item.world?.players.length ?? 0,
    ...item.world?.players.flatMap(value =>
      value ? [1, ...encodePlayer(value)] : [0]) ?? []].join(' ');
}

function scenarios() {
  const cases = [];
  const effective = (name, value, index) =>
    cases.push({ name, operation: 'E', player: value, index });
  const count = (name, query, controllers = [], world = null) =>
    cases.push({ name, operation: 'C', query, controllers, world });
  for (const flags of [0, 1, 2, 4, 8, 15]) {
    for (const sixth of [false, true]) {
      const value = player(flags, sixth);
      value.equipment = value.equipment.map((_, index) =>
        [index % 3 ? 93 : index + 1, index % 10]);
      for (const index of [...Array.from({ length: 22 }, (_, i) => i), 0xffffffff])
        effective(`slots-${flags}-${Number(sixth)}-index-${index}`, value, index);
    }
  }
  for (const predecessor of Array.from({ length: 256 }, (_, i) => i)) {
    for (const flags of [0, 1, 2, 4, 8]) {
      const value = player(flags);
      value.equipment.forEach(pair => { pair[0] = predecessor; pair[1] = 3; });
      value.equipment[0] = [93, 9];
      value.equipment[2] = [93, 7];
      effective(`predecessor-${predecessor}-flags-${flags}-wrap`, value, 0);
      effective(`predecessor-${predecessor}-flags-${flags}-linear`, value, 2);
    }
  }
  for (let tag = 0; tag < 9; ++tag) {
    for (const descriptor of [[1, 2], [1, 3], [2, 2], [0, 0], [255, 255]])
      count(`controller-${tag}-${descriptor.join('-')}`, [1, 2], [
        { descriptor, tag },
      ]);
  }
  count('unmatched-unavailable-controller', [1, 2], [
    { descriptor: [2, 2], tag: 255 },
  ]);
  const reservations = Array.from({ length: 9 }, (_, tag) =>
    ({ descriptor: [1, 2], tag }));
  const sample = player();
  sample.equipment = sample.equipment.map((_, index) =>
    [index % 4 ? 93 : 1, index % 10]);
  for (const active of [false, true])
    for (const reference of [false, true])
      count(`world-gates-${active}-${reference}`, [1, 2], reservations,
        { active, reference, players: [sample, null, sample] });
  count('empty-active-world', [1, 2], reservations,
    { active: true, reference: true, players: [] });
  count('null-active-players', [1, 2], reservations,
    { active: true, reference: true, players: [null, null] });

  let seed = 0x915268ae;
  const random = () => (seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0);
  for (let frame = 0; frame < 32; ++frame) {
    const players = Array.from({ length: 5 }, (_, index) => {
      if (index === 1) return null;
      const value = player(frame % 16, !!(frame & 16));
      value.equipment = value.equipment.map(() => {
        const type = [0, 1, 80, 93, 103, 108, 115, 118, 119, 255][random() % 10];
        return [type, random() % 10];
      });
      return value;
    });
    const controllers = Array.from({ length: 18 }, () => ({
      descriptor: [random() % 119, random() % 10], tag: random() % 9,
    }));
    const world = { active: true, reference: true, players };
    const queries = new Set(['0:0', '0:9', '93:0', '93:9', '255:9']);
    for (const value of players.filter(Boolean))
      for (const [type, rarity] of value.equipment) queries.add(`${type}:${rarity}`);
    for (const { descriptor } of controllers) queries.add(descriptor.join(':'));
    for (const query of queries)
      count(`mixed-${frame}-${query}`, query.split(':').map(Number),
        controllers, world);
  }
  for (let type = 0; type < 119; ++type)
    for (let rarity = 0; rarity < 10; ++rarity)
      count(`all-legal-pairs-${type}-${rarity}`, [type, rarity], reservations,
        { active: true, reference: true, players: [sample, null, sample] });
  count('arguments-truncate-to-bytes', [0x12340001, 0x98760002], reservations);
  return cases;
}

async function observeOriginal(cases) {
  const original = await openOriginal({
    inventory_used: 581, effective_equipment: 1080, initialize_petal_metadata: 429,
  });
  const exports = original.instance.exports;
  const heap = new Uint8Array(exports.Nf.buffer);
  const view = new DataView(heap.buffer);
  const allocations = [];
  const allocate = size => {
    const pointer = exports.Qf(size);
    assert(pointer > 0 && pointer + size <= heap.length);
    heap.fill(0, pointer, pointer + size);
    allocations.push(pointer);
    return pointer;
  };
  const controllerData = allocate(384 * 32);
  const world = allocate(96);
  const reference = allocate(4);
  const players = allocate(12 * 8);
  const playerObjects = Array.from({ length: 8 }, () => allocate(72));
  const equipmentObjects = Array.from({ length: 8 }, () => allocate(96));
  const output = allocate(4);
  exports.initialize_petal_metadata();
  const metadata = Array.from({ length: 119 }, (_, type) =>
    heap[5716280 + type * 40]);
  assert.deepEqual(metadata.flatMap((value, type) => value ? [] : [type]),
    [80, 93, 103, 108, 115]);
  const writePlayer = (pointer, value) => {
    heap.fill(0, pointer, pointer + 96);
    heap[pointer + 33] = value.sixth ? 128 : 0;
    heap[pointer + 34] = value.flags;
    for (const [index, pair] of value.equipment.entries())
      heap.set(pair, pointer + 52 + index * 2);
  };
  const observations = cases.map(item => {
    let result;
    if (item.operation === 'E') {
      writePlayer(equipmentObjects[0], item.player);
      heap.fill(0xcc, output, output + 4);
      exports.effective_equipment(output, equipmentObjects[0], item.index);
      result = `${heap[output]} ${heap[output + 1]}`;
    } else {
      heap.fill(0, controllerData, controllerData + 384 * 32);
      assert(item.controllers.length <= 32);
      item.controllers.forEach(({ descriptor, tag }, index) => {
        const pointer = controllerData + 384 * index;
        heap.set(descriptor, pointer);
        heap[pointer + 376] = tag;
      });
      view.setUint32(5189044, item.controllers.length, true);
      view.setUint32(5189052, controllerData, true);
      heap[5440332] = Number(!!item.world?.active);
      view.setUint32(5440920, Number(!!item.world?.reference), true);
      view.setUint32(5440928, reference, true);
      view.setUint32(reference, item.world ? world : 0, true);
      view.setUint32(world + 80, item.world?.players.length ?? 0, true);
      view.setUint32(world + 88, players, true);
      assert((item.world?.players.length ?? 0) <= 8);
      item.world?.players.forEach((value, index) => {
        view.setUint32(players + index * 12, value ? playerObjects[index] : 0, true);
        if (value) {
          writePlayer(equipmentObjects[index], value);
          view.setUint32(playerObjects[index] + 68, equipmentObjects[index], true);
        }
      });
      result = String(exports.inventory_used(...item.query) >>> 0);
    }
    return { name: item.name, operation: item.operation, original: result };
  });
  assert.deepEqual(original.hostCalls, []);
  allocations.reverse().forEach(pointer => exports.Pf(pointer));
  return {
    observations, transformation: original.transformation,
    metadata: { values: metadata, sha256: sha256(Buffer.from(metadata)) },
  };
}

async function observeFatalBoundary() {
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = addFunctionExports(wasm, { inventory_used: 581 });
  const module = await WebAssembly.compile(patched.bytes), imports = {}, calls = [];
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      calls.push([entry.module, entry.name, ...args]);
      assert.equal(`${entry.module}.${entry.name}`, 'a.b',
        'Only the original abort import is declared for this fatal observation');
      // Return from the test host so the following original unreachable is seen.
    };
  }
  const { exports: e } = await WebAssembly.instantiate(module, imports);
  const heap = new Uint8Array(e.Nf.buffer), view = new DataView(heap.buffer);
  const controller = e.Qf(384);
  assert(controller > 0 && controller + 384 <= heap.length);
  heap.fill(0, controller, controller + 384);
  heap.set([1, 2], controller);
  heap[controller + 376] = 255;
  view.setUint32(5189044, 1, true);
  view.setUint32(5189052, controller, true);
  let trapped = false;
  try { e.inventory_used(1, 2); }
  catch (error) {
    assert(error instanceof WebAssembly.RuntimeError);
    assert.match(error.message, /unreachable/);
    trapped = true;
  }
  assert(trapped, 'Matching unavailable original reservation must not return');
  assert.deepEqual(calls, [['a', 'b']]);
  return { transformation: patched.transformation, abortCalls: calls,
    wasmUnreachable: true,
    hostBoundary: 'original abort import returns only in this test to observe the following unreachable' };
}

export async function probeInventoryUsedQuantities({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const cases = scenarios();
  const original = await observeOriginal(cases);
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-inventory-used-'));
  try {
    const executable = path.join(temporary, sdk ? 'candidate.mjs' : 'candidate');
    const compiler = sdk ?? process.env.CXX ?? 'c++';
    const env = { ...process.env };
    const options = ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', ...sources, '-o', executable];
    if (sdk) {
      env.EM_CACHE ??= path.join(root, 'build/client/emscripten-cache');
      env.EM_FROZEN_CACHE ??= '1';
      options.push('-fno-exceptions', '-fno-rtti', '-sENVIRONMENT=node',
        '-sSTACK_SIZE=1048576', '-sSTACK_OVERFLOW_CHECK=2',
        '-sINITIAL_MEMORY=16777216', '-sALLOW_MEMORY_GROWTH=1');
    }
    if (sanitize) options.push('-fsanitize=address,undefined', '-fno-omit-frame-pointer');
    const compilerVersion = execute(compiler, ['--version'], undefined, env).trim();
    const toolchain = sdk ? await verifyProbeSdk(compiler, compilerVersion, env) : null;
    execute(compiler, options, undefined, env);
    const input = `${cases.map(encodeCase).join('\n')}\n`;
    // SDK synchronous stdin must not interpret a temporarily empty pipe as EOF.
    const inputPath = path.join(temporary, 'cases.txt');
    await fs.writeFile(inputPath, input);
    const inputFile = await fs.open(inputPath, 'r');
    let output;
    try {
      output = sdk
        ? execute(process.execPath, ['--input-type=module', '-e',
          `import Module from ${JSON.stringify(pathToFileURL(executable).href)}; await Module();`],
        undefined, env, inputFile.fd)
        : execute(executable, [], undefined, env, inputFile.fd);
    } finally {
      await inputFile.close();
    }
    const lines = output.trimEnd().split('\n');
    assert.equal(lines.length, original.observations.length);
    const observations = original.observations.map((item, index) => ({
      ...item, candidate: lines[index], matches: item.original === lines[index],
    }));
    const mismatches = observations.filter(item => !item.matches);
    const fatalOriginal = await observeFatalBoundary();
    const fatalInput = `${encodeCase({
      operation: 'C', query: [1, 2],
      controllers: [{ descriptor: [1, 2], tag: 255 }], world: null,
    })}\n`;
    const fatal = spawnSync(sdk ? process.execPath : executable,
      sdk ? ['--input-type=module', '-e',
        `import Module from ${JSON.stringify(pathToFileURL(executable).href)}; await Module();`]
        : [],
      { cwd: root, env, input: fatalInput, encoding: 'utf8', maxBuffer: 1024 * 1024 });
    assert(!fatal.error, fatal.error?.message);
    assert(fatal.signal || fatal.status !== 0,
      'Matching unavailable candidate reservation must not return');
    assert.equal(fatal.stdout, '');
    if (sdk) assert.match(fatal.stderr, /(?:RuntimeError|unreachable)/);
    return {
      schema: 'client.inventory-used-quantities-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-address-undefined-sanitizers' : 'native',
      compilerVersion, toolchain, transformation: original.transformation,
      metadata: original.metadata,
      casesSha256: sha256(Buffer.from(JSON.stringify(cases))),
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all([
        ...sources, 'client/ui/inventory_used_quantities.hpp',
      ].map(async source => ({ path: source,
        sha256: sha256(await fs.readFile(path.join(root, source))) }))),
      comparison: {
        wholeFunctions: [581, 1080],
        unchangedDependency: 429,
        reservationTags: '0/1 not_reserved; 2..8 reserved; unmatched 255 ignored',
        equipment: 'all twenty raw pairs; world scans twice dynamic primary capacity',
        query: 'original arguments narrow to low bytes; candidate receives typed uint8 pair',
      },
      observations, mismatches,
      fatalBoundary: { original: fatalOriginal,
        candidate: { status: fatal.status, signal: fatal.signal,
          stderr: fatal.stderr, noResult: true } },
      result: mismatches.length ? 'mismatched' : 'differential-passed',
      limitations: [
        'Controller state producers and reservation lifetimes are outside this counting boundary.',
        'The fatal probe checks nonreturn/abort-unreachable, not identical browser crash presentation or native signal identity.',
        'No Inventory page, equip action, rendering or original authorization acceptance is claimed.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  let output, sdk = null, sanitize = false;
  const args = process.argv.slice(2);
  for (let index = 0; index < args.length; ++index) {
    if (args[index] === '--out') output = args[++index];
    else if (args[index] === '--sdk') sdk = args[++index];
    else if (args[index] === '--sanitize') sanitize = true;
    else assert.fail(`Unknown option ${args[index]}`);
  }
  assert(output, 'Expected --out <new-file> [--sdk <em++> | --sanitize]');
  const result = await probeInventoryUsedQuantities({ sdk, sanitize });
  await fs.mkdir(path.dirname(path.resolve(output)), { recursive: true });
  await fs.writeFile(path.resolve(output), `${JSON.stringify(result, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${result.observations.length} Inventory usage cases; ${result.mismatches.length} mismatches.`);
  if (result.mismatches.length) process.exitCode = 1;
}
