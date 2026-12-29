import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import test from 'node:test';
import {
  probeSettingsCreditsTextContent,
  settingsCreditsTextContentSources,
} from '../../tools/client/recovery/settings-credits-text-content-probe.mjs';

const root = fileURLToPath(new URL('../../', import.meta.url));

test('Credits text owner matches original text run groups and metrics', async () => {
  const report = await probeSettingsCreditsTextContent();
  assert.equal(report.observations.length, 54);
  assert.equal(report.mismatches.length, 0, JSON.stringify(report.mismatches.slice(0, 1)));
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
});

test('Credits text owner preserves source, failure and cache lifetimes', async () => {
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-credits-text-core-'));
  try {
    const executable = path.join(temporary, 'test');
    const compile = spawnSync(process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', 'tests/client/settings-credits-text-content-core.test.cpp',
      ...settingsCreditsTextContentSources, '-o', executable,
    ], { cwd: root, encoding: 'utf8' });
    assert.equal(compile.status, 0, compile.stderr || compile.error?.message);
    const run = spawnSync(executable, [], { cwd: root, encoding: 'utf8' });
    assert.equal(run.status, 0, run.stderr || run.error?.message);
    assert.equal(run.stderr, '');
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
});
