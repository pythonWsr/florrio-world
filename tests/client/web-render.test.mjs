import assert from 'node:assert/strict';
import { mkdtemp, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { test } from 'node:test';
import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { probeWebArrival } from '../../tools/client/recovery/world-probe.mjs';
import { createHash } from 'node:crypto';
import { probeCandidateWeb } from '../../tools/client/recovery/web-render-probe.mjs';
import { compareWebCommands } from '../../tools/client/recovery/web-render-compare.mjs';

test('independent native Web commands match every frame in diagnostic and release', async () => {
  const rootTranslation = [128, 128];
  const original = await probeWebArrival({ rootTranslation });
  const directory = await mkdtemp(path.join(tmpdir(), 'client-web-render-'));
  try {
    for (const config of ['diagnostic', 'release']) {
      const out = path.join(directory, config);
      await buildCandidate({ config, out });
      const candidate = await probeCandidateWeb({ candidateDirectory: out, rootTranslation });
      const options = { candidateDirectory: out };
      const compared = compareWebCommands(original, candidate, options);
      assert.equal(compared.equal, true, JSON.stringify(compared.firstDifference));
      assert.equal(compared.comparedCount, 4320);
      const copy = structuredClone(candidate);
      const changed = copy.observations[0].frames[0];
      const commands = Buffer.from(changed.commandsHex, 'hex');
      commands[7] ^= 1;
      changed.commandsHex = commands.toString('hex');
      changed.commandSha256 = createHash('sha256').update(commands).digest('hex');
      const mutation = compareWebCommands(original, copy, options);
      assert.equal(mutation.equal, false);
      assert.deepEqual({ scenario: mutation.firstDifference.scenario, frame: mutation.firstDifference.frame,
        field: mutation.firstDifference.field, byteOffset: mutation.firstDifference.byteOffset },
      { scenario: '0-0-fixed-16ms', frame: 0, field: 'commands', byteOffset: 7 });
      assert.throws(() => compareWebCommands(original,
        { ...candidate, observations: candidate.observations.slice(1) }, options), /Missing or extra/);
      assert.throws(() => compareWebCommands(original,
        { ...candidate, build: 'wrong' }, options), /Wrong Web build/);
      assert.throws(() => compareWebCommands(original, candidate), /artifact directory is required/);
      const forged = structuredClone(candidate);
      forged.candidate.wasmSha256 = '0'.repeat(64);
      assert.throws(() => compareWebCommands(original, forged, options), /not bound/);
      for (const mutate of [
        report => { report.driverSha256 = '0'.repeat(64); },
        report => { report.driverDependencies[0].sha256 = '0'.repeat(64); },
        report => { report.environment.node = 'different'; },
        report => { report.candidate.inputs.pop(); },
        report => { report.candidate.buildDriver.sha256 = '0'.repeat(64); },
        report => { report.candidate.manifestSha256 = '0'.repeat(64); },
      ]) {
        const altered = structuredClone(candidate);
        mutate(altered);
        assert.throws(() => compareWebCommands(original, altered, options));
      }
    }
  } finally {
    await rm(directory, { recursive: true, force: true });
  }
});
