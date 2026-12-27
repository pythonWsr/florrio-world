import assert from 'node:assert/strict';
import { mkdtemp, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { test } from 'node:test';
import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { openCandidate } from '../../tools/client/recovery/candidate-runner.mjs';
import { decodeCanvasCommands } from '../../tools/client/recovery/canvas-commands.mjs';
import { loadOriginal, makeWorld } from '../../tools/client/recovery/world-probe.mjs';
import { runtimeLayout as layout } from '../../tools/client/runtime-layout.mjs';

function rotatedU32(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(((value << 17) | (value >>> 15)) >>> 0);
  return bytes;
}

function float32(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes;
}

async function originalFrame(module, { radius, x, y }) {
  const state = await makeWorld(module);
  const { e, alloc, get, put, view } = state;
  const handle = 32769;
  // Same original f1568 full/sparse route as world-probe, with radius 50 added
  // only to exercise the f1558 unit-scale transform subdomain.
  state.enqueue([
    Buffer.concat([rotatedU32(handle), Buffer.from([202, 5, 2, 1, 3]),
      float32(radius), float32(-456.75), float32(123.25), rotatedU32(0), Buffer.alloc(2)]),
    Buffer.concat([rotatedU32(handle), Buffer.from([203, 1, 26, 2, 0, 8, 33, 0, 1])]),
  ]);
  const entity = state.entity(handle);
  const style = get(entity + 80);
  assert(style > 0, 'Original style component');
  view().setUint8(style + 24, 1);
  put(state.world, state.world);
  const system = state.world + 24936;
  for (const [offset, value] of [[32, -10000], [36, -10000], [40, 20000], [44, 20000]]) {
    view().setFloat32(system + offset, value, true);
  }
  const context = alloc(272);
  for (const offset of [0, 12, 24, 36]) view().setFloat32(context + offset, 1, true);
  view().setFloat32(context + 16, x, true);
  view().setFloat32(context + 20, y, true);
  assert.equal(Object.is(view().getFloat32(context + 16, true), -0), Object.is(x, -0));
  assert.equal(Object.is(view().getFloat32(context + 20, true), -0), Object.is(y, -0));
  view().setFloat64(context + 168, 1, true);
  put(layout.globals.canvasCommandBytes, 0);
  e.observe_drawEntity(system, context, entity, 16);
  return Buffer.from(new Uint8Array(e.Nf.buffer, get(layout.globals.canvasCommands),
    get(layout.globals.canvasCommandBytes)));
}

function candidateFrame(e, { radius, x, y }) {
  e.web_render_reset();
  const state = e.Qf(20);
  assert(state > 0, 'Candidate animation allocation');
  try {
    new Uint8Array(e.Nf.buffer).fill(0, state, state + 20);
    const result = e.web_render_frame(state, 16, radius, 1, 0, 1, 0, x, y);
    const view = new DataView(e.Nf.buffer);
    return Buffer.from(new Uint8Array(e.Nf.buffer, view.getUint32(result + 4, true),
      view.getUint32(result, true)));
  } finally {
    e.Pf(state);
    e.web_render_reset();
  }
}

test('signed-zero root translations match original at fractional and unit scale in both builds', async () => {
  const original = await loadOriginal();
  assert.equal(original.instrumentation.kind, 'exports-only');
  assert(original.originFunctions.some(entry => entry.function === 1558 && entry.sha256));
  const fixtures = [];
  for (const radius of [25.5, 50]) {
    for (const [x, y] of [[0, 0], [-0, 0], [0, -0], [-0, -0]]) {
      const input = { radius, x, y };
      const commands = await originalFrame(original.module, input);
      const matrices = decodeCanvasCommands(commands)
        .filter(command => command.opcode === 6 && command.operands[0].value === 0);
      assert.equal(matrices.length, radius === 50 ? 0 : 1, 'Original unit matrix elision');
      for (const command of matrices) {
        for (const operand of command.operands.slice(-2)) {
          assert.equal(commands.readUInt32LE(operand.offset), 0, 'Original canonical positive zero');
        }
      }
      fixtures.push({ input, commands });
    }
  }
  const directory = await mkdtemp(path.join(tmpdir(), 'client-web-transform-'));
  try {
    for (const config of ['diagnostic', 'release']) {
      const out = path.join(directory, config);
      await buildCandidate({ config, out });
      const { exports: e } = await openCandidate(out);
      for (const { input, commands } of fixtures) {
        assert.deepEqual(candidateFrame(e, input), commands,
          `${config}: radius ${input.radius}, signed zeros ${Object.is(input.x, -0)},${Object.is(input.y, -0)}`);
      }
    }
  } finally {
    await rm(directory, { recursive: true, force: true });
  }
});
