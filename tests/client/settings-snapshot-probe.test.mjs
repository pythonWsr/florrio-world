import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { test } from 'node:test';

import {
  probeSettingsSnapshot, settingsSnapshotCases, settingsSnapshotReconciliationCases,
} from '../../tools/client/recovery/settings-snapshot-probe.mjs';

test('complete settings snapshots and command-90 reconciliation match unchanged original Wasm', async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-snapshot-'));
  const binary = path.join(directory, 'settings-snapshot');
  execFileSync('c++', ['-std=c++20', '-Wall', '-Wextra', '-Werror', '-Iclient',
    'tests/client/settings-snapshot-core.test.cpp', 'client/net/settings_profile.cpp',
    'client/net/packet_reader.cpp', 'client/net/packet_writer.cpp', '-o', binary]);
  execFileSync(binary);
  const original = await probeSettingsSnapshot();
  assert.equal(original.transformation.codeAndDataUnchanged, true);
  assert.equal(original.hostCalls.undeclared, 0);
  assert(original.hostCalls.memcpy > 0);
  const cases = settingsSnapshotCases();
  assert.equal(original.parsed.length, cases.length);
  const candidate = execFileSync(binary, ['parse'], {
    input: cases.map(item => `${item.bytes.toString('hex') || '-'} ${item.cursor} ${item.bit}\n`).join(''),
    encoding: 'utf8', maxBuffer: 32 * 1024 * 1024,
  }).trim().split('\n');
  assert.equal(candidate.length, original.parsed.length);
  original.parsed.forEach((item, index) => {
    assert.equal(candidate[index],
      `${item.projectionHex} ${item.commandHex} ${item.finalCursor} ${item.finalBit}`, item.name);
  });
  const reconciliations = settingsSnapshotReconciliationCases();
  assert.equal(original.reconciled.length, reconciliations.length);
  const actual = execFileSync(binary, ['reconcile'], {
    input: reconciliations.map(item => [
      item.current.toString('hex') || '-', item.incoming.toString('hex') || '-',
      item.initialized ? 1 : 0, item.edits.zooms?.length ?? 0, ...(item.edits.zooms ?? []).flat(),
      item.edits.allPetals ? [1, ...item.edits.allPetals].join(' ') : 0,
      Object.hasOwn(item.edits, 'trackedAchievement') ? `1 ${item.edits.trackedAchievement}` : 0,
    ].join(' ')).join('\n') + '\n',
    encoding: 'utf8', maxBuffer: 32 * 1024 * 1024,
  }).trim().split('\n');
  assert.equal(actual.length, original.reconciled.length);
  original.reconciled.forEach((item, index) => {
    assert.equal(actual[index],
      `${item.resolution} 1 ${item.projectionHex} ${item.commandHex || '-'}`, item.name);
  });
  assert.equal(original.reconciled.find(item => item.name === 'equal-complete').resolution, 'unchanged');
  assert.equal(original.reconciled.find(item =>
    item.name === 'equal-zoom-signed-zero-retains-current-bits').resolution, 'unchanged');
  const maximum = original.reconciled.find(item =>
    item.name === 'writer-complete-uint8-descriptor-domain');
  assert.equal(maximum.commandHex.length / 2, 1338);
});
