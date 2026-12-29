import { execFileSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { test } from 'node:test';

test('settings reconciliation and transport handoff preserve values and command order', async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-sync-'));
  try {
    const binary = path.join(directory, 'settings-sync');
    execFileSync('c++', ['-std=c++20', '-Wall', '-Wextra', '-Werror', '-Iclient',
      'tests/client/settings-sync-core.test.cpp', 'client/ui/settings.cpp',
      'client/ui/settings_sync.cpp', 'client/net/settings_profile.cpp',
      'client/net/packet_reader.cpp', 'client/net/packet_writer.cpp', '-o', binary]);
    execFileSync(binary);
  } finally {
    await fs.rm(directory, { recursive: true, force: true });
  }
});
