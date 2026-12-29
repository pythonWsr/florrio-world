import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import test from 'node:test';

test('semantic Ready resources emit original float32 geometry', async () => {
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-ready-icons-test-'));
  try {
    const executable = path.join(temporary, 'ready-icons-test');
    const built = spawnSync(process.env.CXX || 'c++', [
      '-std=c++20', '-O2', '-ffp-contract=off', '-Wall', '-Wextra', '-Werror',
      '-Iclient', 'client/render/canvas_commands.cpp',
      'client/render/vector_icon_path.cpp', 'client/ui/ready_icon_paths.cpp',
      'tests/client/ready-icons-core.test.cpp', '-o', executable,
    ], { encoding: 'utf8' });
    assert.equal(built.status, 0, built.stderr);
    const run = spawnSync(executable, [], { encoding: 'utf8' });
    assert.equal(run.status, 0, run.stderr);
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
});
