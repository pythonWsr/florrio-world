import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { test } from 'node:test';

import {
  probeSettingsUpdate, settingsUpdateCases, settingsUpdateCurrent,
} from '../../tools/client/recovery/settings-update-probe.mjs';

const mask = bits => bits.reduce((result, value, index) => result + value * 2 ** index, 0);

test('typed sparse settings updates match original values and field acknowledgments', async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-update-'));
  const binary = path.join(directory, 'settings-update');
  execFileSync('c++', ['-std=c++20', '-Wall', '-Wextra', '-Werror', '-Iclient',
    'tests/client/settings-update-core.test.cpp', 'client/net/settings_profile.cpp',
    'client/net/packet_reader.cpp', 'client/net/packet_writer.cpp', '-o', binary]);
  execFileSync(binary);
  const cases = settingsUpdateCases(), original = await probeSettingsUpdate();
  assert.equal(cases.length, 2227);
  assert.equal(original.transformation.codeAndDataUnchanged, true);
  assert.deepEqual(Object.keys(original.hostCalls).sort(), ['a.Ka', 'a.La']);
  assert.equal(original.diagnostics.join(''),
    "[PlayerInput] Received delta for RemoteSettings but don't have full settings yet!\n".repeat(2));
  const lines = execFileSync(binary, ['observe'], {
    input: cases.map(item => [settingsUpdateCurrent.toString('hex'),
      item.bytes.toString('hex') || '-', Number(item.initialized), item.cursor, item.bit].join(' '))
      .join('\n') + '\n',
    encoding: 'utf8', maxBuffer: 16 * 1024 * 1024,
  }).trim().split('\n');
  assert.equal(lines.length, cases.length);
  assert.equal(original.updated.length, cases.length);
  original.updated.forEach((item, index) => {
    assert.equal(item.name, cases[index].name);
    assert.equal(lines[index], [Number(item.initialized), item.projectionHex,
      mask(item.fields), mask(item.loadouts)].join(' '), item.name);
  });
  const all = original.updated.find(item => item.name === 'all-fields');
  assert.equal(mask(all.fields), 2 ** 25 - 1);
  assert.equal(mask(all.loadouts), 2 ** 20 - 1);
  assert.equal(original.profileOwned.length, 6);
  assert(original.profileOwned.every(item => item.currentUnchanged));
});
