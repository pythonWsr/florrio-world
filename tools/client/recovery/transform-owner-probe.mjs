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
const sources = [
  'tests/client/transform-owner-probe-driver.cpp',
  'client/world/transform_owner.cpp', 'client/world/transform.cpp',
  'client/core/scalar_animation.cpp',
];
const candidateFiles = [...sources, 'client/world/transform_owner.hpp',
  'client/world/transform.hpp', 'client/world/world_state.hpp',
  'client/core/scalar_animation.hpp'];
const identities = () => Promise.all(candidateFiles.map(async file => ({
  path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
})));

function bits64(value) {
  const bytes = Buffer.alloc(8);
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString(16).padStart(16, '0');
}

function bits32(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE().toString(16).padStart(8, '0');
}

function normalize(bits) {
  if (bits.length !== 16) return bits;
  const number = BigInt(`0x${bits}`);
  return (number & 0x7ff0000000000000n) === 0x7ff0000000000000n &&
    (number & 0xfffffffffffffn) ? 'nan' : bits;
}

function positionClose(expected, candidate) {
  const decode = bits => {
    const bytes = Buffer.alloc(8);
    bytes.writeBigUInt64LE(BigInt(`0x${bits}`));
    return bytes.readDoubleLE();
  };
  const left = decode(expected), right = decode(candidate);
  return Number.isFinite(left) && Number.isFinite(right) &&
    Math.abs(left - right) <= Math.max(1, Math.abs(left)) * 1e-12;
}

const scalar = (target, previous = 0, timestamp = 0, active = false) =>
  ({ previous, target, timestamp, active });
const node = (x = 0, y = 0, angle = 0, parent = -1, independent = false) => ({
  x: scalar(x), y: scalar(y), angle: scalar(angle), parent, independent,
});

function scenarios() {
  const rows = [];
  const push = (name, nodes, extras = {}) => rows.push({
    name, nodes, selected: -1, offset: [0, 0],
    time: 60, step: 0, nextTime: 120, nextStep: 0, ...extras,
  });
  const threshold = 2 ** -52;
  for (const angle of [0, -0, threshold / 2, -threshold / 2,
    threshold, -threshold, Math.PI / 2, -Math.PI / 2, Math.PI, 1 + 2 ** -25]) {
    for (const independent of [false, true]) {
      push(`composition-${bits64(angle)}-${independent}`, [
        node(10, -20, angle), node(0, 2 ** 52, -0, 0, independent),
      ]);
    }
  }
  for (const selected of [-1, 0, 1, 2]) {
    const nodes = [node(10, -10, 0.25), node(3, 4, 0.5, 0),
      node(-2, -5, 1 + 2 ** -25, 1, true)];
    push(`selection-${selected}`, nodes,
      { selected, offset: [Math.fround(1 / 3), Math.fround(-2 / 3)] });
  }
  for (const elapsed of [-120, -0, 0, 0.1, 60, 119.999, 120, 1000]) {
    const parent = node(), child = node(0, 0, 0, 0);
    for (const [index, item] of [parent, child].entries()) {
      item.x = scalar(100 + index, -100 - index, 1000, true);
      item.y = scalar(-200 - index, 200 + index, 1000, true);
      item.angle = scalar(index ? -3 : 3, index ? 3 : -3, 1000, true);
    }
    push(`interpolation-${elapsed}`, [parent, child], {
      time: 1000 + elapsed, step: 0.125,
      nextTime: 1120, nextStep: 0.25, selected: 1, offset: [-20.5, 30.25],
    });
  }
  let seed = 0x4522548;
  const random = () => {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    return seed;
  };
  for (let index = 0; index < 160; ++index) {
    const count = index % 6 + 1, nodes = [];
    for (let current = 0; current < count; ++current) {
      const item = node(0, 0, 0, current ? current - 1 : -1,
        (random() & 3) === 0);
      for (const key of ['x', 'y', 'angle']) {
        const divisor = key === 'angle' ? 100 : 8;
        item[key] = scalar((random() % 10000 - 5000) / divisor,
          (random() % 10000 - 5000) / divisor, random() % 200,
          (random() & 3) !== 0);
      }
      nodes.push(item);
    }
    push(`deterministic-${index}`, nodes, {
      time: 50 + index % 200, step: index % 4 === 0 ? 0.125 : 0,
      nextTime: 120 + index % 200, nextStep: index % 5 === 0 ? 0.5 : 0,
      selected: index % (count + 1) - 1,
      offset: [Math.fround((random() % 10000 - 5000) / 100),
        Math.fround((random() % 10000 - 5000) / 100)],
    });
  }
  return rows;
}

function command(row) {
  const animation = state => [bits64(state.previous), bits64(state.target),
    bits64(state.timestamp), Number(state.active)];
  return [row.nodes.length, row.selected, bits64(row.time), bits64(row.step),
    bits64(row.nextTime), bits64(row.nextStep), ...row.offset.map(bits32),
    ...row.nodes.flatMap(item => [item.parent, Number(item.independent),
      ...animation(item.x), ...animation(item.y), ...animation(item.angle)])].join(' ');
}

async function originalObservations() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_constructWorld: 1514, observe_consumeWorld: 1568,
    observe_transform: 452,
  });
  let clock = { time: 0, step: 0, reads: 0 };
  const state = await makeWorld(await WebAssembly.compile(patched.bytes), {
    hostImport: ({ module, name, args }) => {
      if (module === 'a' && name === 'c' &&
          [4614279, 4614309].includes(args[0])) {
        const result = clock.time;
        clock.time += clock.step;
        ++clock.reads;
        return result;
      }
    },
  });
  const { e, get, put, alloc, view } = state;
  view().setUint8(6236056, 0);
  view().setUint8(4648928, 1);
  view().setUint8(4648913, 1);
  view().setUint8(4648912, 1);
  const world = alloc(1400), renderer = alloc(26888);
  const selection = alloc(16), selectionHolder = alloc(4);
  put(world + 1388, renderer);
  put(selectionHolder, selection);
  put(world + 584, selectionHolder);
  const entities = Array.from({ length: 6 }, () => alloc(160));
  const transforms = Array.from({ length: 6 }, () => alloc(400));
  for (let index = 0; index < entities.length; ++index) {
    put(entities[index], world);
    put(entities[index] + 84, transforms[index]);
    put(transforms[index], entities[index]);
  }
  const projection = count => {
    const result = [];
    for (let index = 0; index < count; ++index) {
      const address = transforms[index];
      result.push(String(view().getUint8(address + 352)));
      for (const offset of [360, 368, 376])
        result.push(view().getBigUint64(address + offset, true)
          .toString(16).padStart(16, '0'));
    }
    result.push(String(clock.reads));
    return result;
  };
  const observations = [], rows = scenarios();
  for (const row of rows) {
    clock = { time: row.time, step: row.step, reads: 0 };
    put(world + 576, Number(row.selected >= 0));
    put(selection + 12, row.selected < 0 ? 0 : entities[row.selected]);
    row.offset.forEach((value, index) =>
      view().setFloat32(renderer + 26880 + index * 4, value, true));
    for (const [index, item] of row.nodes.entries()) {
      const entity = entities[index], address = transforms[index];
      view().setUint8(entity + 60, item.parent < 0 ? 0 : 4);
      put(entity + 136, item.parent < 0 ? 0 : entities[item.parent]);
      view().setUint8(address + 352, 0);
      put(address + 384, Number(item.independent));
      for (const [axis, key] of ['x', 'y', 'angle'].entries()) {
        const offset = 64 + axis * 32, animation = item[key];
        for (const [member, field] of ['previous', 'target', 'timestamp'].entries())
          view().setFloat64(address + offset + member * 8, animation[field], true);
        view().setUint8(address + offset + 24, Number(animation.active));
      }
    }
    const target = transforms[row.nodes.length - 1];
    e.observe_transform(target);
    observations.push({ name: row.name, phase: 'first',
      expected: projection(row.nodes.length) });
    if (!view().getUint8(target + 352)) e.observe_transform(target);
    observations.push({ name: row.name, phase: 'cached',
      expected: projection(row.nodes.length) });
    for (let index = 0; index < row.nodes.length; ++index)
      view().setUint8(transforms[index] + 352, 0);
    clock = { time: row.nextTime, step: row.nextStep, reads: 0 };
    e.observe_transform(target);
    observations.push({ name: row.name, phase: 'next-frame',
      expected: projection(row.nodes.length) });
    assert.equal(get(target), entities[row.nodes.length - 1]);
  }
  return { transformation: patched.transformation, observations,
    commands: rows.map(command), scenarios: rows.length,
    hostCalls: state.calls };
}

function execute(command, args, env, input) {
  const result = spawnSync(command, args, {
    cwd: root, env, input, encoding: 'utf8', maxBuffer: 32 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function probeTransformOwner({ sdk = null, sanitize = false } = {}) {
  assert(!(sdk && sanitize));
  const original = await originalObservations();
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-transform-owner-'));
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
    const candidateSources = await identities();
    execute(compiler, ['-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-fast-math', '-ffp-contract=off', '-Iclient', ...sources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], env);
    const rows = execute(sdk ? process.execPath : executable,
      sdk ? [executable] : [], env, original.commands.join('\n') + '\n')
      .trimEnd().split('\n').map(line => line.trim().split(' '));
    assert.equal(rows.length, original.observations.length);
    const observations = original.observations.map((item, index) => {
      const candidate = rows[index];
      const exact = JSON.stringify(item.expected.map(normalize)) ===
        JSON.stringify(candidate.map(normalize));
      const positionsClose = item.expected.every((expected, field) => {
        if (normalize(expected) === normalize(candidate[field])) return true;
        const position = field < item.expected.length - 1 &&
          (field % 4 === 1 || field % 4 === 2);
        return position && positionClose(expected, candidate[field]);
      });
      return { ...item, candidate, exact,
        matches: sdk ? exact : positionsClose };
    });
    const exactMismatches = observations.filter(item => !item.exact);
    const mismatches = observations.filter(item => !item.matches);
    assert.deepEqual(await identities(), candidateSources,
      'Candidate source changed during verification');
    return {
      schema: 'client.transform-owner-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: original.transformation, scenarios: original.scenarios,
      hostCalls: original.hostCalls,
      runtime: sdk ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      compilerVersion, toolchain,
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      comparison: sdk ? 'exact-bits-and-clock-reads'
        : 'exact-state-and-clock-reads-position-relative-tolerance-1e-12',
      candidateSources, observations, exactMismatches, mismatches,
      result: mismatches.length ? 'mismatched' : sdk
        ? 'local-differential-passed' : 'native-portability-passed',
      limitations: [
        'Unchanged original f452 and f2548 execute with declared acyclic transform/selection fixtures and no active map.',
        'No transport codec, authorization or cryptographic protection function is executed.',
        'Frame cache clearing is a declared caller boundary; same-frame structural mutation timing is not accepted.',
        'Map-reference intrusive lifetime behavior and pending map-snap paths are outside this differential.',
        'Exact-generation parent reference retention, cycle rejection, stable storage and deep-chain behavior are candidate core invariants, not new original lifecycle observations.',
        'NaN payloads are normalized; pinned Emscripten requires all other output bits and clock-read counts to match.',
        'Native sin/cos may differ from the original Emscripten libm. Native position comparisons allow relative 1e-12 only; every exact mismatch remains in exactMismatches.',
        'No server exchange, full browser render, homepage equivalence or Ready acceptance is claimed.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const sdkIndex = process.argv.indexOf('--sdk');
  const report = await probeTransformOwner({
    sdk: sdkIndex >= 0 ? process.argv[sdkIndex + 1] : null,
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.scenarios} scenarios; ${report.observations.length} observations; ${report.mismatches.length} mismatches; ${report.exactMismatches.length} exact mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
