import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import test from 'node:test';
import {
  probeSettingsCreditsLinks,
  settingsCreditsLinksSources,
} from '../../tools/client/recovery/settings-credits-links-probe.mjs';

test('Credits legal links match original activation order, feedback, culling and regions', async () => {
  const report = await probeSettingsCreditsLinks();
  assert.equal(report.observations.length, 324);
  assert.equal(report.mismatches.length, 0, JSON.stringify(report.mismatches.slice(0, 1)));
  assert(report.transformations.every(item =>
    item.originalFunctionBodiesUnchanged && item.originalBodyCount === 7572));
});

test('Credits legal links keep stable controls and release their registry loans', async () => {
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-credits-links-core-'));
  try {
    const executable = path.join(temporary, 'test');
    const result = spawnSync(process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', 'tests/client/settings-credits-links-core.test.cpp',
      ...settingsCreditsLinksSources, '-o', executable,
    ], { encoding: 'utf8' });
    assert.equal(result.status, 0, result.stderr || result.error?.message);
    const run = spawnSync(executable, [], { encoding: 'utf8' });
    assert.equal(run.status, 0, run.stderr || run.error?.message);
    assert.equal(run.stderr, '');
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
});
