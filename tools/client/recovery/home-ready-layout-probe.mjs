import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { addFunctionExports } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const bits = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
};
const range = (width, height) => [width, height, width, height, width, height];
const functions = {
  observe_primary: 2011, observe_composite: 2012, observe_snprintf: 440,
};
const original = Object.freeze({
  profilePresent: 5662544, profileGuard: 5662552, profileInitialized: 5662553,
  nickname: 5650760, nicknameLength: 5650771,
  guestOverrideFirst: 5662361, guestOverrideSecond: 5662362,
  level: 5662388, biomeMask: 5661164, lockDeadline: 5661288,
  lockPresent: 5661296, biomeResourcesInitialized: 6474500,
  ownerPresent: 5440332, owner: 5440336,
});

export function homeReadyLayoutCases() {
  const rows = [];
  const add = (name, operation, extra = {}) => rows.push({
    name, operation, constraints: [20, 10, 640, 720],
    nickname: [100, 32, 0.12], toggle: [150, 50], presence: 0,
    children: [range(400, 90), range(250, 22.4), range(500, 42.4)],
    ...extra,
  });
  for (const constraints of [
    [0, 0, 0, 0], [20, 10, 640, 720], [640, 720, 20, 10],
    [-100, -100, -1, -1], [65, 130, 65, 130],
    [Infinity, Infinity, Infinity, Infinity],
  ]) {
    for (const width of [0, 0.5, 100, 123.125, 500]) {
      for (const outline of [0, 0.12, 0.5, -1, Infinity, NaN]) {
        add(`primary-${rows.length}`, 'primary', {
          constraints, nickname: [width, 99, outline],
        });
      }
    }
  }
  for (const toggle of [[0, 0], [150, 44], [150, 50], [123.5, 64], [-20, -1]]) {
    add(`primary-toggle-${rows.length}`, 'primary', { toggle });
  }
  for (const presence of [0, 1, 2, 4, 5, 6]) {
    for (const constraints of [
      [0, 0, 0, 0], [20, 10, 640, 720], [640, 720, 20, 10],
      [600, 900, 800, 1200],
    ]) {
      add(`composite-${rows.length}`, 'composite', { presence, constraints,
        children: [range(400, 90), [200, 20, 220, 22, 240, 24],
          [500, 42, 520, 44, 540, 46]] });
    }
  }
  for (const value of [0, 0.5, 40, 44.8, 50, 100, 500]) {
    add(`composite-varying-children-${value}`, 'composite', {
      presence: 5, children: [range(value, value), range(value, value), range(value, value)],
    });
  }
  for (const presence of [1, 2, 4, 5, 6]) {
    for (const value of [NaN, Infinity, -Infinity, -0, -50]) {
      add(`composite-special-${rows.length}`, 'composite', {
        presence, children: [range(value, value), range(value, value),
          range(value, value)],
      });
    }
  }
  return rows;
}

async function originalResults(rows) {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, functions);
  const module = await WebAssembly.compile(patched.bytes);
  let exports, bytes, view, copies = 0;
  const imports = {};
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      const name = `${entry.module}.${entry.name}`;
      assert.equal(name, 'a.Ka', `Unexpected Ready measurement import ${name}`);
      const [destination, source, length] = args;
      assert(destination >= 0 && source >= 0 && length >= 0);
      assert(destination + length <= bytes.length && source + length <= bytes.length);
      bytes.copyWithin(destination, source, source + length);
      ++copies;
      return 0;
    };
  }
  exports = (await WebAssembly.instantiate(module, imports)).exports;
  bytes = new Uint8Array(exports.Nf.buffer);
  view = new DataView(bytes.buffer);
  const allocate = size => {
    const at = exports.Qf(size);
    assert(at > 0 && at + size <= bytes.length);
    bytes.fill(0, at, at + size);
    return at;
  };
  const object = allocate(4096), constraints = allocate(16), output = allocate(24);
  const primaryConstraints = allocate(16);
  const world = allocate(1024);
  const floats = (at, values) => values.forEach((value, index) =>
    view.setFloat32(at + index * 4, value, true));
  const read = (at, count) => Array.from({ length: count }, (_, index) =>
    view.getUint32(at + index * 4, true));
  bytes[original.profileGuard] = 1;
  bytes[original.profileInitialized] = 1;
  bytes[original.biomeResourcesInitialized] = 1;
  bytes[original.ownerPresent] = 1;
  bytes[original.owner + 12] = 1;
  view.setUint32(original.owner + 1396, world, true);
  view.setFloat64(world + 536, 100, true);

  assert.equal(Buffer.from(bytes.subarray(378081, 378084)).toString(), '%s\0');
  const nicknameOutput = allocate(80), nicknameSource = allocate(256);
  const nicknameArguments = allocate(16);
  view.setUint32(nicknameArguments, nicknameSource, true);
  const nicknameFormatting = [];
  for (const source of [
    ...[0, 1, 62, 63, 64, 65, 127].map(length => Buffer.alloc(length, 65)),
    Buffer.from(`${'a'.repeat(62)}\u00e9`),
    Buffer.from(`${'a'.repeat(61)}\u00e9\u00e9`),
  ]) {
    bytes.set(source, nicknameSource);
    bytes[nicknameSource + source.length] = 0;
    bytes.fill(90, nicknameOutput, nicknameOutput + 80);
    const returned = exports.observe_snprintf(
      nicknameOutput, 64, 378081, nicknameArguments);
    const expected = source.subarray(0, 63);
    assert.equal(returned, source.length);
    assert.deepEqual(Buffer.from(bytes.subarray(
      nicknameOutput, nicknameOutput + expected.length)), expected);
    assert.equal(bytes[nicknameOutput + expected.length], 0);
    assert.equal(bytes[nicknameOutput + 64], 90);
    nicknameFormatting.push({
      inputHex: source.toString('hex'), returned,
      outputHex: expected.toString('hex'), guardPreserved: true,
    });
  }

  const results = [];
  for (const row of rows) {
    bytes.fill(0, object, object + 4096);
    floats(constraints, row.constraints);
    const primary = row.operation === 'primary' ? object : object + 8;
    bytes[original.profilePresent] = 1;
    bytes[original.nickname] = 65;
    bytes[original.nickname + 1] = 0;
    bytes[original.nicknameLength] = 1;
    bytes[primary + 24] = 65;
    bytes[primary + 25] = 0;
    bytes[primary + 35] = 1;
    floats(primary + 4, [row.nickname[0]]);
    bytes[primary + 8] = 1;
    floats(primary + 44, [row.nickname[2], 32]);
    floats(primary + 744, row.toggle);
    if (row.operation === 'primary') {
      exports.observe_primary(output, object, constraints);
      results.push([...read(output, 6), ...read(primary + 840, 2),
        ...read(primary + 920, 2), ...read(primary + 784, 4),
        ...read(primary + 824, 4), ...read(primary + 864, 4),
        ...read(primary + 904, 4)]);
      continue;
    }
    // Prime the original primary cache before enabling the empty-name Guest
    // branch, whose localization is outside this isolated measurement fixture.
    floats(primaryConstraints, row.constraints.map((value, index) =>
      index % 2 ? Math.max(Math.fround(Math.fround(value) - 50), 0) : value));
    exports.observe_primary(output, primary, primaryConstraints);
    const [biome, locked, guest] = row.children;
    bytes[original.biomeMask] = row.presence & 1 ? 31 : 0;
    bytes[original.lockPresent] = row.presence & 2 ? 1 : 0;
    view.setFloat64(original.lockDeadline, 101, true);
    assert.notEqual(row.presence & 3, 3, 'Active lock hides the biome chooser');
    bytes[original.nicknameLength] = row.presence & 4 ? 0 : 1;
    bytes[original.guestOverrideFirst] = 0;
    bytes[original.guestOverrideSecond] = 0;
    view.setUint32(original.level, 10, true);
    bytes[object + 968 + 132] = 1;
    floats(object + 968 + 28, biome);
    bytes[object + 1228] = 1;
    floats(object + 1164, locked);
    bytes[object + 1400] = 1;
    floats(object + 1296, guest);
    exports.observe_composite(output, object, constraints);
    const result = [...read(output, 6), ...read(object + 1440, 4),
      ...read(object + 1480, 4), ...read(object + 1496, 6),
      ...read(object + 1520, 4), ...read(object + 1560, 4),
      ...read(object + 1576, 6), ...read(object + 1600, 4),
      ...read(object + 1616, 6), ...read(object + 1640, 4),
      ...read(object + 1656, 6)];
    results.push(result);
  }
  return { results, copies, nicknameFormatting,
    transformation: patched.transformation };
}

async function candidateResults(rows) {
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-home-ready-layout-'));
  try {
    const executable = path.join(temporary, 'candidate');
    const compilation = spawnSync(process.env.CXX ?? 'c++', ['-std=c++20',
      '-O1', '-Wall', '-Wextra', '-Werror', '-DCLIENT_CLEAN_BROWSER_RUNTIME=1',
      '-Iclient',
      'tests/client/home-ready-layout-driver.cpp', 'client/ui/home_ready_layout.cpp',
      'client/ui/checkbox.cpp', 'client/core/experience.cpp',
      'client/input/registry.cpp', 'client/input/rectangle.cpp',
      'client/render/canvas_commands.cpp', 'client/render/text_measurement.cpp',
      '-o', executable], { cwd: root, encoding: 'utf8' });
    assert.equal(compilation.status, 0, compilation.stderr || compilation.error?.message);
    const input = rows.map(row => [row.operation,
      ...row.constraints.map(bits), ...row.nickname.map(bits), ...row.toggle.map(bits),
      ...(row.operation === 'composite'
        ? [row.presence, ...row.children.flat().map(bits)] : [])].join(' ')).join('\n') + '\n';
    const result = spawnSync(executable, [], { input, encoding: 'utf8',
      cwd: root, maxBuffer: 8 * 1024 * 1024 });
    assert.equal(result.status, 0, result.stderr || result.error?.message);
    const results = result.stdout.trim().split('\n').map(line => line.split(' ').map(Number));
    assert.equal(results.length, rows.length);
    return results;
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

export async function probeHomeReadyLayout() {
  const rows = homeReadyLayoutCases();
  const originalResult = await originalResults(rows);
  const candidateResult = await candidateResults(rows);
  const observations = rows.map((row, index) => {
    assert.deepEqual(candidateResult[index], originalResult.results[index], row.name);
    return { name: row.name, operation: row.operation,
      input: { constraints: row.constraints.map(bits),
        nickname: row.nickname.map(bits), toggle: row.toggle.map(bits),
        presence: row.presence, children: row.children.map(child => child.map(bits)) },
      result: candidateResult[index],
      resultSha256: sha256(Buffer.from(JSON.stringify(candidateResult[index]))) };
  });
  const candidateSources = [];
  for (const source of ['client/ui/home_ready_layout.hpp',
    'client/ui/home_ready_layout.cpp', 'tests/client/home-ready-layout-driver.cpp']) {
    candidateSources.push({ path: source,
      sha256: sha256(await fs.readFile(path.join(root, source))) });
  }
  return {
    schema: 'client.home-ready-layout-observation/1',
    build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    transformation: originalResult.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    imports: { completeMemoryCopies: originalResult.copies },
    candidateSources, nicknameFormatting: originalResult.nicknameFormatting,
    observations, result: 'measured-not-homepage-accepted',
    limitations: ['Original fixtures explicitly supply cached text and child measurements.',
      'No natural browser rendering, gate transition or complete homepage acceptance is established.'],
  };
}

async function main() {
  assert.equal(process.argv.length, 4);
  assert.equal(process.argv[2], '--out');
  const result = await probeHomeReadyLayout();
  const destination = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(destination), { recursive: true });
  await fs.writeFile(destination, `${JSON.stringify(result, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${result.observations.length} Ready measurements.`);
}

if (process.argv[1] &&
    await fs.realpath(path.resolve(process.argv[1])).catch(() => undefined) === fileURLToPath(import.meta.url)) {
  await main();
}
