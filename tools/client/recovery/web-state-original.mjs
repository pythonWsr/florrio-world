import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadOriginal, makeWorld } from './world-probe.mjs';
import { webStateInputs, webStateHash } from './web-state-inputs.mjs';
import { runtimeLayout as layout } from '../runtime-layout.mjs';

const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const directory = path.dirname(fileURLToPath(import.meta.url));

function handleBytes(handle) {
  const result = Buffer.alloc(4);
  result.writeUInt32LE(((handle << 17) | (handle >>> 15)) >>> 0);
  return result;
}

function full(handle, arriving, radius) {
  const coordinates = Buffer.alloc(12);
  coordinates.writeFloatLE(radius, 0);
  coordinates.writeFloatLE(-456.75, 4);
  coordinates.writeFloatLE(123.25, 8);
  return Buffer.concat([handleBytes(handle), Buffer.from([202 ^ (arriving ? 128 : 0), 5, 2, 1, 3]),
    coordinates, handleBytes(0), Buffer.alloc(2)]);
}

function webValue(handle, value, install) {
  return Buffer.concat([handleBytes(handle), Buffer.from(install
    ? [203, 1, 26, 2, 0, 8, 33, value, 1] : [203, 1, 61, value, 1])]);
}

export async function observeWebState() {
  const fixture = webStateInputs();
  const original = await loadOriginal(), observations = [];
  assert.equal(original.instrumentation.kind, 'exports-only');
  for (const scenario of fixture.scenarios) {
    const state = await makeWorld(original.module);
    const { e, alloc, get, put, view } = state, handle = 32769;
    const initialPacketHex = state.enqueue([full(handle, scenario.arriving, scenario.radius),
      webValue(handle, scenario.frames[0].value, true)]);
    const entity = state.entity(handle), owner = get(entity);
    assert.equal(get(owner + 756), 1);
    const component = get(get(owner + 764)), style = get(entity + 80);
    assert.equal(Boolean(view().getUint8(entity + 56) & 1), scenario.arriving);
    view().setUint32(component + 20, scenario.progressBits, true);
    view().setUint32(component + 24, scenario.phaseBits, true);
    view().setUint8(style + 24, Number(scenario.styleVisible));
    const context = alloc(272), system = state.world + 24936;
    put(state.world, state.world);
    for (const [offset, value] of [[32, -10000], [36, -10000], [40, 20000], [44, 20000]]) {
      view().setFloat32(system + offset, value, true);
    }
    const frames = [];
    for (const [frame, input] of scenario.frames.entries()) {
      const packetHex = frame ? state.enqueue([webValue(handle, input.value, false)]) : initialPacketHex;
      assert.equal(view().getUint8(component + 12), input.value);
      new Uint8Array(e.Nf.buffer).fill(0, context, context + 272);
      for (const offset of [0, 12, 24, 36]) view().setFloat32(context + offset, 1, true);
      view().setFloat32(context + 16, scenario.rootTranslation[0], true);
      view().setFloat32(context + 20, scenario.rootTranslation[1], true);
      view().setFloat64(context + 168, scenario.parentAlpha, true);
      put(layout.globals.canvasCommandBytes, 0);
      e.observe_drawEntity(system, context, entity, input.dt);
      const commandBytes = get(layout.globals.canvasCommandBytes);
      const commands = Buffer.from(new Uint8Array(e.Nf.buffer,
        get(layout.globals.canvasCommands), commandBytes));
      frames.push({ frame, input, packetHex, progressBits: get(component + 20),
        phaseBits: get(component + 24), commandBytes, commandSha256: hash(commands),
        commandsHex: commands.toString('hex') });
    }
    observations.push({ id: scenario.id, frames, imports: state.calls });
  }
  return { schema: 'florr.web-state-original/1', role: 'original', build: fixture.build,
    originalSha256: layout.wasmSha256, jsSha256: original.jsSha256,
    instrumentation: original.instrumentation, instrumentedSha256: original.instrumentedSha256,
    unchangedSections: original.unchangedSections, originFunctions: original.originFunctions,
    driverSha256: hash(await readFile(fileURLToPath(import.meta.url))),
    driverDependencies: [...original.driverDependencies,
      { path: 'tools/client/recovery/world-probe.mjs', sha256: original.driverSha256 },
      { path: 'tools/client/recovery/web-state-inputs.mjs',
        sha256: hash(await readFile(path.join(directory, 'web-state-inputs.mjs'))) }],
    environment: { node: process.version, v8: process.versions.v8, platform: process.platform,
      architecture: process.arch, osRelease: os.release(), endianness: os.endianness() },
    inputFixture: fixture, inputFixtureSha256: webStateHash(fixture), observations,
    result: 'observed-not-accepted',
    gaps: ['Prior progress, phase, style visibility, root context and clock are explicit internal preconditions.',
      'The actual original world decoder supplies radius, arrival and changing Web bytes.',
      'No natural browser entry, deletion, native cache destruction or whole-function acceptance is claimed.'] };
}

async function main() {
  if (process.argv.length === 3 && process.argv[2] === '--help') {
    console.log('Usage: node tools/client/recovery/web-state-original.mjs --out <new-dir>');
    return;
  }
  assert.equal(process.argv.length, 4, 'Expected --out and a new directory');
  assert.equal(process.argv[2], '--out', 'Unknown option');
  const out = path.resolve(process.argv[3]);
  await mkdir(path.dirname(out), { recursive: true });
  await mkdir(out);
  const report = await observeWebState();
  await writeFile(path.join(out, 'observations.json'), `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Original Web states: ${report.observations.length} scenarios; ${out}`);
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try { await main(); }
  catch (error) { console.error(error.stack); process.exitCode = 1; }
}
