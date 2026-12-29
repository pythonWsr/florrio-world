import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { test } from 'node:test';

import { probeWorldView } from '../../tools/client/recovery/world-view-probe.mjs';

test('typed view fields match original full, sparse and helper consumers', async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-view-core-'));
  const executable = path.join(directory, 'view-core');
  try {
    execFileSync('c++', ['-std=c++20', '-Wall', '-Wextra', '-Werror', '-Iclient',
      'tests/client/world-view-core.test.cpp', 'client/net/world_view_decode.cpp',
      'client/net/packet_reader.cpp', '-o', executable]);
    execFileSync(executable);
  } finally {
    await fs.rm(directory, { recursive: true, force: true });
  }
  const report = await probeWorldView();
  assert.equal(report.exact, true);
  assert.equal(report.caseCount, 158);
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert.deepEqual(report.repeatedCameraUpdates.map(row => row.xPrevious),
    [0, 6.25, 15.125, 19.5625]);
  assert.deepEqual(report.repeatedCameraUpdates.map(row => row.xUpdatedAt),
    [1000, 1060, 1120, 1180]);
});
