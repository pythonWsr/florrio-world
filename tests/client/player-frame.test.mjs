import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { after, before, test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { comparePlayerFrame, observePlayerFrame, playerFrameRoutes,
  playerFrameGuardCases } from '../../tools/client/recovery/player-frame-probe.mjs';

const root = fileURLToPath(new URL('../../', import.meta.url));
let directory, original;
const candidates = {};
before(async () => {
  directory = await fs.mkdtemp(path.join(os.tmpdir(), 'client-player-frame-'));
  original = await observePlayerFrame();
  for (const config of ['diagnostic', 'release']) {
    candidates[config] = path.join(directory, config);
    await buildCandidate({ config, out: candidates[config] });
  }
});
after(async () => { if (directory) await fs.rm(directory, { recursive: true, force: true }); });

test('real original decoder and unchanged f2242 deliver all 256 bytes through seven native calls', () => {
  assert.equal(original.result, 'observed-not-accepted');
  assert.equal(original.mode, 'original-f1568-f2242-f870-internal-frame');
  assert.equal(original.instrumentation.kind, 'read-only-f870-call-copy');
  assert(original.instrumentation.originalInstructionsPreserved);
  assert(original.instrumentation.frame2242BodyUnchanged);
  assert.deepEqual(original.observations.map(row => row.route), playerFrameRoutes);
  assert.equal(original.originFunctions.length, 5);
  assert(original.gaps.some(gap => gap.includes('not original application startup')));
  for (const row of original.observations) {
    assert.equal(row.frames.length, 256);
    for (const [value, frame] of row.frames.entries()) {
      assert.equal(frame.byte, value);
      assert.equal(frame.calls.length, 1);
      const [call] = frame.calls;
      assert.equal(call.value, value);
      assert.equal(call.commandBytes, 88);
      assert.equal(call.end - call.begin, call.commandBytes);
      assert.equal(call.commandsHex.length, call.commandBytes * 2);
      assert.equal(call.arcs.length, 2);
      assert.equal(call.resolvedReady, 1);
      assert.equal(call.arcs[0][4], value === 9 ? Math.fround(Math.PI / 2)
        : value === 10 ? Math.fround(-Math.PI / 2) : 0);
      assert.equal(call.arcs[0][5], value === 9 ? Math.fround(Math.PI * 1.5)
        : value === 10 ? Math.fround(Math.PI / 2) : Math.fround(Math.PI * 2));
      assert.equal(call.arcs[0][3], 360);
      assert.equal(call.arcs[1][3], 300);
    }
    assert.equal(row.absence.calls[0].value, 255);
    assert.equal(row.later.calls[0].value, 255);
  }
});

test('native local guards suppress calls and selected aliases deduplicate the first five paths', () => {
  assert.equal(original.observations.reduce((sum, row) => sum + row.guards.length, 0), 63);
  for (const row of original.observations) {
    assert.deepEqual(row.guards.map(frame => [frame.name, frame.expectedCalls]),
      playerFrameGuardCases(row.route).map(frame => [frame.name, frame.expectedCalls]));
    for (const frame of row.guards) {
      assert.equal(frame.calls.length, frame.expectedCalls, `${row.route}/${frame.name}`);
      if (frame.name.startsWith('deduplicate-')) assert.equal(frame.calls[0].rgbHex, 'ffe763');
    }
  }
});

test('native deletion clears components and a new generation reuses the slot and pooled player component', () => {
  for (const row of original.observations) {
    const lifecycle = row.lifecycle;
    assert.equal(lifecycle.afterDeletion.entity, lifecycle.beforeDeletion.entity);
    assert.equal(lifecycle.afterDeletion.component, 0);
    assert.equal(lifecycle.afterDeletion.handle, 1);
    assert.equal(lifecycle.afterReuse.entity, lifecycle.beforeDeletion.entity);
    assert.equal(lifecycle.afterReuse.component, lifecycle.beforeDeletion.component);
    assert.equal(lifecycle.afterReuse.handle, 65537);
    assert.equal(lifecycle.afterReuse.byte, 10);
    assert.equal(lifecycle.reusedDefaultFrame.calls[0].value, 0);
    assert.equal(lifecycle.reusedFrame.calls[0].value, 10);
    assert.equal(lifecycle.reuseAbsence.calls[0].value, 10);
    assert.equal(lifecycle.detachedFrame.calls.length, 0);
    assert.equal(lifecycle.deletedFrame.calls.length, Number(row.route.startsWith('selected-')));
    if (row.route.startsWith('selected-')) assert.equal(lifecycle.deletedFrame.calls[0].value, 0);
    if (row.route.startsWith('handle-')) assert.equal(lifecycle.staleHandle.calls.length, 0);
  }
});

test('both independently compiled bounded selectors match all 1901 supported original call ranges', async () => {
  for (const config of ['diagnostic', 'release']) {
    const comparison = await comparePlayerFrame({ original, candidateDirectory: candidates[config] });
    assert.equal(comparison.configuration, config);
    assert.equal(comparison.compared, 1901);
    assert.deepEqual(comparison.mismatches, []);
    assert.equal(comparison.result, 'compared-not-accepted');
    assert(comparison.preconditions.some(text => text.includes('resolved world position')));
    assert(comparison.preconditions.some(text => text.includes('stale selected-component-null')));
  }
});

test('packet, field, function, preserved-section, instrumentation and input identities reject mutations', async () => {
  const mutations = [
    report => { report.observations[0].frames[0].packetHex = '00'; },
    report => { report.observations[0].frames[0].fieldsHex = '060901'; },
    report => { report.originFunctions[0].sha256 = '0'.repeat(64); },
    report => { report.unchangedSections[0].sha256 = '0'.repeat(64); },
    report => { report.instrumentation.prefixHex = '00'; },
    report => { report.input.values.shift(); },
    report => { report.observations[0].guards.pop(); },
    report => { report.driverDependencies[0].sha256 = '0'.repeat(64); },
  ];
  for (const mutate of mutations) {
    const changed = structuredClone(original);
    mutate(changed);
    await assert.rejects(comparePlayerFrame({ original: changed, candidateDirectory: candidates.release }));
  }
});

test('byte and drawing-environment changes produce real candidate output differences', async () => {
  for (const field of ['byte', 'contextHex', 'scaleBits', 'rgbHex', 'resolvedPositionWorldHex']) {
    const changed = structuredClone(original);
    const row = changed.observations[0].frames[9], call = row.calls[0];
    if (field === 'byte') row.byte = 11;
    if (field === 'contextHex') call.contextHex = `${call.contextHex.slice(0, 456)}01000000${call.contextHex.slice(464)}`;
    if (field === 'scaleBits') call.scaleBits = '0000803f';
    if (field === 'rgbHex') call.rgbHex = '000000';
    if (field === 'resolvedPositionWorldHex') call.resolvedPositionWorldHex = '000000000000f03f' + call.resolvedPositionWorldHex.slice(16);
    const comparison = await comparePlayerFrame({ original: changed, candidateDirectory: candidates.release });
    assert.equal(comparison.result, 'different', field);
    assert(comparison.mismatches.length > 0, field);
  }
});

test('independent processes are stable and CLI refuses overwrite and unknown modes', async () => {
  const outputs = [];
  for (let index = 0; index < 2; ++index) {
    const out = path.join(directory, `native-${index}`);
    const child = spawnSync(process.execPath,
      ['tools/client/recovery/player-frame-probe.mjs', '--out', out],
      { cwd: root, encoding: 'utf8', timeout: 60000 });
    assert.equal(child.status, 0, child.stderr);
    outputs.push(await fs.readFile(path.join(out, 'original.json'), 'utf8'));
  }
  assert.equal(outputs[0], outputs[1]);
  const repeated = spawnSync(process.execPath,
    ['tools/client/recovery/player-frame-probe.mjs', '--out', path.join(directory, 'native-0')],
    { cwd: root, encoding: 'utf8' });
  assert.notEqual(repeated.status, 0);
  const unknown = spawnSync(process.execPath,
    ['tools/client/recovery/player-frame-probe.mjs', '--accept-p2', 'true'],
    { cwd: root, encoding: 'utf8' });
  assert.notEqual(unknown.status, 0);
});
