import assert from 'node:assert/strict';
import { mkdtemp, readFile, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { test } from 'node:test';
import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { probeWebArrival } from '../../tools/client/recovery/world-probe.mjs';

const bits = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
};

test('web progress subsystem matches actual native render state in both configurations', async () => {
  const directory = await mkdtemp(path.join(tmpdir(), 'client-web-arrival-'));
  try {
    const original = await probeWebArrival();
    for (const config of ['diagnostic', 'release']) {
      const out = path.join(directory, config);
      const manifest = await buildCandidate({ config, out });
      assert.equal(manifest.maturity, 'subsystem-only');
      const wasm = await readFile(path.join(out, 'client.wasm'));
      const module = await WebAssembly.compile(wasm);
      const imports = {};
      for (const entry of WebAssembly.Module.imports(module)) {
        imports[entry.module] ??= {};
        imports[entry.module][entry.name] = () => { throw new Error('Unexpected host import'); };
      }
      const { exports: candidate } = await WebAssembly.instantiate(module, imports);
      assert.equal(typeof candidate.web_arrival_step, 'function');
      let compared = 0, mutationDetected = false;
      for (const scenario of original.observations) {
        let progress = 0;
        let mutated = 0;
        for (const frame of scenario.frames) {
          progress = candidate.web_arrival_step(progress, frame.dt, 1, Number(scenario.arriving));
          assert.equal(bits(progress), frame.progressBits,
            `${config} ${scenario.value}/${scenario.arriving}/${scenario.scheduleName}/${frame.frame}`);
          mutated = candidate.web_arrival_step(mutated, frame.dt + 1, 1, Number(scenario.arriving));
          if (bits(mutated) !== frame.progressBits) mutationDetected = true;
          ++compared;
        }
      }
      assert.equal(compared, original.observations.length * 120);
      assert(mutationDetected, 'A shifted animation clock cannot pass this state comparison');
    }
  } finally {
    await rm(directory, { recursive: true, force: true });
  }
});
