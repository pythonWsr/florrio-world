import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { test } from 'node:test';

import {
  homeTitleStageCases, homeTitleStageInputLine, probeHomeTitleStage,
} from '../../tools/client/recovery/home-title-stage-probe.mjs';

test('typed homepage title stages match original selector and exact f64 boundaries', async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-home-title-stage-'));
  const binary = path.join(directory, 'home-title-stage');
  execFileSync('c++', ['-std=c++20', '-Wall', '-Wextra', '-Werror', '-Iclient',
    'tests/client/home-title-stage-core.test.cpp', 'client/ui/home_title_stage.cpp', '-o', binary]);
  execFileSync(binary);
  const cases = homeTitleStageCases(), original = await probeHomeTitleStage();
  assert.equal(cases.length, 11844);
  assert.equal(original.transformation.codeAndDataUnchanged, true);
  assert.deepEqual(original.hostCalls, []);
  const candidate = execFileSync(binary, ['observe'], {
    input: cases.map(homeTitleStageInputLine).join('\n') + '\n',
    encoding: 'utf8', maxBuffer: 16 * 1024 * 1024,
  }).trim().split('\n');
  assert.equal(candidate.length, cases.length);
  assert.equal(original.observations.length, cases.length);
  original.observations.forEach((item, index) => {
    assert.equal(item.name, cases[index].name);
    assert.equal(candidate[index], item.stage, item.name);
  });
  assert.deepEqual(new Set(original.observations.map(item => item.stage)),
    new Set(['login_choices', 'connecting', 'logging_in', 'nickname', 'nickname_pending',
      'loading', 'passkey_required', 'ready']));
  const observed = name => original.observations.find(item => item.name === name)?.stage;
  assert.equal(observed('time-before-boundary-1'), 'nickname_pending');
  assert.equal(observed('time-exact-boundary-1'), 'nickname');
  assert.equal(observed('time-now-nan-1'), 'nickname');
  assert.equal(observed('time-now-negative-infinity-1'), 'nickname_pending');
  assert.equal(observed('view-flags-2'), 'loading');
  assert.equal(observed('view-flags-4'), 'ready');
});
