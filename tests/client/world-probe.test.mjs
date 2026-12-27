import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdtemp, readFile, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { probePlayerByte, probeWebArrival, webSchedules } from '../../tools/client/recovery/world-probe.mjs';

const root = fileURLToPath(new URL('../../', import.meta.url));
const command = 'tools/client/recovery/world-probe.mjs';

test('player byte uses the original full/sparse route for all bytes and both neighbors', async () => {
  const report = await probePlayerByte();
  assert.equal(report.result, 'observed-not-accepted');
  assert(report.gaps.length > 0);
  assert.equal(report.observations.length, 258);
  assert.equal(report.unchangedSections.length, 9);
  assert.equal(report.originFunctions.length, 6);
  for (const [value, observation] of report.observations.slice(2).entries()) {
    assert.equal(observation.byte, value);
    assert.equal(observation.gaze, (value + 37) & 255);
    assert.equal(observation.flags, 0x123400 | value);
    assert.equal(observation.sentinelByte, value ^ 255);
    assert(observation.changedOffsets.every(offset => [15, 16, 20, 21, 22, 23].includes(offset)));
  }
});

test('web original runs distinguish arrival and preserve native command streams', async () => {
  const report = await probeWebArrival();
  assert.equal(report.result, 'observed-not-accepted');
  assert.equal(report.observations.length, webSchedules.length * 6);
  for (const row of report.observations) {
    assert.equal(row.frames.length, 120);
    assert.equal(row.nativeArriving, row.arriving);
    assert(row.frames.every(frame => frame.commandBytes > 0 &&
      frame.commandsHex.length === frame.commandBytes * 2));
    if (!row.arriving) assert(row.frames.every(frame => frame.progress === 1));
    else if (row.schedule[0] !== 0) {
      assert(row.frames[0].progress > 0 && row.frames[0].progress < 1);
      assert(row.frames.every((frame, index) =>
        index === 0 || frame.progress >= row.frames[index - 1].progress));
    } else {
      assert.equal(row.frames[0].progress, 0);
      assert.equal(row.frames.at(-1).progress, 1);
    }
  }
});

test('original world traces are stable in three independent processes and cannot overwrite reports', async () => {
  const directory = await mkdtemp(path.join(tmpdir(), 'client-world-observation-'));
  try {
    const results = [];
    for (let index = 0; index < 3; ++index) {
      const out = path.join(directory, String(index));
      const child = spawnSync(process.execPath, [command, '--case', 'web-arrival', '--out', out],
        { cwd: root, encoding: 'utf8', timeout: 30000 });
      assert.equal(child.status, 0, child.stderr);
      results.push(await readFile(path.join(out, 'observations.json'), 'utf8'));
    }
    assert.equal(results[0], results[1]);
    assert.equal(results[0], results[2]);
    const overwrite = spawnSync(process.execPath,
      [command, '--case', 'web-arrival', '--out', path.join(directory, '0')],
      { cwd: root, encoding: 'utf8' });
    assert.notEqual(overwrite.status, 0);
    assert.equal(await readFile(path.join(directory, '0/observations.json'), 'utf8'), results[0]);
    const unknown = spawnSync(process.execPath,
      [command, '--case', 'settings-adjacent-rows', '--out', path.join(directory, 'unknown')],
      { cwd: root, encoding: 'utf8' });
    assert.notEqual(unknown.status, 0);
  } finally {
    await rm(directory, { recursive: true, force: true });
  }
});
