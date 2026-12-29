import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { test } from 'node:test';

import {
  executePasskey, passkeySceneSources, probeHomePasskeyPromptScene,
} from '../../tools/client/recovery/home-passkey-prompt-scene-probe.mjs';

test('high-level Passkey prompt keeps countdown, clipping, policy and natural actions', async () => {
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-passkey-core-'));
  try {
    const executable = path.join(temporary, 'test');
    executePasskey(process.env.CXX ?? 'c++', [
      '-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', 'tests/client/home-passkey-prompt-core.test.cpp',
      ...passkeySceneSources, '-o', executable,
    ]);
    assert.equal(executePasskey(executable, []), '');
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
});

test('high-level Passkey prompt measurement and drawing match unchanged original functions', async () => {
  const report = await probeHomePasskeyPromptScene();
  assert.equal(report.observations.length, 28);
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.result, 'local-differential-passed');
});
