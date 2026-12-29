import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import test from 'node:test';

import {
  probeWrappedText,
  wrappedTextSources,
} from '../../tools/client/recovery/wrapped-text-probe.mjs';

const root = fileURLToPath(new URL('../../', import.meta.url));

test('wrapped text matches original byte boundaries, measurements and cache behavior',
  { timeout: 120000 }, async () => {
    const report = await probeWrappedText();
    assert.equal(report.result, 'local-differential-passed');
    assert.equal(report.observations.length, 993);
    assert.deepEqual(report.mismatches, []);
    for (const transformation of report.transformations) {
      assert.equal(transformation.kind, 'append-function-exports-only');
      assert.equal(transformation.codeAndDataUnchanged, true);
    }
  });

test('wrapped text native ownership and invalidation checks', { timeout: 60000 }, async () => {
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-wrapped-text-core-'));
  try {
    const executable = path.join(temporary, 'test');
    const compiled = spawnSync(process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', 'tests/client/wrapped-text-core.test.cpp',
      ...wrappedTextSources, '-o', executable,
    ], { cwd: root, encoding: 'utf8' });
    assert.equal(compiled.status, 0, compiled.stderr || compiled.error?.message);
    const run = spawnSync(executable, [], { cwd: root, encoding: 'utf8' });
    assert.equal(run.status, 0, run.stderr || run.error?.message);
    assert.equal(run.stderr, '');
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
});
