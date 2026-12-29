import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { test } from 'node:test';

import {
  normalizeRowTransitionBits, probeRowTransition, rowTransitionInputLine,
} from '../../tools/client/recovery/row-transition-probe.mjs';

test('typed row transitions match eight original updaters including float boundaries', async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-row-transition-'));
  const binary = path.join(directory, 'row-transition');
  execFileSync('c++', ['-std=c++20', '-Wall', '-Wextra', '-Werror',
    '-fno-fast-math', '-ffp-contract=off', '-Iclient',
    'tests/client/row-transition-core.test.cpp', 'client/ui/row_transition.cpp', '-o', binary]);
  execFileSync(binary);
  const original = await probeRowTransition();
  assert.equal(original.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(original.transformation.originalBodyCount, 7572);
  assert.equal(original.transformation.slices.length, 7);
  assert.equal(original.transformation.capabilityFunctionUnchanged, 3610);
  assert.deepEqual(original.hostCalls, []);
  const candidate = execFileSync(binary, ['observe'], {
    input: original.cases.map(rowTransitionInputLine).join('\n') + '\n',
    encoding: 'utf8', maxBuffer: 16 * 1024 * 1024,
  }).trim().split('\n');
  assert.equal(candidate.length, original.observations.length);
  original.observations.forEach((expected, index) => {
    assert.equal(expected.name, original.cases[index].name);
    const [layout, visual, initialized] = candidate[index].split(' ');
    assert.equal(normalizeRowTransitionBits(layout),
      normalizeRowTransitionBits(expected.layoutBits), `${expected.name}/layout`);
    assert.equal(normalizeRowTransitionBits(visual),
      normalizeRowTransitionBits(expected.visualBits), `${expected.name}/visual`);
    assert.equal(initialized, '1', `${expected.name}/initialized`);
  });
});
