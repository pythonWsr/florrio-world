import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { test } from 'node:test';

import { probeHomeReadyWidget } from '../../tools/client/recovery/home-ready-widget-probe.mjs';
import {
  homeReadyToggleCases, homeReadyToggleInputLine, probeHomeReadyToggle,
} from '../../tools/client/recovery/home-ready-toggle-probe.mjs';

test('typed Ready predicates and request windows match unchanged original functions', async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-home-ready-'));
  const binary = path.join(directory, 'home-ready');
  try {
    execFileSync('c++', ['-std=c++20', '-Wall', '-Wextra', '-Werror', '-Iclient',
      'tests/client/home-ready-core.test.cpp', 'client/ui/home_ready.cpp',
      'client/net/packet_writer.cpp', '-o', binary]);
    execFileSync(binary);
    const gates = await probeHomeReadyWidget();
    const lines = gates.allowed.map(item =>
      `${item.mask} ${['absent', 'before', 'equal', 'after'].indexOf(item.deadline)}`);
    const observedGates = execFileSync(binary, ['observe-gates'], {
      input: `${lines.join('\n')}\n`, encoding: 'utf8',
    }).trim().split('\n');
    gates.allowed.forEach((item, index) => {
      assert.equal(observedGates[index],
        `${item.values.map(Number).join('')} ${Number(gates.visibility[index].visible)}`,
        `mask=${item.mask} deadline=${item.deadline}`);
    });
    const toggles = await probeHomeReadyToggle();
    const cases = homeReadyToggleCases();
    assert.equal(toggles.transformation.codeAndDataUnchanged, true);
    assert.deepEqual(toggles.hostCalls, []);
    const observedToggles = execFileSync(binary, ['observe-toggle'], {
      input: `${cases.map(homeReadyToggleInputLine).join('\n')}\n`, encoding: 'utf8',
    }).trimEnd().split('\n');
    assert.equal(observedToggles.length, cases.length);
    toggles.observations.forEach((item, index) => {
      assert.equal(item.name, cases[index].name);
      assert.equal(observedToggles[index].trimEnd(), item.value.trimEnd(), item.name);
    });
  } finally {
    await fs.rm(directory, { recursive: true, force: true });
  }
});
