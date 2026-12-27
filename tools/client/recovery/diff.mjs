import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { canonical, readFixture, sha256 } from './fixture.mjs';
import { compareEvents } from './compare.mjs';
import {
  driverIdentity, environmentIdentity, validateBaselineManifest, runProcess, CAPABILITIES,
} from './replay.mjs';
import { options, newOutput, writeJson, fail } from './replay-cli.mjs';

const directory = path.dirname(fileURLToPath(import.meta.url));

export async function compareCandidate({ baseline, candidate, suite, out, caseId }) {
  assert.equal(suite, 'experience-boundaries', 'Unsupported or blocked suite');
  if (caseId) assert.equal(caseId, 'experience-boundaries', 'Unknown case; empty selection rejected');
  const baselineDirectory = path.resolve(baseline);
  const fixture = await readFixture(path.join(baselineDirectory, 'fixture'));
  const manifest = JSON.parse(await fs.readFile(path.join(baselineDirectory, 'manifest.json'), 'utf8'));
  validateBaselineManifest(manifest, fixture, await driverIdentity(), environmentIdentity());
  assert.equal(manifest.suite, suite);
  let expected;
  for (const run of manifest.runs) {
    assert(/^original-[1-9][0-9]*\.json$/.test(run.file), 'Invalid original run path');
    const execution = JSON.parse(await fs.readFile(path.join(baselineDirectory, run.file), 'utf8'));
    assert.equal(sha256(canonical(execution)), run.sha256, 'Original run hash mismatch');
    assert.equal(execution.role, 'original');
    expected ??= execution;
    assert(compareEvents(expected.observations, execution.observations).passed, 'Stored O/O is unstable');
  }
  const output = await newOutput(out);
  const observed = await runProcess(
    path.join(directory, 'candidate-runner.mjs'), ['--candidate', path.resolve(candidate)], fixture,
  );
  assert.equal(observed.role, 'candidate', 'Candidate worker loaded the original');
  const result = compareEvents(expected.observations, observed.observations, {
    caseId: fixture.manifest.caseId, suite, kind: 'original-candidate',
    baselineIdentity: manifest.identity, candidateIdentity: observed.identity ?? null,
    preconditions: fixture.manifest.initial,
    command: process.argv.join(' '),
  });
  await writeJson(path.join(output, 'candidate.json'), observed);
  await writeJson(path.join(output, 'comparison.json'), { ...result, capabilities: CAPABILITIES });
  if (!result.passed) {
    await writeJson(path.join(output, 'first-difference.json'), result.firstDifference);
    const prefix = fixture.events.filter((event) => event.seq <= result.firstDifference.seq);
    await writeJson(path.join(output, 'repro-prefix.json'), {
      schema: 'florr.client-repro-prefix/1', fixtureSha256: manifest.identity.fixtureSha256,
      caseId: fixture.manifest.caseId, events: prefix,
      note: 'Investigation prefix only; not a substitute for full fixture replay.',
    });
  }
  return { output, result };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    const args = options({
      baseline: { type: 'string' }, candidate: { type: 'string' }, suite: { type: 'string' },
      out: { type: 'string' }, case: { type: 'string' },
    }, 'Usage: client:diff --baseline <dir> --candidate <build-dir> --suite experience-boundaries --out <new-dir> [--case experience-boundaries]\nThis command never generates or updates expected data.');
    if (args) {
      const { output, result } = await compareCandidate({ ...args, caseId: args.case });
      console.log(JSON.stringify({ output, passed: result.passed, comparedCount: result.comparedCount,
        firstDifference: result.firstDifference }));
      if (!result.passed) process.exitCode = 1;
    }
  } catch (error) { fail(error); }
}
