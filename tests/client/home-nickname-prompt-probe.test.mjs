import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { test } from 'node:test';

import {
  openHomeNicknamePromptOriginal,
} from '../../tools/client/recovery/home-nickname-prompt-probe.mjs';
import {
  compileNicknameScene, executeNicknameScene, probeHomeNicknameScene,
} from '../../tools/client/recovery/home-nickname-scene-probe.mjs';

test('semantic nickname prompt matches original drawing, measurement and native-input placement', async () => {
  const result = await probeHomeNicknameScene();
  assert.equal(result.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(result.transformation.originalBodyCount, 7572);
  assert.equal(result.observations.length, 49);
  assert.equal(result.mismatches.length, 0, JSON.stringify(
    result.mismatches.map(({ index, options, matches }) => ({ index, options, matches }))));
});

test('nickname prompt exposes input ownership, focus intent and routed activation', async () => {
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-nickname-core-'));
  try {
    const executable = path.join(temporary, 'candidate');
    compileNicknameScene(executable, 'tests/client/home-nickname-prompt-core.test.cpp');
    executeNicknameScene(executable, []);
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
});

test('original error deadline retains presence and follows ordered greater-than comparison', async () => {
  const original = await openHomeNicknamePromptOriginal();
  for (const age of [10000, 10000.001, Number.NaN]) {
    const result = original.draw({
      nickname: 'abc', error: 'Nickname already taken.', age,
    });
    assert.equal(result.error, age > 10000 ? '' : 'Nickname already taken.');
    assert.equal(result.retainedError.present, true);
    assert.equal(result.retainedError.text, 'Nickname already taken.');
  }
  const removed = original.removeInput();
  assert.deepEqual(removed.events.map(item => item.operation), ['remove']);
  assert.deepEqual(removed.remaining, []);
  const recreated = original.draw({ nickname: 'abc' });
  assert.equal(recreated.inputEvents[0].operation, 'create');
});
