import assert from 'node:assert/strict';
import { mkdtemp, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { test } from 'node:test';
import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { openCandidate } from '../../tools/client/recovery/candidate-runner.mjs';
import { decodeCanvasCommands } from '../../tools/client/recovery/canvas-commands.mjs';
import { probeWebArrival } from '../../tools/client/recovery/world-probe.mjs';

const f32bits = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
};

test('independent Web animation and cache selection match native draws for all 4320 frames in both builds', async () => {
  const original = await probeWebArrival();
  const directory = await mkdtemp(path.join(tmpdir(), 'client-web-cache-'));
  try {
    for (const config of ['diagnostic', 'release']) {
      const out = path.join(directory, config);
      await buildCandidate({ config, out });
      const { exports: e } = await openCandidate(out);
      const state = e.Qf(20), view = new DataView(e.Nf.buffer);
      let compared = 0;
      for (const scenario of original.observations) {
        new Uint8Array(e.Nf.buffer).fill(0, state, state + 20);
        e.web_cache_reset();
        for (const frame of scenario.frames) {
          e.web_animation_step(state, frame.dt, 25.5, 1, scenario.value, 1, Number(scenario.arriving));
          assert.equal(view.getUint32(state, true), frame.progressBits);
          const commands = decodeCanvasCommands(Buffer.from(frame.commandsHex, 'hex'));
          const creates = commands.filter(value => value.opcode === 0);
          const draws = commands.filter(value => value.opcode === 36 && value.operands[0].value === 0);
          const alphas = commands.filter(value => value.opcode === 25 && value.operands[0].value === 0);
          const drawable = view.getFloat32(state + 8, true) * 120 >= 0.5;
          assert.equal(draws.length, drawable ? scenario.value & 2 ? 2 : 1 : 0);
          assert.equal(f32bits(alphas[0].operands[1].value), view.getUint32(state + 12, true));
          if (scenario.value & 2) {
            assert.equal(f32bits(alphas.at(-1).operands[1].value), view.getUint32(state + 16, true));
          }
          const colors = scenario.value & 2 ? [scenario.value & 1, 2] : [scenario.value & 1];
          const actualCreates = [];
          for (const [index, color] of colors.entries()) {
            const selection = e.web_cache_select(view.getFloat32(state + 8, true), color, 0);
            assert.equal(view.getUint32(selection, true), Number(drawable));
            if (!drawable) continue;
            const surface = view.getUint32(selection + 8, true);
            assert.equal(draws[index].operands[1].value, surface,
              `${config}/${scenario.arriving}/${scenario.value}/${scenario.scheduleName}/${frame.frame}`);
            assert.equal(f32bits(draws[index].operands[4].value), view.getUint32(selection + 24, true));
            assert.equal(f32bits(draws[index].operands[5].value), view.getUint32(selection + 28, true));
            if (view.getUint32(selection + 4, true)) {
              actualCreates.push([surface, view.getUint32(selection + 12, true),
                view.getUint32(selection + 16, true)]);
            }
          }
          assert.deepEqual(actualCreates, creates.map(command => command.operands.slice(0, 3).map(value => value.value)));
          ++compared;
        }
      }
      assert.equal(compared, 4320);
      e.Pf(state);
    }
  } finally {
    await rm(directory, { recursive: true, force: true });
  }
});
