import assert from 'node:assert/strict';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { experienceFixture, readFixture, writeFixture, sha256, canonical } from './fixture.mjs';
import { baselineIdentity, calibrate, driverIdentity, environmentIdentity, CAPABILITIES } from './replay.mjs';
import { options, newOutput, writeJson, fail } from './replay-cli.mjs';

export async function createBaseline({ suite, repeat = 3, out, fixtureDirectory }) {
  assert.equal(suite, 'experience-boundaries', `Suite ${suite} is not implemented; browser/world/UI suites remain blocked`);
  const fixture = fixtureDirectory ? await readFixture(fixtureDirectory) : experienceFixture();
  assert.equal(fixture.manifest.suite, suite);
  const output = await newOutput(out);
  await writeFixture(path.join(output, 'fixture'), fixture);
  const driver = await driverIdentity();
  const environment = environmentIdentity();
  const result = await calibrate(fixture, repeat);
  const runs = [];
  for (const [index, execution] of result.runs.entries()) {
    const file = `original-${index + 1}.json`;
    await writeJson(path.join(output, file), execution);
    runs.push({ file, sha256: sha256(canonical(execution)) });
  }
  const manifest = {
    schema: 'florr.client-baseline/1', role: 'original', status: result.stable ? 'stable' : 'unstable',
    caseId: fixture.manifest.caseId, suite, repeat, eventCount: fixture.events.length,
    identity: baselineIdentity(fixture, driver, environment), driver, environment, runs,
    comparisons: result.comparisons, capabilities: CAPABILITIES,
    conclusion: 'Isolated function calibration only; H1-H4 whole-client signoff remains blocked.',
  };
  await writeJson(path.join(output, 'manifest.json'), manifest);
  assert(result.stable, `Original replay is unstable; retained evidence in ${output}`);
  return { output, manifest };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    const args = options({
      suite: { type: 'string' }, repeat: { type: 'string', default: '3' },
      out: { type: 'string' }, fixture: { type: 'string' },
    }, 'Usage: client:baseline --suite experience-boundaries --repeat 3 --out <new-dir> [--fixture <dir>]\nOnly original isolated functions are supported. Browser calibration is blocked.');
    if (args) {
      const repeat = Number(args.repeat);
      assert(String(repeat) === args.repeat, 'Invalid repeat count');
      const result = await createBaseline({ suite: args.suite, repeat, out: args.out, fixtureDirectory: args.fixture });
      console.log(JSON.stringify({ output: result.output, status: result.manifest.status,
        repeat, eventCount: result.manifest.eventCount, scope: 'isolated-function' }));
    }
  } catch (error) { fail(error); }
}
