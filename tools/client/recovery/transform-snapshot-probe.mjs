import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports } from './original-runner.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';
import { makeWorld } from './world-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = ['tests/client/transform-snapshot-probe-driver.cpp',
  'client/world/transform_owner.cpp', 'client/world/transform.cpp',
  'client/core/scalar_animation.cpp'];
const dependencies = [...sources, 'client/world/transform_owner.hpp',
  'client/world/transform.hpp', 'client/world/world_state.hpp',
  'client/core/scalar_animation.hpp',
  'tools/client/recovery/transform-snapshot-probe.mjs',
  'tools/client/recovery/world-probe.mjs'];
const identities = () => Promise.all(dependencies.map(async file =>
  ({ path: file, sha256: sha256(await fs.readFile(path.join(root, file))) })));
const scalar = (previous, target, timestamp, active) =>
  ({ previous, target, timestamp, active });
const bits = value => {
  const bytes = Buffer.alloc(8);
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString(16).padStart(16, '0');
};

export function transformSnapshotScenarios() {
  const rows = [];
  const push = (name, parent, child, extra = {}) => rows.push({
    name, mode: 0, parent, child, firstTime: 1000, firstStep: 0,
    secondTime: 1060, secondStep: 0,
    pendingParent: [30, 40, -1.25], pendingChild: [7, -9, 2.75], ...extra,
  });
  for (const angle of [0, -0, 0.125, Math.PI / 2, -2.75, 3.25]) {
    for (let mask = 0; mask < 8; ++mask) {
      const child = [scalar(3, 7, 950, Boolean(mask & 1)),
        scalar(-4, 8, 900, Boolean(mask & 2)),
        scalar(-0.5, 1.25, 975, Boolean(mask & 4))];
      const parent = [scalar(10, 20, 900, true), scalar(30, -40, 925, true),
        scalar(angle - 0.25, angle, 940, true)];
      push(`rotated-${bits(angle)}-${mask}`, parent, child,
        { firstStep: 0.125, secondStep: 0.25, mode: mask % 4 });
    }
  }
  let seed = 0x12512363;
  const random = () => {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    return seed;
  };
  for (let index = 0; index < 80; ++index) {
    const node = () => Array.from({ length: 3 }, (_, axis) =>
      scalar((random() % 8000 - 4000) / (axis === 2 ? 500 : 8),
        (random() % 8000 - 4000) / (axis === 2 ? 500 : 8),
        850 + random() % 150, Boolean(random() & 1)));
    push(`deterministic-${index}`, node(), node(), {
      mode: index % 4, firstTime: 900 + random() % 240,
      secondTime: 950 + random() % 240,
      firstStep: index % 3 ? 0 : 0.25, secondStep: index % 4 ? 0.125 : 0,
    });
  }
  return rows;
}

function command(row) {
  return [row.mode, ...[...row.parent, ...row.child].flatMap(item =>
    [bits(item.previous), bits(item.target), bits(item.timestamp), Number(item.active)]),
  ...[row.firstTime, row.firstStep, row.secondTime, row.secondStep,
    ...row.pendingParent, ...row.pendingChild].map(bits)].join(' ');
}

async function originals(rows) {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_constructWorld: 1514, observe_consumeWorld: 1568,
    observe_snapshot: 1251,
  });
  let clock = { time: 0, step: 0, reads: 0 };
  const state = await makeWorld(await WebAssembly.compile(patched.bytes), {
    hostImport: ({ module, name, args }) => {
      if (module === 'a' && name === 'c' && [4614279, 4614309].includes(args[0])) {
        const result = clock.time;
        clock.time += clock.step;
        ++clock.reads;
        return result;
      }
    },
  });
  const { e, put, alloc, view } = state;
  view().setUint8(6236056, 0);
  view().setUint8(4648928, 1);
  view().setUint8(4648913, 1);
  view().setUint8(4648912, 1);
  const world = alloc(1800), entities = alloc(408 * 512);
  put(world + 1504, entities);
  const parent = entities + 408, child = entities + 816;
  const transforms = [alloc(392), alloc(392)];
  for (const [index, entity] of [parent, child].entries()) {
    put(entity, world);
    put(entity + 28, 32769 + index);
    put(entity + 84, transforms[index]);
    put(transforms[index], entity);
  }
  const number = (address, value) => view().setFloat64(address, value, true);
  const project = () => {
    const result = [], tolerances = [];
    const add = (address, coordinate = false) => {
      result.push(view().getBigUint64(address, true).toString(16).padStart(16, '0'));
      tolerances.push(coordinate);
    };
    const pose = address => {
      for (const offset of [4, 8]) {
        result.push(bits(view().getFloat32(address + offset, true)));
        tolerances.push(true);
      }
      add(address + 16);
    };
    for (const transform of transforms) {
      for (let axis = 0; axis < 3; ++axis) {
        for (const offset of [0, 8, 16]) add(transform + 64 + axis * 32 + offset,
          axis < 2 && offset < 16);
        result.push(String(view().getUint8(transform + 88 + axis * 32)));
        tolerances.push(false);
      }
      pose(transform + 240);
      pose(transform + 264);
      result.push(String(view().getUint8(transform + 232)));
      tolerances.push(false);
      pose(transform + 208);
      for (const offset of [168, 184, 200]) {
        result.push(String(view().getUint8(transform + offset)));
        tolerances.push(false);
      }
    }
    result.push(String(clock.reads));
    tolerances.push(false);
    return { expected: result, tolerances };
  };
  const observations = [];
  for (const row of rows) {
    for (const [index, values] of [row.parent, row.child].entries()) {
      const transform = transforms[index];
      new Uint8Array(e.Nf.buffer).fill(0, transform + 12, transform + 392);
      for (const [axis, item] of values.entries()) {
        for (const [member, key] of ['previous', 'target', 'timestamp'].entries())
          number(transform + 64 + axis * 32 + member * 8, item[key]);
        view().setUint8(transform + 88 + axis * 32, Number(item.active));
      }
    }
    view().setUint8(child + 60, 4);
    put(child + 136, parent);
    clock = { time: row.firstTime, step: row.firstStep, reads: 0 };
    e.observe_snapshot(transforms[1]);
    observations.push({ name: row.name, phase: 'attached', ...project() });
    e.observe_snapshot(transforms[1]);
    observations.push({ name: row.name, phase: 'cached-attached', ...project() });
    put(child + 136, 0);
    for (const [index, pending] of [row.pendingParent, row.pendingChild].entries()) {
      if (!(row.mode & (1 << index))) continue;
      for (let axis = 0; axis < 3; ++axis) {
        number(transforms[index] + 160 + axis * 16, pending[axis]);
        view().setUint8(transforms[index] + 168 + axis * 16, 1);
      }
    }
    for (const transform of transforms) view().setUint8(transform + 56, 0);
    clock = { time: row.secondTime, step: row.secondStep, reads: 0 };
    e.observe_snapshot(transforms[1]);
    observations.push({ name: row.name, phase: 'detached', ...project() });
    e.observe_snapshot(transforms[1]);
    observations.push({ name: row.name, phase: 'cached-detached', ...project() });
  }
  return { observations, transformation: patched.transformation };
}

function execute(command, args, env, input) {
  const result = spawnSync(command, args, { cwd: root, env, input,
    encoding: 'utf8', maxBuffer: 32 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function close(left, right) {
  const decode = value => {
    const bytes = Buffer.alloc(8);
    bytes.writeBigUInt64LE(BigInt(`0x${value}`));
    return bytes.readDoubleLE();
  };
  const a = decode(left), b = decode(right);
  return Number.isFinite(a) && Number.isFinite(b) &&
    Math.abs(a - b) <= Math.max(1, Math.abs(a)) * 1e-6;
}

export async function probeTransformSnapshot({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const candidateSources = await identities();
  const rows = transformSnapshotScenarios(), original = await originals(rows);
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-snapshot-'));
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
    execute(compiler, ['-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-fast-math', '-ffp-contract=off', '-Iclient', ...sources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const candidate = execute(sdk ? process.execPath : executable,
      sdk ? [executable] : [], env, rows.map(command).join('\n') + '\n')
      .trimEnd().split('\n').map(line => line.trim().split(' '));
    assert.equal(candidate.length, original.observations.length);
    const observations = original.observations.map((item, index) => {
      const actual = candidate[index];
      assert.equal(actual.length, item.expected.length);
      const exact = item.expected.every((value, at) => value === actual[at]);
      const matches = exact || (!sdk && item.expected.every((value, at) =>
        value === actual[at] || item.tolerances[at] && close(value, actual[at])));
      return { ...item, candidate: actual, exact, matches };
    });
    assert.deepEqual(await identities(), candidateSources,
      'Candidate source changed during verification');
    return { schema: 'client.transform-snapshot-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: original.transformation, scenarios: rows.length,
      frames: observations.length, runtime: sdk ? 'emscripten-node'
        : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain,
      dependencies: candidateSources,
      observations, exactMismatches: observations.filter(item => !item.exact),
      mismatches: observations.filter(item => !item.matches),
      result: observations.every(item => item.matches) ? 'local-differential-passed' : 'mismatched',
      limitations: ['Acyclic, live Transform parents only.',
        'No map switch, view offset, component27 second reference or transport/protection behavior.',
        'Native float libm coordinates allow relative 1e-6; pinned SDK requires exact bits.'] };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const sdkAt = process.argv.indexOf('--sdk');
  const report = await probeTransformSnapshot({
    sdk: sdkAt < 0 ? null : process.argv[sdkAt + 1],
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n',
    { flag: 'wx' });
  console.log(`${report.scenarios} scenarios / ${report.frames} observations / ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
