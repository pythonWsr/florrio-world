import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdtemp, readFile, rm } from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { test } from 'node:test';
import { experienceFixture } from '../../tools/client/recovery/fixture.mjs';
import { runOriginalSuite } from '../../tools/client/recovery/original-runner.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');

function run(command, args, options = {}) {
  const result = spawnSync(command, args, {
    cwd: root, encoding: 'utf8', maxBuffer: 4 * 1024 * 1024,
    env: {
      ...process.env,
      EM_CACHE: process.env.EM_CACHE ?? path.join(root, 'build/client/emscripten-cache'),
    },
    ...options,
  });
  if (result.error) throw result.error;
  assert.equal(result.status, 0, `${command}: ${result.stderr}\n${result.stdout}`);
  return result.stdout;
}

test('SDK math preserves original experience boundaries and signed state', async () => {
  const fixture = experienceFixture();
  const original = await runOriginalSuite(fixture);
  const input = fixture.events.map(event => event.kind === 'reset'
    ? `reset ${event.args.totalExperience} ${event.args.displayedLevel} ${event.args.experienceRemainder}`
    : `update ${event.args.totalExperience}`).join('\n') + '\n';
  const expected = original.observations.map(({ value }) => value);
  const directory = await mkdtemp(path.join(os.tmpdir(), 'florr-experience-library-'));
  try {
    const lock = JSON.parse(await readFile(path.join(root, 'client/toolchain-lock.json'), 'utf8'));
    assert(run('em++', ['--version']).split('\n')[0].includes(lock.emccVersion));
    for (const optimization of ['-O0', '-O3']) {
      const output = path.join(directory, `${optimization.slice(1)}.cjs`);
      run('em++', ['-std=c++20', optimization, '-Wall', '-Wextra', '-Werror',
        '-fno-exceptions', '-fno-rtti', '-fno-fast-math', '-ffp-contract=off',
        '-Iclient', 'tests/client/experience-core.test.cpp', 'client/core/experience.cpp',
        '-sENVIRONMENT=node', '-sMODULARIZE=0', '-sWASM_ASYNC_COMPILATION=0',
        '-sEXIT_RUNTIME=1', '-sFILESYSTEM=1', '-sSTACK_SIZE=1048576',
        '-o', output]);
      run(process.execPath, [output]);
      const actual = run(process.execPath, [output, 'observe'], { input })
        .trim().split('\n').map(line => {
          const [totalExperience, displayedLevel, experienceRemainder] = line.split(' ');
          return { totalExperience, displayedLevel: Number(displayedLevel), experienceRemainder };
        });
      assert.deepEqual(actual, expected, optimization);
    }
    assert.deepEqual(original.hostCalls, []);
    assert(original.transformation.codeAndDataUnchanged);
  } finally {
    await rm(directory, { recursive: true, force: true });
  }
});
