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
const sparse = (id, fields = [], components = []) => Buffer.concat([
  handle(id), byte(203),
  indexed(components.map(component => [component, Buffer.alloc(0)])),
  indexed(fields),
]);
const references = (count, updates = []) =>
  Buffer.concat([variable(count), ...(count ? [indexed(updates.map(
    ([index, identity]) => [index, handle(identity)]))] : [])]);
const fullView = (id, follow, entries = [], flags = 0) => Buffer.concat([
  handle(id), byte(202), indexed([[13, Buffer.alloc(0)]]),
  handle(follow), byte(0), byte(0), byte(0), fixed(0), variable(entries.length),
  ...entries.map(handle), byte(0), fixed(0), fixed(0x3f800000), byte(flags),
]);
const fullScene = (id, values) => Buffer.concat([
  handle(id), byte(202), indexed([[1, Buffer.alloc(0)]]), Buffer.from(values),
]);

export function homeWorldLifetimeCases() {
  const scenarios = [];
  const owner = 32769, other = 32773, target = 32770, next = 65538;
  const empty = id => sparse(id);
  const follow = (id, value) => sparse(id, [[44, handle(value)]]);
  const refs = (id, count, updates) => sparse(id, [[48, references(count, updates)]]);
  const add = (name, steps, identities = [owner, other, target, next, 32771, 98306]) =>
    scenarios.push({ name, identities, steps: steps.map((step, index) => ({
      name: `${name}/${index}`, records: [], deleted: [], ...step,
    })) });
  for (const full of [false, true]) {
    const view = () => full ? fullView(owner, target, [target, target, 0])
      : sparse(owner, [[44, handle(target)], [48, references(3,
        [[1, target], [2, target]])]]);
    add(`${full ? 'full' : 'sparse'}-pending-and-generation`, [
      { records: [view()] },
      { records: [empty(target)] },
      { deleted: [next] },
      { deleted: [target] },
      { records: [empty(next)] },
      { deleted: [next] },
      { records: [empty(target)] },
      { deleted: [target] },
      { records: [empty(target)] },
    ]);
    add(`${full ? 'full' : 'sparse'}-live-and-reuse`, [
      { records: [empty(target), view()] },
      { deleted: [target] },
      { records: [empty(target)] },
      { deleted: [owner, target] },
      { records: [empty(target), fullView(owner, 0)] },
    ]);
  }
  add('pending-before-target-in-same-packet', [
    { records: [follow(owner, target), empty(target)] },
    { deleted: [target] },
    { records: [empty(target), follow(owner, target)] },
  ]);
  add('pending-retained-across-unrelated-fields', [
    { records: [follow(owner, target), refs(owner, 3, [[1, target], [3, next]])] },
    { records: [sparse(owner, [[52, byte(7)]])] },
    { records: [empty(target)] },
    { records: [empty(next)] },
    { deleted: [target] },
    { records: [sparse(owner, [[52, byte(3)]])] },
    { records: [empty(target)] },
  ]);
  add('sparse-resize-and-replacement', [
    { records: [refs(owner, 4, [[1, target], [2, next], [4, target]])] },
    { records: [refs(owner, 2, [])] },
    { records: [refs(owner, 4, [[4, 32771]])] },
    { records: [empty(target), empty(32771)] },
    { records: [refs(owner, 4, [[1, 0], [2, 32771], [4, target]])] },
    { deleted: [target, 32771] },
    { records: [refs(owner, 0, [])] },
    { records: [empty(target), empty(32771)] },
  ]);
  add('full-replacement-releases-old-pending', [
    { records: [fullView(owner, target, [target, next, target])] },
    { records: [fullView(owner, 32771, [32771])] },
    { records: [empty(target)] },
    { records: [empty(next)] },
    { records: [empty(32771)] },
    { records: [fullView(owner, 0)] },
    { deleted: [target, 32771] },
    { records: [empty(target), empty(32771)] },
  ]);
  add('multiple-owners-self-and-dense-pool-removal', [
    { records: [fullView(owner, owner, [target, owner, other, target]),
      fullView(other, target, [owner, target, target])] },
    { records: [empty(target)] },
    { deleted: [owner] },
    { deleted: [target] },
    { records: [fullView(owner, other, [other]), empty(target)] },
    { deleted: [other, owner, target] },
    { records: [empty(target), fullView(owner, target, [target])] },
  ]);
  add('stale-target-during-live-slot', [
    { records: [empty(next), follow(owner, target)] },
    { records: [empty(target)] },
    { deleted: [next] },
    { records: [empty(target)] },
    { deleted: [target] },
    { records: [empty(next)] },
    { records: [follow(owner, next)] },
  ]);
  add('null-identities-do-not-bind', [0, 1, 32767].flatMap(identity => [
    { records: [fullView(owner, identity, [identity])] },
    { records: [empty(identity || 32772)] },
  ]));
  const sceneSteps = [{ records: [sparse(target, [], [1])] }];
  for (let value = 0; value < 256; ++value) {
    sceneSteps.push({ records: [sparse(target,
      [[1, byte(value)], [2, byte(value ^ 255)], [3, byte((value + 127) & 255)]])] });
  }
  sceneSteps.push({ records: [fullScene(target, [11, 22, 33])] },
    { records: [sparse(target, [[2, byte(99)]])] }, { deleted: [target] },
    { records: [sparse(next, [], [1])] },
    { records: [fullScene(next, [255, 128, 1])] });
  add('scene-three-bytes', sceneSteps, [target, next]);
  for (let index = 0; index < 20; ++index) {
    const entries = Array.from({ length: 16 + index }, (_, at) =>
      (at % 3 + 1) * 32768 + 20 + at % 8);
    const targets = [...new Set(entries)];
    add(`reference-growth-${index}`, [
      { records: [fullView(owner, entries[0], entries)] },
      ...targets.map(id => ({ records: [empty(id)] })),
      { deleted: targets },
      ...targets.reverse().map(id => ({ records: [empty(id)] })),
      { records: [refs(owner, index, [])] },
      { deleted: targets },
      { records: [fullView(owner, 0)] },
    ], [owner, ...targets]);
  }
  return scenarios;
}

function projection(state, identities) {
  const { get, view } = state;
  const ref = at => {
    const entity = get(at);
    return entity ? get(entity + 28) : 0;
  };
  const count = get(state.world + 584), entries = get(state.world + 592);
  const views = Array.from({ length: count }, (_, index) => {
    const component = get(entries + index * 4);
    return { handle: get(get(component) + 28), follow: ref(component + 12),
      references: Array.from({ length: get(component + 80) },
        (_, at) => ref(get(component + 88) + at * 12)),
      flags: view().getUint8(component + 164) };
  });
  const entities = identities.map(handle => {
    const chunk = get(state.world + 1512 + ((handle >>> 7) & 252));
    const at = chunk ? chunk + (handle & 511) * 408 : 0;
    const live = Boolean(at && get(at + 28) === handle);
    const scene = live ? get(at + 64) : 0;
    return { handle, live, scene: scene
      ? [...new Uint8Array(state.e.Nf.buffer, scene + 12, 3)] : null };
  });
  return { views, entities };
}

const sources = ['client/net/home_world.cpp', 'client/net/world_view_decode.cpp',
  'client/net/world_transform_decode.cpp', 'client/net/packet_reader.cpp'];
const candidateFiles = [...sources, 'client/net/home_world.hpp',
  'client/net/world_view_decode.hpp', 'client/net/world_transform_decode.hpp',
  'client/net/packet_reader.hpp', 'client/net/wire/protocol.hpp',
  'tests/client/home-world-lifetime-probe-driver.cpp'];
const execute = (command, args, input, env) => {
  const result = spawnSync(command, args, { cwd: root, input, env,
    encoding: 'utf8', maxBuffer: 32 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
};

export async function probeHomeWorldLifetime({
  emscripten = false, sanitized = false, originalOnly = false,
} = {}) {
  assert(!(emscripten && sanitized));
  const original = await loadOriginal();
  const observations = [];
  for (const scenario of homeWorldLifetimeCases()) {
    const state = await makeWorld(original.module);
    for (const [index, step] of scenario.steps.entries()) {
      const packetHex = state.enqueue(step.records, { deleted: step.deleted });
      observations.push({ name: step.name, reset: index === 0,
        identities: scenario.identities, packetHex,
        expected: projection(state, scenario.identities) });
    }
  }
  if (originalOnly) return observations;
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-world-lifetime-'));
  const environment = { ...process.env,
    EM_CACHE: path.join(root, 'build/client/emscripten-cache') };
  const compiler = emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++';
  try {
    const compilerVersion = execute(compiler, ['--version'], undefined, environment);
    const sdk = emscripten
      ? await verifyProbeSdk(compiler, compilerVersion, environment) : undefined;
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(compiler, ['-std=c++20', sanitized ? '-O1' : '-O2',
      '-Wall', '-Wextra', '-Werror', '-fno-exceptions', '-fno-rtti',
      '-fno-fast-math', '-ffp-contract=off', '-Iclient',
      ...(sanitized ? ['-g', '-fsanitize=address,undefined',
        '-fno-omit-frame-pointer'] : []),
      'tests/client/home-world-lifetime-probe-driver.cpp', ...sources,
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable], undefined, environment);
    const input = observations.map(row => [
      Number(row.reset), row.identities.length, ...row.identities, row.packetHex,
    ].join(' ')).join('\n') + '\n';
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], input, environment)
      .trimEnd().split('\n').map(line => JSON.parse(line));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = output[index];
      row.matches = isDeepStrictEqual(row.expected, row.candidate);
      if (!row.matches) mismatches.push(row.name);
    }
    return { schema: 'client.home-world-lifetime-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      instrumentation: original.instrumentation,
      unchangedSections: original.unchangedSections,
      originFunctions: original.originFunctions,
      instrumentedSha256: original.instrumentedSha256,
      runtime: emscripten ? 'emscripten-node' : sanitized ? 'native-sanitized' : 'native',
      compilerVersion: compilerVersion.split('\n')[0], sdk,
      dependencies: [...await Promise.all([...candidateFiles,
        'tools/client/recovery/home-world-lifetime-probe.mjs',
        'tools/client/recovery/world-probe.mjs'].map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))), ...original.driverDependencies],
      scenarios: homeWorldLifetimeCases().length, frames: observations.length,
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Only exports are added; all original code and data sections are unchanged.',
        'Snapshot queue and clock preconditions are explicit subsystem fixtures, not browser startup or a live authorized session.',
        'Scene bytes retain neutral names; their complete gameplay meaning is not inferred.',
        'The recovery reference-allocation limit remains distinct from original behavior.',
        'Other reference-bearing components, embedded commands, full scene rendering and authorization remain outside this comparison.',
      ] };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const originalOnly = process.argv.includes('--original-only');
  const report = await probeHomeWorldLifetime({
    emscripten: process.argv.includes('--emscripten'),
    sanitized: process.argv.includes('--sanitized'), originalOnly,
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n',
    { flag: 'wx' });
  console.log(originalOnly ? `${report.length} original frames`
    : `${report.scenarios} scenarios; ${report.frames} frames; ${report.mismatches.length} mismatches`);
  process.exitCode = !originalOnly && report.mismatches.length ? 1 : 0;
}
