import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { root } from './original-runner.mjs';
import { loadOriginal, makeWorld } from './world-probe.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const byte = value => Buffer.from([value]);
const fixed = value => {
  const result = Buffer.alloc(4);
  result.writeUInt32LE(value >>> 0);
  return result;
};
const number = value => {
  const result = Buffer.alloc(4);
  result.writeFloatLE(value);
  return result;
};
const angle = value => Buffer.from([value & 255, value >>> 8]);
const handle = value => fixed((value << 17) | (value >>> 15));
const variable = value => {
  const result = [];
  do {
    const low = value & 127;
    value >>>= 7;
    result.push(low | (value ? 128 : 0));
  } while (value);
  return Buffer.from(result);
};
const indexed = rows => {
  let previous = 0;
  return Buffer.concat([...rows.flatMap(([id, payload]) => {
    assert(id > previous);
    const tag = variable((id - previous) ^ 1);
    previous = id;
    return [tag, payload];
  }), byte(1)]);
};
const sparse = (identity, fields = [], components = []) => Buffer.concat([
  handle(identity), byte(203),
  indexed(components.map(component => [component, Buffer.alloc(0)])),
  indexed(fields),
]);
const full = (identity, x, y, parent = null, rotation = 0) => Buffer.concat([
  handle(identity), byte(202),
  indexed([7, ...(parent === null ? [] : [27])].map(component =>
    [component, Buffer.alloc(0)])),
  number(x), number(y), handle(0), angle(rotation),
  ...(parent === null ? [] : [handle(parent), handle(0)]),
]);
const position = (x, y) => [[29, number(x)], [30, number(y)]];
const parentField = parent => [100, handle(parent)];
const doubleBits = value => {
  const result = Buffer.alloc(8);
  result.writeDoubleLE(value);
  return result.readBigUInt64LE().toString(16).padStart(16, '0');
};

export function sessionTransformCases() {
  const cases = [];
  const parent = 32769, child = 32770, third = 32771, nextParent = 65537;
  const add = (name, steps, identities = [parent, child, third, nextParent]) =>
    cases.push({ name, identities, steps: steps.map((step, index) => ({
      name: `${name}/${index}`, time: 100 + index * 50,
      tick: index + 1, records: [], deleted: [], ...step,
    })) });
  for (const firstFull of [true, false]) {
    const install = (id, x, y, relation = null) => firstFull
      ? full(id, x, y, relation)
      : sparse(id, [...position(x, y), [31, handle(0)],
        parentField(relation ?? 0)], []);
    add(`${firstFull ? 'full' : 'sparse'}-updates-and-equal-values`, [
      { records: [install(parent, 10, -20), install(child, 1, 2, parent)] },
      { records: [sparse(parent, position(30, 40)), sparse(child, position(7, -9))] },
      { records: [sparse(parent, position(30, 40)), sparse(child, position(7, -9))] },
      { records: [full(parent, 30, 40), full(child, 7, -9, parent)] },
      { records: [full(parent, 30, 40), full(child, 7, -9, parent)] },
      { records: [sparse(child, [[29, number(-11)]])] },
      { records: [sparse(child, [[30, number(15)]])] },
      {},
    ]);
  }
  for (const ownerFirst of [true, false]) {
    add(`${ownerFirst ? 'child' : 'parent'}-first-lifetime`, [
      { records: ownerFirst
        ? [full(child, 1, 2, parent), full(parent, 10, 20)]
        : [full(parent, 10, 20), full(child, 1, 2, parent)] },
      { deleted: [parent] },
      { records: [full(nextParent, 30, 40)] },
      { deleted: [nextParent] },
      { records: [full(parent, 10, 20)] },
      { records: [sparse(child, [parentField(0)])] },
      { records: [sparse(child, [parentField(parent)])] },
      { deleted: [child] },
      { records: [full(child, -1, -2, parent)] },
    ]);
  }
  add('absent-parent-then-transform-installation', [
    { records: [full(child, 2, 3, parent)] },
    { records: [sparse(parent)] },
    { records: [full(parent, 5, 7)] },
    { deleted: [parent] },
    { records: [sparse(parent)] },
    { records: [sparse(parent, position(11, 13))] },
    { records: [sparse(child, [[101, handle(third)]])] },
    { records: [full(third, 100, 200)] },
  ]);
  add('straight-three-level-chain', [
    { records: [full(child, 3, -3, parent), full(parent, 2, -2, third),
      full(third, 1, -1)] },
    { records: [sparse(third, position(10, -10))] },
    { records: [sparse(parent, position(20, -20)),
      sparse(child, position(30, -30))] },
    { deleted: [parent] },
    { records: [full(parent, 2, -2, third)] },
    { deleted: [third] },
    { records: [full(third, 1, -1)] },
  ]);
  add('old-and-equal-ticks-still-consume-transform-tail', [
    { tick: 8, records: [full(parent, 10, 20), full(child, 1, 2, parent)] },
    { tick: 9, records: [sparse(parent, position(30, 40))] },
    { tick: 8, records: [sparse(child, position(1000, 2000))], applied: false },
    { tick: 9, deleted: [parent], applied: false },
    { tick: 10 },
  ]);
  for (let count = 2; count <= 5; ++count) {
    const identities = Array.from({ length: count * 3 }, (_, index) => 32800 + index);
    add(`dense-transform-pool-${count}`, [
      { records: identities.map((id, index) =>
        full(id, index * 1.25, index * -2.5, index ? identities[index - 1] : null)) },
      { records: identities.filter((_, index) => index % 2).map((id, index) =>
        sparse(id, position(index * -5, index * 7))) },
      { deleted: identities.filter((_, index) => index % 3 === 0) },
      { records: identities.filter((_, index) => index % 3 === 0).map((id, index) =>
        full(id, index * 3, index * -4)) },
      {},
    ], identities);
  }
  return cases;
}

function internalPacket(step) {
  const body = Buffer.concat([
    variable(step.deleted.length), byte(0), ...step.deleted.map(handle), byte(0),
    ...step.records, fixed(0),
  ]);
  return Buffer.concat([
    variable(step.tick), variable(0), variable(body.length), body,
    Buffer.alloc(step.trailerBytes ?? 6),
  ]);
}

function dispatch(state, step) {
  const packet = internalPacket(step);
  const queue = state.alloc(12), data = state.alloc(packet.length + 1);
  new Uint8Array(state.e.Nf.buffer).set(packet, data);
  state.put(queue, data);
  state.put(queue + 4, packet.length);
  state.put(queue + 8, (0x80000000 | (packet.length + 1)) >>> 0);
  state.put(state.world + 1840, 1);
  state.put(state.world + 1844, 1);
  state.put(state.world + 1848, queue);
  state.view().setFloat64(6236048, step.time, true);
  state.e.observe_consumeWorld(state.world);
  assert.equal(state.get(state.world + 1840), 0, 'Original queue consumed');
  return packet.toString('hex');
}

function projection(state, identities, applied) {
  const { get, view } = state;
  const result = ['1', String(Number(applied)), '0'];
  const number = address => result.push(
    view().getBigUint64(address, true).toString(16).padStart(16, '0'));
  const pose = address => {
    result.push(doubleBits(view().getFloat32(address + 4, true)));
    result.push(doubleBits(view().getFloat32(address + 8, true)));
    number(address + 16);
  };
  for (const identity of identities) {
    const chunk = get(state.world + 1512 + ((identity >>> 7) & 252));
    const entity = chunk ? chunk + (identity & 511) * 408 : 0;
    const live = Boolean(entity && get(entity + 28) === identity);
    const transform = live ? get(entity + 84) : 0;
    result.push(String(Number(live)), String(Number(Boolean(transform))));
    if (!transform) continue;
    for (let axis = 0; axis < 3; ++axis) {
      for (const member of [0, 8, 16]) number(transform + 64 + axis * 32 + member);
      result.push(String(view().getUint8(transform + 88 + axis * 32)));
    }
    pose(transform + 240);
    pose(transform + 264);
    result.push(String(view().getUint8(transform + 232)));
    pose(transform + 208);
    for (const offset of [168, 184, 200])
      result.push(String(view().getUint8(transform + offset)));
    const parent = view().getUint8(entity + 60) & 4 ? get(entity + 136) : 0;
    result.push(String(parent ? get(parent + 28) : 0));
  }
  return result;
}

const driver = 'tests/client/session-transform-probe-driver.cpp';
const sources = [
  'client/browser/session_world.cpp', 'client/browser/session_frame.cpp',
  'client/browser/snapshot_playback.cpp', 'client/world/camera.cpp',
  'client/world/transform.cpp', 'client/world/transform_owner.cpp',
  'client/core/scalar_animation.cpp', 'client/ui/home_authorization_gates.cpp',
  'client/net/home_world.cpp', 'client/net/world_view_decode.cpp',
  'client/net/world_transform_decode.cpp', 'client/net/packet_reader.cpp',
];
const dependencies = [driver, ...sources, 'client/browser/session_world.hpp',
  'client/browser/session_frame.hpp', 'client/browser/snapshot_playback.hpp',
  'client/world/transform.hpp', 'client/world/transform_owner.hpp',
  'client/world/world_state.hpp', 'client/core/scalar_animation.hpp',
  'client/net/home_world.hpp', 'client/net/world_transform_decode.hpp',
  'client/net/world_view_decode.hpp', 'client/net/packet_reader.hpp',
  'client/net/wire/protocol.hpp',
  'tools/client/recovery/session-transform-probe.mjs',
  'tools/client/recovery/world-probe.mjs',
];
const identities = () => Promise.all(dependencies.map(async file => ({
  path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
})));

function execute(command, args, environment, input) {
  const result = spawnSync(command, args, { cwd: root, env: environment, input,
    encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function probeSessionTransform({ emscripten = false,
  sanitized = false } = {}) {
  assert(!(emscripten && sanitized));
  const candidateSources = await identities();
  const original = await loadOriginal();
  const cases = sessionTransformCases(), observations = [];
  for (const scenario of cases) {
    const state = await makeWorld(original.module);
    state.put(state.renderer, state.world + 8);
    for (const [index, step] of scenario.steps.entries()) {
      const packetHex = dispatch(state, step);
      observations.push({ name: step.name, reset: index === 0,
        time: step.time, tick: step.tick, identities: scenario.identities,
        packetHex, expected: projection(state, scenario.identities,
          step.applied ?? true) });
    }
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-session-transform-'));
  const environment = { ...process.env,
    EM_CACHE: path.join(root, 'build/client/emscripten-cache'), EM_FROZEN_CACHE: '1' };
  try {
    const compiler = emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++';
    const compilerVersion = execute(compiler, ['--version'], environment);
    const sdk = emscripten
      ? await verifyProbeSdk(compiler, compilerVersion, environment) : null;
    const binary = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(compiler, ['-std=c++20', sanitized ? '-O1' : '-O2',
      '-Wall', '-Wextra', '-Werror', '-fno-exceptions', '-fno-rtti',
      '-fno-fast-math', '-ffp-contract=off', '-Iclient',
      ...(sanitized ? ['-g', '-fsanitize=address,undefined',
        '-fno-omit-frame-pointer'] : []),
      driver, ...sources,
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', binary], environment);
    const input = observations.map(row => [Number(row.reset), row.time,
      row.identities.length, ...row.identities, row.packetHex].join(' ')).join('\n') + '\n';
    const outputs = execute(emscripten ? process.execPath : binary,
      emscripten ? [binary] : [], environment, input)
      .trimEnd().split('\n').map(line => line.trim().split(' '));
    assert.equal(outputs.length, observations.length);
    for (const [index, row] of observations.entries()) {
      row.candidate = outputs[index];
      row.matches = row.expected.length === row.candidate.length &&
        row.expected.every((value, at) => value === row.candidate[at]);
      row.differentTokens = row.expected.map((value, at) =>
        value === row.candidate[at] ? null : { at, expected: value,
          candidate: row.candidate[at] }).filter(Boolean);
    }
    const verifiedSources = await identities();
    const mismatches = observations.filter(row => !row.matches).map(row => row.name);
    return {
      schema: 'client.session-transform-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      instrumentation: original.instrumentation,
      unchangedSections: original.unchangedSections,
      originFunctions: original.originFunctions,
      instrumentedSha256: original.instrumentedSha256,
      runtime: emscripten ? 'emscripten-node'
        : sanitized ? 'native-sanitized' : 'native',
      compilerVersion: compilerVersion.split('\n')[0], sdk,
      dependencies: [...verifiedSources, ...original.driverDependencies],
      scenarios: cases.length, frames: observations.length,
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Exports-only original module; code and data sections are unchanged.',
        'The original f1568 and integrated SessionWorldOwner consume the same internal snapshot bytes.',
        'Only acyclic straight parent chains, zero map handles and finite position fields are covered.',
        'Unknown components, malformed frames, allocation failure, render-frame sampling, transport protection, authorization and pixels are outside this comparison.',
        'No original return-status equivalence is inferred from the explicit candidate completion guard.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeSessionTransform({
    emscripten: process.argv.includes('--emscripten'),
    sanitized: process.argv.includes('--sanitized'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n',
    { flag: 'wx' });
  console.log(`${report.scenarios} scenarios; ${report.frames} frames; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
