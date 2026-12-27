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
const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const firstHandle = 32769, reusedHandle = 65537, otherHandle = 32770;
const progressBits = 0x3f800000, phaseBits = 0x3e800000;
const steps = [
  ['install', 'packet', firstHandle],
  ['warm-cache', 'draw', firstHandle],
  ['absent-tick', 'packet', firstHandle],
  ['draw-retained', 'draw', firstHandle],
  ['delete-first', 'packet', firstHandle],
  ['draw-deleted', 'draw', firstHandle],
  ['reuse-same-slot', 'packet', reusedHandle],
  ['draw-reused', 'draw', reusedHandle],
  ['delete-stale-generation', 'packet', reusedHandle],
  ['draw-after-stale-delete', 'draw', reusedHandle],
  ['delete-current', 'packet', reusedHandle],
  ['draw-after-current-delete', 'draw', reusedHandle],
  ['install-other-slot', 'packet', otherHandle],
  ['draw-other-slot', 'draw', otherHandle],
  ['delete-other-slot', 'packet', otherHandle],
  ['draw-other-deleted', 'draw', otherHandle],
];

export function webLifecycleInputs() {
  return { schema: 'florr.web-lifecycle-inputs/1', build: layout.buildHash,
    radius: 25.5, position: [-456.75, 123.25], dt: 16, parentAlpha: 1,
    rootTranslation: [0, 0], clockMilliseconds: 1000,
    internalDrawPrecondition: { styleVisible: true, progressBits, phaseBits },
    seededDraws: ['warm-cache', 'draw-reused', 'draw-other-slot'],
    steps: steps.map(([id, kind, handle]) => ({ id, kind, handle })),
    scenarios: [false, true].flatMap(arriving => [0, 1, 2, 3].map(value => ({
      id: `${Number(arriving)}-${value}`, arriving, value,
    }))) };
}

function handleBytes(handle) {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(((handle << 17) | (handle >>> 15)) >>> 0);
  return bytes;
}

function fullRecord(handle, scenario, fixture) {
  const coordinates = Buffer.alloc(12);
  coordinates.writeFloatLE(fixture.radius, 0);
  coordinates.writeFloatLE(fixture.position[0], 4);
  coordinates.writeFloatLE(fixture.position[1], 8);
  return Buffer.concat([handleBytes(handle),
    Buffer.from([202 ^ (scenario.arriving ? 128 : 0), 5, 2, 1, 3]),
    coordinates, handleBytes(0), Buffer.alloc(2)]);
}

function webRecord(handle, value) {
  return Buffer.concat([handleBytes(handle), Buffer.from([203, 1, 26, 2, 0, 8, 33, value, 1])]);
}

function commands(state) {
  const bytes = state.get(layout.globals.canvasCommandBytes);
  const raw = Buffer.from(new Uint8Array(state.e.Nf.buffer,
    state.get(layout.globals.canvasCommands), bytes));
  const decoded = decodeCanvasCommands(raw);
  const operands = command => command.operands.map(operand => operand.value);
  return { bytes, sha256: hash(raw), hex: raw.toString('hex'),
    opcodeCounts: Object.fromEntries([...new Set(decoded.map(command => command.opcode))]
      .sort((a, b) => a - b).map(opcode => [opcode,
        decoded.filter(command => command.opcode === opcode).length])),
    creates: decoded.filter(command => command.opcode === 0).map(operands),
    composites: decoded.filter(command => command.opcode === 36
      && command.operands[0].value === 0).map(operands),
    rootAlphas: decoded.filter(command => command.opcode === 25
      && command.operands[0].value === 0).map(operands) };
}

function snapshot(state, handle, trackedComponent) {
  const { get, view, e } = state, entity = state.entity(handle), owner = get(entity);
  const webCount = get(owner + 756), entries = get(owner + 764);
  assert(webCount <= 16, 'Probe snapshot Web pool bound');
  const live = Array.from({ length: webCount }, (_, index) => get(entries + index * 4));
  const component = live.find(address => get(address) === entity) ?? 0;
  const raw = (address, bytes) => Buffer.from(new Uint8Array(e.Nf.buffer, address, bytes)).toString('hex');
  return { entity, entityHandle: get(entity + 28), owner,
    entityHex: raw(entity, 408), flags: get(entity + 56),
    style: get(entity + 80), transform: get(entity + 84), webCount, entries,
    liveComponentAddresses: live,
    activeWeb: component ? { address: component, ownerEntity: get(component),
      value: view().getUint8(component + 12), progressBits: get(component + 20),
      phaseBits: get(component + 24), hex: raw(component, 32) } : null,
    trackedComponent: trackedComponent ? {
      address: trackedComponent, hex: raw(trackedComponent, 32),
    } : null };
}

export async function probeWebLifecycle() {
  const fixture = webLifecycleInputs(), original = await loadOriginal(), observations = [];
  assert.equal(original.instrumentation.kind, 'exports-only');
  for (const scenario of fixture.scenarios) {
    const state = await makeWorld(original.module), { e, get, put, alloc, view } = state;
    const context = alloc(272), system = state.world + 24936;
    put(state.world, state.world);
    for (const [offset, value] of [[32, -10000], [36, -10000], [40, 20000], [44, 20000]]) {
      view().setFloat32(system + offset, value, true);
    }
    let trackedComponent = 0;
    const frames = [];
    for (const step of fixture.steps) {
      put(layout.globals.canvasCommandBytes, 0);
      const importStart = state.calls.length;
      let packetHex = null, precondition = null;
      if (step.kind === 'packet') {
        if (['install', 'reuse-same-slot', 'install-other-slot'].includes(step.id)) {
          packetHex = state.enqueue([fullRecord(step.handle, scenario, fixture),
            webRecord(step.handle, scenario.value)]);
        } else {
          const deleted = step.id === 'delete-first' || step.id === 'delete-stale-generation'
            ? [firstHandle] : step.id === 'delete-current' ? [reusedHandle]
              : step.id === 'delete-other-slot' ? [otherHandle] : [];
          packetHex = state.enqueue([], { deleted });
        }
      } else {
        if (fixture.seededDraws.includes(step.id)) {
          const before = snapshot(state, step.handle, trackedComponent);
          assert(before.activeWeb && before.style, 'Seeded draw requires live native components');
          precondition = { ...fixture.internalDrawPrecondition,
            component: before.activeWeb.address, style: before.style };
          view().setUint8(before.style + 24, 1);
          put(before.activeWeb.address + 20, progressBits);
          put(before.activeWeb.address + 24, phaseBits);
        }
        new Uint8Array(e.Nf.buffer).fill(0, context, context + 272);
        for (const offset of [0, 12, 24, 36]) view().setFloat32(context + offset, 1, true);
        view().setFloat32(context + 16, fixture.rootTranslation[0], true);
        view().setFloat32(context + 20, fixture.rootTranslation[1], true);
        view().setFloat64(context + 168, fixture.parentAlpha, true);
        e.observe_drawEntity(system, context, state.entity(step.handle), fixture.dt);
      }
      const after = snapshot(state, step.handle, trackedComponent);
      if (!trackedComponent && after.activeWeb) {
        trackedComponent = after.activeWeb.address;
        after.trackedComponent = { address: trackedComponent, hex: after.activeWeb.hex };
      }
      frames.push({ ...step, packetHex, precondition, after, commands: commands(state),
        imports: state.calls.slice(importStart) });
    }
    observations.push({ ...scenario, frames, constructorImports: state.calls.slice(0,
      state.calls.length - frames.reduce((sum, frame) => sum + frame.imports.length, 0)) });
  }
  const dependencies = ['tools/client/recovery/world-probe.mjs',
    'tools/client/recovery/canvas-commands.mjs'];
  return { schema: 'florr.web-lifecycle-original/1', role: 'original', build: fixture.build,
    originalSha256: layout.wasmSha256, jsSha256: original.jsSha256,
    instrumentation: original.instrumentation, instrumentedSha256: original.instrumentedSha256,
    unchangedSections: original.unchangedSections, originFunctions: original.originFunctions,
    driver: { path: 'tools/client/recovery/web-lifecycle-probe.mjs',
      sha256: hash(await readFile(fileURLToPath(import.meta.url))),
      dependencies: [...original.driverDependencies, ...await Promise.all(dependencies.map(async relative => ({
        path: relative, sha256: hash(await readFile(path.join(root, relative))),
      })))] },
    environment: { node: process.version, v8: process.versions.v8, platform: process.platform,
      architecture: process.arch, osRelease: os.release(), endianness: os.endianness() },
    inputFixture: fixture, inputFixtureSha256: hash(JSON.stringify(fixture)), observations,
    result: 'observed-not-accepted',
    gaps: [
      'The packet decoder and entity renderer execute original bodies through exports-only instrumentation.',
      'Clock, viewport, root context and seeded animation/style values are explicit subsystem preconditions.',
      'Reading detached storage does not establish a live component or a native deallocation boundary.',
      'Cache survival is bounded to these deletion/reuse inputs and this original Wasm instance.',
      'Fresh instances are observed; native cache destruction, renderer replacement and resource-loss paths remain unknown.',
      'No natural browser entry, screenshot, candidate execution or whole-client acceptance is claimed.',
    ] };
}

async function main() {
  const args = process.argv.slice(2);
  if (args.length === 1 && args[0] === '--help') {
    console.log('Usage: node tools/client/recovery/web-lifecycle-probe.mjs --out <new-directory>');
    return;
  }
  assert(args.length === 2 && args[0] === '--out' && args[1] && !args[1].startsWith('--'),
    'Expected --out and a new directory');
  const out = path.resolve(args[1]);
  await mkdir(path.dirname(out), { recursive: true });
  await mkdir(out);
  const report = await probeWebLifecycle();
  await writeFile(path.join(out, 'observations.json'), `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Original Web lifecycle: ${report.observations.length} scenarios; ${out}`);
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try { await main(); }
  catch (error) { console.error(error.stack); process.exitCode = 1; }
}
