import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { runtimeLayout as layout } from '../runtime-layout.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';
import { loadOriginal, makeWorld } from './world-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const relativeDriver = 'tools/client/recovery/web-lifecycle-boundaries-probe.mjs';
const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const first = 32769, second = 32770, third = 32771, reused = 65538;
const floatBits = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
};
const packet = (id, records = [], deleted = []) => ({ id, kind: 'packet', records, deleted });
const install = (handle, value, arriving) => ({ kind: 'install', handle, value, arriving });
const update = (handle, value) => ({ kind: 'web', handle, value });
const seed = (id, handle, progress, phase) => ({
  id, kind: 'seed', handle, styleVisible: true,
  progressBits: floatBits(progress), phaseBits: floatBits(phase),
});
const draw = (id, handle) => ({ id, kind: 'draw', handle });

function simultaneousScenario(arriving) {
  return {
    id: `simultaneous-${Number(arriving)}`, family: 'simultaneous', arriving,
    handles: [first, second, third, reused],
    steps: [
      packet('attach-three', [install(first, 2, arriving), install(second, 3, arriving),
        install(third, 0, arriving)]),
      seed('seed-first', first, 0.125, 10), seed('seed-second', second, 0.5, 20),
      seed('seed-third', third, 0.75, 30),
      draw('draw-first', first), draw('draw-second', second), draw('draw-third', third),
      packet('absent-three'), packet('delete-middle', [], [second]),
      draw('draw-first-after-middle-delete', first),
      draw('draw-third-after-middle-delete', third),
      packet('repeat-middle-delete', [], [second]),
      packet('reuse-middle', [install(reused, 1, arriving)]),
      seed('seed-reused', reused, 1, 40), draw('draw-reused', reused),
      packet('delete-stale-middle', [], [second]),
      draw('draw-old-slot-reference', second),
      packet('delete-first', [], [first]),
      draw('draw-third-after-first-delete', third),
      draw('draw-reused-after-first-delete', reused),
      packet('delete-remaining', [], [third, reused]),
      draw('draw-deleted-first', first),
    ],
  };
}

function updatesScenario(arriving) {
  return {
    id: `value-updates-${Number(arriving)}`, family: 'value-updates', arriving,
    handles: [first],
    steps: [
      packet('attach', [install(first, 2, arriving)]),
      seed('seed-animation', first, 0.625, 123.5),
      ...Array.from({ length: 256 }, (_, value) =>
        packet(`value-${value}`, [update(first, value)])),
      ...[0, 1, 2, 3, 255].flatMap(value => [
        packet(`draw-value-${value}-update`, [update(first, value)]),
        draw(`draw-value-${value}`, first),
      ]),
    ],
  };
}

function unsupportedFullRecordScenario(arriving) {
  return {
    id: `unsupported-repeat-full-record-${Number(arriving)}`, family: 'unsupported-full-record',
    arriving, supportedInput: false, handles: [first],
    steps: [
      packet('attach', [install(first, 255, arriving)]),
      seed('seed-animation', first, 0.625, 123.5),
      packet('repeat-full-record', [install(first, 255, arriving)]),
    ],
  };
}

function generationsScenario() {
  const next = 65537, highest = 0xffff8001, maximum = 0xffffffff;
  const lastInChunk = 32768 + 511, firstInNextChunk = 32768 + 512;
  return {
    id: 'generation-boundaries', family: 'generation-boundaries',
    handles: [first, second, next, highest, lastInChunk, firstInNextChunk, maximum],
    steps: [
      packet('delete-before-allocation', [], [0, 1, 32767, first, firstInNextChunk, maximum]),
      packet('attach-first', [install(first, 2, false)]),
      seed('seed-first', first, 1, 0.25), draw('draw-first', first),
      packet('delete-invalid-low-handles', [], [0, 1, 32767]),
      packet('delete-unattached-same-chunk', [], [second, lastInChunk]),
      packet('delete-unallocated-chunks', [], [firstInNextChunk, maximum]),
      packet('delete-wrong-generation', [], [next, highest, 0x80000001]),
      draw('draw-after-guard-deletes', first),
      packet('delete-current', [], [first]),
      packet('repeat-current-delete', [], [first]),
      packet('attach-next-generation', [install(next, 3, false)]),
      seed('seed-next', next, 1, 0.25),
      packet('delete-previous-generation', [], [first]),
      draw('draw-previous-slot-reference', first),
      packet('delete-next-generation', [], [next]),
      packet('attach-highest-generation', [install(highest, 1, false)]),
      seed('seed-highest', highest, 1, 0.25),
      packet('delete-lower-generations', [], [first, next, 0x80000001]),
      draw('draw-highest-generation', highest),
      packet('delete-highest-generation', [], [highest]),
      packet('attach-chunk-boundaries', [install(lastInChunk, 0, false),
        install(firstInNextChunk, 1, false), install(maximum, 3, false)]),
      seed('seed-last-in-chunk', lastInChunk, 1, 1),
      seed('seed-first-in-next-chunk', firstInNextChunk, 1, 2),
      seed('seed-maximum', maximum, 1, 3),
      draw('draw-last-in-chunk', lastInChunk),
      draw('draw-first-in-next-chunk', firstInNextChunk),
      draw('draw-maximum', maximum),
      packet('delete-chunk-boundaries', [], [lastInChunk, firstInNextChunk, maximum]),
      packet('repeat-chunk-boundaries-delete', [], [lastInChunk, firstInNextChunk, maximum]),
      draw('draw-deleted-maximum-slot', maximum),
    ],
  };
}

export function webLifecycleBoundaryInputs() {
  return {
    schema: 'florr.web-lifecycle-boundary-inputs/1', build: layout.buildHash,
    radius: 25.5, position: [-456.75, 123.25], dt: 16, parentAlpha: 1,
    rootTranslation: [0, 0], clockMilliseconds: 1000,
    snapshot: { maximumLiveComponents: 16, componentPrefixBytes: 32, entityStride: 408,
      componentAllocationBytesFromStaticAnalysis: 460 },
    scenarios: [simultaneousScenario(false), simultaneousScenario(true),
      updatesScenario(false), updatesScenario(true), generationsScenario(),
      unsupportedFullRecordScenario(false), unsupportedFullRecordScenario(true)],
  };
}

function handleBytes(handle) {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(((handle << 17) | (handle >>> 15)) >>> 0);
  return bytes;
}

function fullRecord(record, fixture) {
  const coordinates = Buffer.alloc(12);
  coordinates.writeFloatLE(fixture.radius, 0);
  coordinates.writeFloatLE(fixture.position[0], 4);
  coordinates.writeFloatLE(fixture.position[1], 8);
  return Buffer.concat([handleBytes(record.handle),
    Buffer.from([202 ^ (record.arriving ? 128 : 0), 5, 2, 1, 3]),
    coordinates, handleBytes(0), Buffer.alloc(2)]);
}

function webRecord(record) {
  return Buffer.concat([handleBytes(record.handle),
    Buffer.from([203, 1, 26, 2, 0, 8, 33, record.value, 1])]);
}

function entityAddress(state, handle) {
  const chunk = state.get(state.world + 1512 + ((handle >>> 7) & 252));
  return chunk ? chunk + (handle & 511) * 408 : 0;
}

function commands(state) {
  const bytes = state.get(layout.globals.canvasCommandBytes);
  const raw = Buffer.from(new Uint8Array(state.e.Nf.buffer,
    state.get(layout.globals.canvasCommands), bytes));
  const decoded = decodeCanvasCommands(raw);
  const operands = command => command.operands.map(operand => operand.value);
  const selected = opcode => decoded.filter(command => command.opcode === opcode).map(operands);
  return { bytes, sha256: hash(raw), hex: raw.toString('hex'),
    opcodes: decoded.map(command => command.opcode), creates: selected(0), releases: selected(1),
    composites: decoded.filter(command => command.opcode === 36
      && command.operands[0].value === 0).map(operands),
    rootAlphas: decoded.filter(command => command.opcode === 25
      && command.operands[0].value === 0).map(operands) };
}

function snapshot(state, handles, fixture) {
  const owner = state.world + 8, count = state.get(owner + 756), entries = state.get(owner + 764);
  assert(count <= fixture.snapshot.maximumLiveComponents, 'Web live pool snapshot bound');
  const prefix = address => Buffer.from(new Uint8Array(state.e.Nf.buffer, address,
    fixture.snapshot.componentPrefixBytes)).toString('hex');
  const live = Array.from({ length: count }, (_, index) => {
    const address = state.get(entries + index * 4), entity = state.get(address);
    assert(entity && state.get(entity) === owner, 'Live Web component owner');
    return { address, entity, handle: state.get(entity + 28), poolIndex: state.view().getUint16(address + 4, true),
      attachedTick: state.get(address + 8), value: state.view().getUint8(address + 12),
      progressBits: state.get(address + 20), phaseBits: state.get(address + 24),
      prefixHex: prefix(address) };
  });
  const slots = [...new Set(handles.map(handle => handle & 32767))].map(slot => {
    const entity = entityAddress(state, slot);
    const active = entity ? live.find(component => component.entity === entity) : undefined;
    return { slot, entity, storedHandle: entity ? state.get(entity + 28) : null,
      flags: entity ? state.get(entity + 56) : null,
      style: entity ? state.get(entity + 80) : null,
      transform: entity ? state.get(entity + 84) : null,
      component: active?.address ?? null };
  });
  return { owner, count, entries, live, slots };
}

function applySeed(state, step, fixture) {
  const before = snapshot(state, [step.handle], fixture), slot = before.slots[0];
  const component = before.live.find(value => value.entity === slot.entity);
  assert(component && slot.style, 'Animation precondition requires live original components');
  state.view().setUint8(slot.style + 24, Number(step.styleVisible));
  state.put(component.address + 20, step.progressBits);
  state.put(component.address + 24, step.phaseBits);
  return { style: slot.style, component: component.address, styleVisible: step.styleVisible,
    progressBits: step.progressBits, phaseBits: step.phaseBits };
}

function queuedPacket(state) {
  const queue = state.get(state.world + 1848);
  if (!queue) return null;
  const address = state.get(queue), bytes = state.get(queue + 4);
  assert(bytes <= 1 << 20 && address + bytes <= state.e.Nf.buffer.byteLength,
    'Queued packet diagnostic bound');
  return Buffer.from(new Uint8Array(state.e.Nf.buffer, address, bytes)).toString('hex');
}

async function runScenario(module, fixture, scenario) {
  const state = await makeWorld(module), context = state.alloc(272), system = state.world + 24936;
  state.put(state.world, state.world);
  for (const [offset, value] of [[32, -10000], [36, -10000], [40, 20000], [44, 20000]]) {
    state.view().setFloat32(system + offset, value, true);
  }
  const constructorImports = state.calls.slice(), frames = [];
  for (const step of scenario.steps) {
    state.put(layout.globals.canvasCommandBytes, 0);
    const before = snapshot(state, scenario.handles, fixture), importStart = state.calls.length;
    let packetHex = null, precondition = null, failure = null;
    try {
      if (step.kind === 'packet') {
        const records = step.records.flatMap(record => record.kind === 'install'
          ? [fullRecord(record, fixture), webRecord(record)] : [webRecord(record)]);
        packetHex = state.enqueue(records, { deleted: step.deleted });
      } else if (step.kind === 'seed') {
        precondition = applySeed(state, step, fixture);
      } else {
        assert.equal(step.kind, 'draw', 'Declared observation action');
        const entity = entityAddress(state, step.handle);
        assert(entity, 'Direct draw requires an allocated entity slot');
        new Uint8Array(state.e.Nf.buffer).fill(0, context, context + 272);
        for (const offset of [0, 12, 24, 36]) state.view().setFloat32(context + offset, 1, true);
        state.view().setFloat32(context + 16, fixture.rootTranslation[0], true);
        state.view().setFloat32(context + 20, fixture.rootTranslation[1], true);
        state.view().setFloat64(context + 168, fixture.parentAlpha, true);
        state.e.observe_drawEntity(system, context, entity, fixture.dt);
      }
    } catch (error) {
      failure = { name: error.name, message: error.message, stack: error.stack,
        stoppedAfterOriginalFailure: true };
      if (step.kind === 'packet') packetHex = queuedPacket(state);
    }
    frames.push({ id: step.id, kind: step.kind, handle: step.handle ?? null, packetHex,
      precondition, before, after: snapshot(state, scenario.handles, fixture),
      commands: commands(state), imports: state.calls.slice(importStart), failure });
    if (failure) break;
  }
  return { id: scenario.id, family: scenario.family,
    supportedInput: scenario.supportedInput !== false, constructorImports, frames,
    completed: frames.length === scenario.steps.length && !frames.at(-1)?.failure };
}

async function dependencyIdentities() {
  const files = [relativeDriver, 'tools/client/recovery/world-probe.mjs',
    'tools/client/recovery/canvas-commands.mjs', 'tools/client/runtime-layout.mjs',
    'tools/client/recovery/web-render-inputs.mjs'];
  return Promise.all(files.map(async file => ({
    path: file, sha256: hash(await readFile(path.join(root, file))),
  })));
}

export async function probeWebLifecycleBoundaries({ repeat = 3 } = {}) {
  assert(Number.isInteger(repeat) && repeat >= 1 && repeat <= 3, 'Bounded repeat count');
  const dependencies = await dependencyIdentities(), fixture = webLifecycleBoundaryInputs();
  const original = await loadOriginal();
  assert.equal(original.instrumentation.kind, 'exports-only');
  const runs = [];
  for (let ordinal = 0; ordinal < repeat; ++ordinal) {
    const scenarios = [];
    for (const scenario of fixture.scenarios) {
      scenarios.push(await runScenario(original.module, fixture, scenario));
    }
    runs.push({ ordinal, scenarios });
  }
  assert.deepEqual(await dependencyIdentities(), dependencies, 'Observation driver inputs changed during execution');
  const runHashes = runs.map(run => hash(JSON.stringify(run.scenarios)));
  return {
    schema: 'florr.web-lifecycle-boundaries-original/1', role: 'original', build: fixture.build,
    originalSha256: layout.wasmSha256, jsSha256: original.jsSha256,
    instrumentation: original.instrumentation, instrumentedSha256: original.instrumentedSha256,
    unchangedSections: original.unchangedSections, originFunctions: original.originFunctions,
    driver: { ...dependencies[0], dependencies: dependencies.slice(1) },
    environment: { node: process.version, v8: process.versions.v8, platform: process.platform,
      architecture: process.arch, osRelease: os.release(), endianness: os.endianness() },
    inputFixture: fixture, inputFixtureSha256: hash(JSON.stringify(fixture)), runs,
    failures: runs.flatMap(run => run.scenarios.flatMap(scenario =>
      scenario.frames.filter(frame => frame.failure).map(frame => ({
        run: run.ordinal, scenario: scenario.id, step: frame.id, ...frame.failure,
      })))),
    stability: { runHashes, identical: runHashes.every(value => value === runHashes[0]) },
    result: 'observed-not-accepted', comparisonEligible: false, semanticAcceptance: false,
    gaps: [
      'This is an original-only subsystem observation, not candidate execution or acceptance.',
      'Original packet decoder and draw bodies are unchanged; only function exports are appended.',
      'Clock, viewport, root context and animation/style seeds are explicit subsystem preconditions.',
      'The 32-byte prefix is an observation slice, not the full 460-byte native allocation or a live-state proof after detach.',
      'Direct draw resolves an entity slot; it does not apply the packet decoder generation guard.',
      'Repeated fresh full-record fixtures on a live handle are unsupported negative inputs; their native traps are retained without continuation.',
      'Cache survival is bounded to these inputs in each original Wasm instance.',
      'Native cache destruction, renderer replacement, resource loss, natural browser entry and pixels remain unobserved.',
      'These are ordinary Wasm/runtime observations, not REA Evidence.',
    ],
  };
}

export async function recordWebLifecycleBoundaries(out) {
  const directory = path.resolve(out);
  await mkdir(path.dirname(directory), { recursive: true });
  await mkdir(directory);
  const report = await probeWebLifecycleBoundaries();
  const bytes = Buffer.from(`${JSON.stringify(report, null, 2)}\n`);
  await writeFile(path.join(directory, 'observations.json'), bytes, { flag: 'wx' });
  const driver = await readFile(fileURLToPath(import.meta.url));
  await writeFile(path.join(directory, 'driver.mjs'), driver, { flag: 'wx' });
  const summary = {
    schema: 'florr.web-lifecycle-boundaries-summary/1', originalSha256: report.originalSha256,
    driver: report.driver, inputFixtureSha256: report.inputFixtureSha256,
    observations: { path: 'observations.json', bytes: bytes.length, sha256: hash(bytes) },
    scenarios: report.inputFixture.scenarios.length,
    actionsPerRun: report.inputFixture.scenarios.reduce((sum, scenario) => sum + scenario.steps.length, 0),
    runs: report.runs.length, stability: report.stability, failures: report.failures,
    comparisonEligible: false, semanticAcceptance: false, result: 'observed-not-accepted',
  };
  await writeFile(path.join(directory, 'summary.json'), `${JSON.stringify(summary, null, 2)}\n`, { flag: 'wx' });
  return summary;
}

async function main() {
  const args = process.argv.slice(2);
  if (args.length === 1 && args[0] === '--help') {
    console.log(`Usage: node ${relativeDriver} --out <new-directory>`);
    return;
  }
  assert(args.length === 2 && args[0] === '--out' && args[1] && !args[1].startsWith('--'),
    'Expected --out and a new output directory');
  const summary = await recordWebLifecycleBoundaries(args[1]);
  console.log(`Original Web lifecycle boundaries: ${summary.scenarios} scenarios, `
    + `${summary.actionsPerRun} actions/run, ${summary.runs} runs, stable=${summary.stability.identical}`);
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try { await main(); }
  catch (error) { console.error(error.stack); process.exitCode = 1; }
}
