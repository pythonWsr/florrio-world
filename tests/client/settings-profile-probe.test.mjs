import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { test } from 'node:test';

import { probeSettingsProfile, settingsProfileCases } from '../../tools/client/recovery/settings-profile-probe.mjs';

test('settings profile decodes all recovered checkbox bindings like original f1281', async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-profile-'));
  const binary = path.join(directory, 'settings-profile');
  execFileSync('c++', ['-std=c++20', '-Wall', '-Wextra', '-Werror', '-Iclient',
    'tests/client/settings-profile-core.test.cpp', 'client/net/settings_profile.cpp',
    'client/net/packet_reader.cpp', 'client/ui/settings.cpp', 'client/net/packet_writer.cpp',
    '-o', binary]);
  execFileSync(binary);

  const original = await probeSettingsProfile();
  assert.equal(original.transformation.codeAndDataUnchanged, true);
  assert.equal(original.observations.length, settingsProfileCases().length);
  const input = original.observations.map(item =>
    `${item.inputHex || '-'} ${item.cursor} ${item.bit}\n`).join('');
  const candidate = execFileSync(binary, ['observe'], { input, encoding: 'utf8' })
    .trim().split('\n');
  assert.equal(candidate.length, original.observations.length);
  original.observations.forEach((item, index) => {
    assert.equal(candidate[index], `${item.values} ${item.finalCursor} ${item.finalBit}`, item.name);
  });
  assert.equal(original.observations[0].values, '111100100101100');
  assert.deepEqual(original.hostCalls, []);
});
