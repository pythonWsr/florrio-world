import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports } from './original-runner.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sourceFiles = [
  'client/world/map_resource.cpp',
  'tests/client/map-resource-probe-driver.cpp',
];
const candidateFiles = [...sourceFiles, 'client/world/map_resource.hpp',
  'client/world/camera_map_owner.hpp', 'client/world/camera.hpp',
  'client/core/scalar_animation.hpp', 'client/net/world_view_decode.hpp',
  'client/input/rectangle.hpp'];
const identities = () => Promise.all(candidateFiles.map(async file => ({
  path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
})));
const kindNames = [
  'training_grounds', 'garden', 'desert', 'ocean', 'jungle', 'a', 'b',
  'ant_hell', 'ant_hole1', 'ant_hole2', 'ant_hole3', 'ant_hole4', 'ant_hole5',
  'pvp1', 'pvp2', 'pvp3', 'hel', 'sewers', 'worm', 'factory', 'pyramid',
  'crystal_room', 'br/main', 'br/ant_hell', 'br/factory', 'br/hel',
  'br/ocean', 'br/sewers', 'br/pyramid', 'br/victory',
];
const keys = [
  ...kindNames.map((_, kind) => ({ kind, seed: 0x12345678 })),
  { kind: 65535, seed: 0x12345678 },
  { kind: 1, seed: 0x12345678 },
  { kind: 1, seed: 0x12345678 },
  { kind: 1, seed: 0xffffffff },
  { kind: 1, seed: 0x12345678 },
  { kind: 2, seed: 0x12345678 },
  { kind: 1, seed: 0x12345678 },
  { kind: 65535, seed: 0 },
];

function execute(command, args, env, input = undefined) {
  const result = spawnSync(command, args, {
    cwd: root,
    env,
    input,
    encoding: 'utf8',
    maxBuffer: 32 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

async function originalObservations() {
  const original = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  const originalJs = await fs.readFile(path.join(root, 'reference/52618cae/client.js'));
  assert.equal(sha256(original), ORIGINAL_SHA);
  assert.equal(sha256(originalJs), JS_SHA);
  const patched = addFunctionExports(original, { map_resolve: 464 });
  const module = await WebAssembly.compile(patched.bytes);
  let instance;
  const imports = {};
  const hostCalls = [];
  for (const entry of WebAssembly.Module.imports(module)) {
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      hostCalls.push({ module: entry.module, name: entry.name, args: args.map(String) });
      if (entry.module === 'a' && entry.name === 'Ka') {
        new Uint8Array(instance.exports.Nf.buffer).copyWithin(args[0], args[1], args[1] + args[2]);
        return;
      }
      throw new Error(`Unexpected original import ${entry.module}.${entry.name}`);
    };
  }
  instance = await WebAssembly.instantiate(module, imports);
  const memory = new DataView(instance.exports.Nf.buffer);
  const names = at => {
    let value = '';
    for (;;) {
      const byte = memory.getUint8(at++);
      if (!byte) return value;
      value += String.fromCharCode(byte);
    }
  };
  const rows = [], resources = new Map(), staticSources = [];
  for (let index = 0; index < keys.length; ++index) {
    const { kind, seed } = keys[index];
    const component = 0xe000000 + index * 0x100;
    memory.setUint16(component, kind, true);
    memory.setUint32(component + 4, seed, true);
    memory.setUint32(component + 8, 0, true);
    const resource = instance.exports.map_resolve(component);
    const same = resource !== 0 && resource === instance.exports.map_resolve(component);
    if (!resource) {
      rows.push({ kind, seed, resource: 0, same, group: 0 });
      continue;
    }
    if (!resources.has(resource)) resources.set(resource, index);
    rows.push({
      kind, seed, same, group: resources.get(resource),
      name: names(memory.getUint32(4611024 + kind * 4, true)),
      columns: memory.getUint32(resource + 116, true),
      rows: memory.getUint32(resource + 120, true),
      tileWidth: memory.getUint32(resource + 124, true),
      tileHeight: memory.getUint32(resource + 128, true),
      repeatBorder: memory.getUint8(resource + 132),
    });
    assert.equal(rows.at(-1).name, kindNames[kind]);
    if (index >= kindNames.length || kind === 20 || kind === 28) continue;
    const file = `reference/52618cae/embedded/maps/${kindNames[kind]}.tmj`;
    const bytes = await fs.readFile(path.join(root, file));
    const document = JSON.parse(bytes);
    const repeat = document.properties?.find(item => item.name === 'repeat_border')?.value ?? false;
    assert.deepEqual([rows.at(-1).columns, rows.at(-1).rows, rows.at(-1).tileWidth,
      rows.at(-1).tileHeight, Boolean(rows.at(-1).repeatBorder)],
    [document.width, document.height, document.tilewidth, document.tileheight, repeat]);
    staticSources.push({ path: file, sha256: sha256(bytes) });
  }
  assert.deepEqual(hostCalls.map(item => item.name).filter(name => name !== 'Ka'), []);
  assert.equal(rows[31].group, 1);
  assert.equal(rows[32].group, 1);
  assert.equal(rows[33].group, 33);
  assert.equal(rows[34].group, 34);
  assert.equal(rows[35].group, 2);
  assert.equal(rows[36].group, 34);
  return { rows, staticSources, hostCalls, transformation: patched.transformation };
}

function parseRows(text) {
  return text.trim().split('\n').filter(Boolean).map(line => {
    const [
      present, name, columns, rows, tileWidth, tileHeight, repeatBorder,
      extentXA, extentXB, extentYA, extentYB, boundsDisabled, same, group,
    ] = line.trim().split(' ');
    return {
      present: present === '1',
      name,
      columns: Number(columns),
      rows: Number(rows),
      tileWidth: Number(tileWidth),
      tileHeight: Number(tileHeight),
      repeatBorder: Number(repeatBorder) !== 0,
      extentXA: Number(extentXA),
      extentXB: Number(extentXB),
      extentYA: Number(extentYA),
      extentYB: Number(extentYB),
      boundsDisabled: Number(boundsDisabled) !== 0,
      same: Number(same) !== 0,
      group: Number(group),
    };
  });
}

export async function probeMapResource({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const original = await originalObservations();
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-map-resource-'));
  try {
    const env = { ...process.env };
    if (sdk) {
      env.EM_CACHE ??= path.join(root, 'build/client/emscripten-cache');
      env.EM_FROZEN_CACHE ??= '1';
    }
    const compiler = sdk ?? process.env.CXX ?? 'c++';
    const compilerVersion = execute(compiler, ['--version'], env).trim();
    const toolchain = sdk ? await verifyProbeSdk(sdk, compilerVersion, env) : null;
    const candidateSources = await identities();
    const executable = path.join(temporary, sdk ? 'candidate.cjs' : 'candidate');
    execute(compiler, [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-exceptions', '-fno-rtti', '-fno-fast-math', '-ffp-contract=off',
      '-fno-associative-math', '-fno-finite-math-only', '-Iclient',
      ...sourceFiles,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ], env);
    const input = keys.map(({ kind, seed }) => `${kind} ${seed}`).join('\n');
    const candidate = parseRows(execute(sdk ? process.execPath : executable,
      sdk ? [executable] : [], env, input + '\n'));
    assert.equal(candidate.length, original.rows.length);
    const observations = original.rows.map((expected, index) => {
      const actual = candidate[index];
      if (expected.kind === 65535) {
        return { expected, actual, matches: !actual.present &&
          actual.same === expected.same && actual.group === expected.group };
      }
      const matches = actual.present &&
        actual.name === expected.name &&
        actual.columns === expected.columns &&
        actual.rows === expected.rows &&
        actual.tileWidth === expected.tileWidth &&
        actual.tileHeight === expected.tileHeight &&
        actual.repeatBorder === Boolean(expected.repeatBorder) &&
        actual.extentXA === expected.columns &&
        actual.extentXB === expected.tileWidth &&
        actual.extentYA === expected.rows &&
        actual.extentYB === expected.tileHeight &&
        actual.boundsDisabled === Boolean(expected.repeatBorder) &&
        actual.same === expected.same && actual.group === expected.group;
      return { expected, actual, matches };
    });
    const mismatches = observations.filter(item => !item.matches);
    assert.deepEqual(await identities(), candidateSources,
      'Candidate source changed during verification');
    return {
      schema: 'client.map-resource-descriptor-differential/1',
      originalSha256: ORIGINAL_SHA,
      jsSha256: JS_SHA,
      runtime: sdk ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion,
      toolchain,
      candidateSources,
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      transformation: original.transformation,
      staticSources: original.staticSources,
      hostCalls: original.hostCalls,
      observations,
      mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'This compares f464 resource descriptor fields, not map layers, tile decoding or rendering.',
        'The original f464 call is isolated with its browser memmove import implemented as copyWithin.',
        'The kind/name table and descriptor values are observed from the original resource resolver.',
        'The same-seed, changed-seed and switched-back-seed cache identities are compared as equivalence groups, not raw pointer values.',
        'Weak reference expiration is covered by candidate core tests; original resource destruction is not executed.',
        'Map kind values outside 0..29 and sentinel 65535 are unsupported; candidate rejection does not establish original malformed-input behavior.',
        'No authorization, transport, credential, protection code, server, browser or renderer is executed.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a report path');
  const sdkIndex = process.argv.indexOf('--sdk');
  const report = await probeMapResource({
    sdk: sdkIndex >= 0 ? process.argv[sdkIndex + 1] : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} observations; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
