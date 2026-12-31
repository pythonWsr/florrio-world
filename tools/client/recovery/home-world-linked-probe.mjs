import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { root } from './original-runner.mjs';
import { loadOriginal, makeWorld } from './world-probe.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const byte = value => Buffer.from([value]);
const fixed = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(value >>> 0);
  return bytes;
};
const number = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes;
};
const angle = value => Buffer.from([value & 255, value >>> 8]);
const handle = value => fixed((value << 17) | (value >>> 15));
const variable = value => {
  const bytes = [];
  do {
    const low = value & 127;
    value >>>= 7;
    bytes.push(low | (value ? 128 : 0));
  } while (value);
  return Buffer.from(bytes);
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
const recordHeader = (id, full, components, flags = 0) => Buffer.concat([
  handle(id), byte(203 ^ Number(full) ^ flags),
  ...(flags & 64 ? [] : flags & 16
    ? [fixed(components.reduce((mask, component) =>
      (mask | (1 << (component - 1))) >>> 0, 0))]
    : [indexed(components.map(component => [component, Buffer.alloc(0)]))]),
]);
const sparse = (id, fields = [], components = [], flags = 0) => Buffer.concat([
  recordHeader(id, false, components, flags), indexed(fields),
]);
const full = (id, {
  transform, links, view, flags = 0,
} = {}) => {
  const components = [
    ...(transform ? [7] : []), ...(view ? [13] : []), ...(links ? [27] : []),
  ];
  return Buffer.concat([
    recordHeader(id, true, components, flags),
    ...(transform ? [number(transform.x ?? 0), number(transform.y ?? 0),
      handle(transform.map ?? 0), angle(transform.angle ?? 0)] : []),
    ...(view ? [handle(view.follow ?? 0), byte(0), byte(0), byte(0), fixed(0),
      variable(view.entries?.length ?? 0), ...(view.entries ?? []).map(handle),
      byte(0), fixed(0), number(1), byte(view.flags ?? 0)] : []),
    ...(links ? links.map(handle) : []),
  ]);
};
const references = (count, updates = []) => Buffer.concat([
  variable(count), ...(count ? [indexed(updates.map(
    ([index, identity]) => [index, handle(identity)]))] : []),
]);
const linkedFields = (map, parent = map, second = map) =>
  [[31, handle(map)], [100, handle(parent)], [101, handle(second)]];
const linkedFull = (id, map, parent = map, second = map, flags = 0) =>
  full(id, { transform: { x: 1.25, y: -2.5, map, angle: 1234 },
    links: [parent, second], flags });

export function homeWorldLinkedCases() {
  const scenarios = [];
  const owner = 32769, otherOwner = 32773, target = 32770;
  const next = 65538, third = 98306, other = 32771, missing = 32772;
  const add = (name, steps, identities = [
    owner, otherOwner, target, next, third, other, missing,
  ]) => scenarios.push({ name, identities,
    steps: steps.map((step, index) => ({
      name: `${name}/${index}`, records: [], deleted: [], complete: true, ...step,
    })) });
  for (const fullRecord of [false, true]) {
    const links = value => fullRecord ? linkedFull(owner, value)
      : sparse(owner, [[29, number(1.25)], [30, number(-2.5)],
        ...linkedFields(value).filter(([id]) => id < 100),
        [32, angle(1234)], ...linkedFields(value).filter(([id]) => id >= 100)]);
    add(`${fullRecord ? 'full' : 'sparse'}-exact-reference-lifetime`, [
      { records: [links(target)] },
      { records: [sparse(target)] },
      { deleted: [next] },
      { deleted: [target] },
      { records: [sparse(next)] },
      { records: [sparse(target)] },
      { deleted: [next] },
      { records: [sparse(target)] },
      { records: [links(other)] },
      { deleted: [target], records: [sparse(target)] },
      { records: [sparse(other)] },
      { deleted: [owner] },
      { records: [linkedFull(owner, 0)] },
      { deleted: [other] },
      { records: [sparse(other)] },
    ]);
  }
  add('independent-fields-and-installation', [
    { records: [sparse(owner, [[31, handle(target)]])] },
    { records: [sparse(owner, [[100, handle(other)]])] },
    { records: [sparse(owner, [[101, handle(missing)]])] },
    { records: [sparse(target), sparse(other), sparse(missing)] },
    { records: [sparse(owner, [], [7, 27])] },
    { records: [sparse(owner, [[31, handle(other)]])] },
    { records: [sparse(owner, [[100, handle(target)]])] },
    { records: [sparse(owner, [[101, handle(other)]])] },
    { records: [sparse(owner, [[29, number(-7.75)], [30, number(8.5)],
      [32, angle(65535)]])] },
    { deleted: [other] },
    { records: [sparse(other)] },
  ]);
  add('full-linked-without-transform', [
    { records: [full(owner, { links: [target, other] })] },
    { records: [sparse(target), sparse(other)] },
    { records: [full(owner, { links: [other, target] })] },
    { deleted: [target] },
    { records: [sparse(target)] },
    { records: [full(owner, { links: [0, 0] })] },
    { deleted: [other, target] },
    { records: [sparse(other), sparse(target)] },
  ]);
  add('mask-and-skip-component-lists', [
    { records: [linkedFull(owner, target, target, target, 16)] },
    { records: [sparse(target)] },
    { records: [sparse(owner, linkedFields(other), [], 64)] },
    { records: [sparse(other)] },
    { records: [sparse(otherOwner, linkedFields(target), [7, 27], 16)] },
    { deleted: [target] },
    { records: [sparse(target)] },
  ]);
  for (const targetFirst of [false, true]) {
    add(`same-packet-${targetFirst ? 'target-first' : 'owner-first'}`, [
      { records: targetFirst
        ? [sparse(target), linkedFull(owner, target)]
        : [linkedFull(owner, target), sparse(target)] },
      { deleted: [target], records: [sparse(target)] },
    ]);
  }
  for (const value of [0, 1, 32767]) {
    add(`null-identity-${value}`, [
      { records: [linkedFull(owner, value)] },
      { records: [sparse(value || missing)] },
      { records: [sparse(owner, linkedFields(target))] },
      { records: [sparse(target)] },
      { records: [sparse(owner, linkedFields(value))] },
      { deleted: [target] },
      { records: [sparse(target)] },
    ], [owner, target, value || missing]);
  }
  add('view-and-linked-references-coexist', [
    { records: [full(owner, {
      transform: { x: 9.5, y: -4.25, map: target, angle: 16384 },
      view: { follow: target, entries: [target, other, 0, target], flags: 7 },
      links: [target, target],
    }), sparse(otherOwner, [[31, handle(target)], [44, handle(target)],
      [48, references(3, [[1, target], [2, other], [3, target]])],
      [100, handle(target)], [101, handle(other)]])] },
    { records: [sparse(target), sparse(other)] },
    { records: [sparse(owner, [[31, handle(other)], [44, handle(other)],
      [48, references(2, [[1, other], [2, target]])],
      [100, handle(other)], [101, handle(missing)]])] },
    { records: [sparse(missing)] },
    { deleted: [target] },
    { records: [sparse(target)] },
    { deleted: [owner] },
    { deleted: [target, other, missing] },
    { records: [sparse(target), sparse(other), sparse(missing)] },
    { records: [sparse(otherOwner, [[48, references(0)]])] },
    { deleted: [otherOwner, target, other, missing] },
  ]);
  add('pending-replacement-releases-old-identities', [
    { records: [linkedFull(owner, target, other, missing)] },
    { records: [sparse(owner, linkedFields(third, third, third))] },
    { records: [sparse(target), sparse(other), sparse(missing)] },
    { records: [sparse(third)] },
    { deleted: [owner] },
    { deleted: [third] },
    { records: [sparse(third), linkedFull(owner, 0)] },
  ]);
  add('live-slot-keeps-existing-owner-identity', [
    { records: [linkedFull(owner, target),
      linkedFull(otherOwner, 65537, 65537, 65537)] },
    { records: [sparse(65537, linkedFields(other))] },
    { records: [sparse(target), sparse(other)] },
    { deleted: [65537] },
    { deleted: [owner] },
    { records: [linkedFull(65537, other)] },
    { deleted: [other] },
    { records: [sparse(other)] },
  ], [owner, 65537, otherOwner, target, other]);
  add('self-reference-and-multiple-owners', [
    { records: [linkedFull(owner, owner),
      linkedFull(otherOwner, owner, owner, otherOwner)] },
    { deleted: [owner] },
    { records: [linkedFull(owner, owner)] },
    { deleted: [otherOwner] },
    { deleted: [owner] },
    { records: [linkedFull(otherOwner, owner), linkedFull(owner, otherOwner)] },
    { deleted: [owner, otherOwner] },
  ]);
  for (let size = 1; size <= 6; ++size) {
    const owners = Array.from({ length: size * 5 }, (_, index) => 32788 + index);
    const targets = Array.from({ length: size + 1 }, (_, index) => 32968 + index);
    add(`registry-growth-${size}`, [
      { records: owners.map((id, index) => sparse(id, [
        [31, handle(targets[index % targets.length])],
        [44, handle(targets[(index + 1) % targets.length])],
        [48, references(3, [[1, targets[0]], [2, targets.at(-1)]])],
        [100, handle(targets[(index + 1) % targets.length])],
        [101, handle(targets[(index + 2) % targets.length])],
      ])) },
      ...targets.map(id => ({ records: [sparse(id)] })),
      { deleted: targets },
      ...targets.toReversed().map(id => ({ records: [sparse(id)] })),
      { deleted: owners.filter((_, index) => index % 2 === 0) },
      { deleted: targets },
      { records: targets.map(id => sparse(id)) },
      { deleted: owners },
      { deleted: targets },
      { records: targets.map(id => sparse(id)) },
    ], [...owners, ...targets]);
  }
  add('partial-full-linked-keeps-prior-mutations', [
    { records: [sparse(target), sparse(other), linkedFull(owner, target)] },
    { records: [linkedFull(owner, other, other, other).subarray(0, -4)],
      omitRecordTerminator: true, complete: false },
    { records: [sparse(owner, [[101, handle(target)]])] },
  ]);
  add('partial-trailer-keeps-complete-entity-block', [
    { records: [linkedFull(owner, target)], trailerBytes: 0, complete: false },
    { records: [sparse(target)] },
    { deleted: [target], records: [sparse(owner, linkedFields(other))],
      trailerBytes: 2, complete: false },
    { records: [sparse(other)] },
  ]);
  return scenarios;
}

function dispatch(state, step, tick) {
  const body = Buffer.concat([
    variable(step.deleted.length), byte(0), ...step.deleted.map(handle), byte(0),
    ...step.records, ...(step.omitRecordTerminator ? [] : [fixed(0)]),
  ]);
  const packet = Buffer.concat([
    variable(tick), variable(0), variable(body.length), body,
    Buffer.alloc(step.trailerBytes ?? 6),
  ]);
  const queue = state.alloc(12), data = state.alloc(packet.length + 1);
  new Uint8Array(state.e.Nf.buffer).set(packet, data);
  state.put(queue, data);
  state.put(queue + 4, packet.length);
  state.put(queue + 8, (0x80000000 | (packet.length + 1)) >>> 0);
  state.put(state.world + 1840, 1);
  state.put(state.world + 1844, 1);
  state.put(state.world + 1848, queue);
  state.view().setUint8(state.world + 1864, 0);
  state.e.observe_consumeWorld(state.world);
  assert.equal(state.get(state.world + 1840), 0, 'Original queue consumed');
  return packet.toString('hex');
}

function projection(state, identities) {
  const { get, view } = state;
  const reference = at => {
    const destination = get(at);
    return destination ? get(destination + 28) : 0;
  };
  const entities = identities.map(handle => {
    const chunk = get(state.world + 1512 + ((handle >>> 7) & 252));
    const at = chunk ? chunk + (handle & 511) * 408 : 0;
    const live = Boolean(at && get(at + 28) === handle);
    const transform = live ? get(at + 84) : 0;
    return { handle, live,
      transform: transform ? {
        xBits: get(transform + 12), yBits: get(transform + 16),
        map: reference(transform + 20),
        angleBits: view().getBigUint64(transform + 32, true).toString(),
      } : null,
      links: live && (view().getUint8(at + 60) & 4)
        ? { parent: reference(at + 136), second: reference(at + 148) } : null,
    };
  });
  const count = get(state.world + 584), entries = get(state.world + 592);
  const views = Array.from({ length: count }, (_, index) => {
    const component = get(entries + index * 4);
    return { handle: get(get(component) + 28), follow: reference(component + 12),
      references: Array.from({ length: get(component + 80) },
        (_, at) => reference(get(component + 88) + at * 12)),
      flags: view().getUint8(component + 164) };
  });
  return { entities, views };
}

const sources = [
  'client/net/home_world.cpp', 'client/net/world_view_decode.cpp',
  'client/net/world_transform_decode.cpp', 'client/net/packet_reader.cpp',
];
const driver = 'tests/client/home-world-linked-probe-driver.cpp';
const candidateFiles = [...sources, 'client/net/home_world.hpp',
  'client/net/world_view_decode.hpp', 'client/net/world_transform_decode.hpp',
  'client/net/packet_reader.hpp', 'client/net/wire/protocol.hpp', driver];
function execute(command, args, input, environment) {
  const result = spawnSync(command, args, { cwd: root, input, env: environment,
    encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

export async function probeHomeWorldLinked({
  emscripten = false, sanitized = false, originalOnly = false,
} = {}) {
  assert(!(emscripten && sanitized));
  const original = await loadOriginal();
  assert.equal(original.instrumentation.kind, 'exports-only');
  assert(original.unchangedSections.some(section => section.id === 10));
  assert(original.unchangedSections.some(section => section.id === 11));
  const cases = homeWorldLinkedCases(), observations = [];
  for (const scenario of cases) {
    const state = await makeWorld(original.module);
    assert.equal(state.get(state.renderer), 0,
      'Transform snapshot sampling stays disconnected');
    for (const [index, step] of scenario.steps.entries()) {
      const packetHex = dispatch(state, step, index + 1);
      observations.push({ name: step.name, reset: index === 0,
        identities: scenario.identities, packetHex, complete: step.complete,
        expected: projection(state, scenario.identities) });
    }
  }
  if (originalOnly) return observations;
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-world-linked-'));
  const environment = { ...process.env,
    EM_CACHE: path.join(root, 'build/client/emscripten-cache'), EM_FROZEN_CACHE: '1' };
  try {
    const compiler = emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++';
    const compilerVersion = execute(compiler, ['--version'], undefined, environment);
    const sdk = emscripten
      ? await verifyProbeSdk(compiler, compilerVersion, environment) : undefined;
    const binary = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(compiler, ['-std=c++20', sanitized ? '-O1' : '-O2',
      '-Wall', '-Wextra', '-Werror', '-fno-exceptions', '-fno-rtti',
      '-fno-fast-math', '-ffp-contract=off', '-Iclient',
      ...(sanitized ? ['-g', '-fsanitize=address,undefined',
        '-fno-omit-frame-pointer'] : []),
      driver, ...sources,
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', binary], undefined, environment);
    const input = observations.map(row => [
      Number(row.reset), row.identities.length, ...row.identities, row.packetHex,
    ].join(' ')).join('\n') + '\n';
    const outputs = execute(emscripten ? process.execPath : binary,
      emscripten ? [binary] : [], input, environment).trimEnd().split('\n')
      .map(line => JSON.parse(line));
    assert.equal(outputs.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = outputs[index];
      row.matches = row.complete === row.candidate.complete &&
        isDeepStrictEqual(row.expected, row.candidate.projection);
      if (!row.matches) mismatches.push(row.name);
    }
    return {
      schema: 'client.home-world-linked-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      instrumentation: original.instrumentation,
      unchangedSections: original.unchangedSections,
      originFunctions: original.originFunctions,
      instrumentedSha256: original.instrumentedSha256,
      runtime: emscripten ? 'emscripten-node' : sanitized ? 'native-sanitized' : 'native',
      compilerVersion: compilerVersion.split('\n')[0], sdk,
      dependencies: [...await Promise.all([...candidateFiles,
        'tools/client/recovery/home-world-linked-probe.mjs',
        'tools/client/recovery/world-probe.mjs'].map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))), ...original.driverDependencies],
      scenarios: cases.length, frames: observations.length,
      partialFrames: observations.filter(row => !row.complete).length,
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Only exports are added; all original code and data sections are unchanged.',
        'The unmodified world queue consumer runs with explicit subsystem fixtures, not browser startup.',
        'The Transform pool owner stays disconnected: no snapshot composition or animation sampling is executed.',
        'Partial frames compare retained field/reference mutations, not original error-return classification.',
        'The second component27 relation remains neutrally named; its broader purpose is not inferred.',
        'Production allocation limits, allocation failures, arbitrary malformed fields, transport protection, authorization and rendering remain outside this comparison.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const originalOnly = process.argv.includes('--original-only');
  const report = await probeHomeWorldLinked({
    emscripten: process.argv.includes('--emscripten'),
    sanitized: process.argv.includes('--sanitized'), originalOnly,
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n',
    { flag: 'wx' });
  console.log(originalOnly ? `${report.length} original frames`
    : `${report.scenarios} scenarios; ${report.frames} frames; ${report.mismatches.length} mismatches`);
  process.exitCode = !originalOnly && report.mismatches.length ? 1 : 0;
}
