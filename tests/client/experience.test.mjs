import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { test } from 'node:test';
import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { runCandidateSuite, openCandidate, experienceState } from '../../tools/client/recovery/candidate-runner.mjs';
import { experienceFixture } from '../../tools/client/recovery/fixture.mjs';
import { openOriginal, runOriginalSuite } from '../../tools/client/recovery/original-runner.mjs';

test('diagnostic and release match all 398 XP boundaries and stateful limits', async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-experience-'));
  const fixture = experienceFixture();
  const original = await runOriginalSuite(fixture);
  assert.equal(original.eventsConsumed, 822);
  for (const config of ['diagnostic', 'release']) {
    const env = config === 'diagnostic' ? process.env.CLIENT_DIAGNOSTIC_DIRECTORY : process.env.CLIENT_RELEASE_DIRECTORY;
    const out = env ?? path.join(directory, config);
    if (!env) await buildCandidate({ config, out });
    const candidate = await runCandidateSuite({ fixture, candidateDirectory: out });
    assert.equal(candidate.eventsConsumed, original.eventsConsumed);
    assert.deepEqual(candidate.observations, original.observations);
    assert.deepEqual(candidate.hostCalls, []);
  }
});

test('nonzero and inconsistent initial states retain exact signed i64 update semantics', async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-experience-random-'));
  const out = process.env.CLIENT_DIAGNOSTIC_DIRECTORY ?? path.join(directory, 'diagnostic');
  if (!process.env.CLIENT_DIAGNOSTIC_DIRECTORY) await buildCandidate({ config: 'diagnostic', out });
  const candidate = await openCandidate(out);
  const original = await openOriginal();
  const memory = new DataView(original.instance.exports.Nf.buffer);
  let seed = 0x5eed1234n;
  function random() {
    seed = BigInt.asUintN(64, seed * 6364136223846793005n + 1442695040888963407n);
    return BigInt.asIntN(64, seed);
  }
  for (let index = 0; index < 512; ++index) {
    const prior = random();
    const level = Number(BigInt.asUintN(64, random()) % 200n) + 1;
    const remainder = random();
    const total = index % 17 === 0 ? prior : random();
    memory.setBigInt64(5650808, prior, true);
    memory.setUint32(5662388, level, true);
    memory.setBigInt64(5662392, remainder, true);
    candidate.exports.experience_reset(prior, level, remainder);
    original.instance.exports.recovery_update_experience(total);
    candidate.exports.experience_update(total);
    assert.deepEqual(experienceState(candidate.exports), {
      totalExperience: memory.getBigInt64(5650808, true).toString(),
      displayedLevel: memory.getUint32(5662388, true),
      experienceRemainder: memory.getBigInt64(5662392, true).toString(),
    }, `seeded initial state ${index}`);
  }
});
