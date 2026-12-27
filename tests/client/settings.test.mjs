import assert from 'node:assert/strict';
import { mkdtemp, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { test } from 'node:test';
import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { compareSettingsGeometry, observeSettingsGeometry,
  probeSettingsAlpha, probeSettingsGeometryNegative,
  probeSettingsInput } from '../../tools/client/recovery/settings-input-probe.mjs';

test('bounded Settings rows match observed command-43 input boundaries', async () => {
  const directory = await mkdtemp(path.join(tmpdir(), 'client-settings-'));
  try {
    const originals = [];
    for (let repeat = 0; repeat < 3; ++repeat) originals.push(await observeSettingsGeometry());
    assert.deepEqual(originals[1].observations, originals[0].observations);
    assert.deepEqual(originals[2].observations, originals[0].observations);
    for (const config of ['diagnostic', 'release']) {
      await buildCandidate({ config, out: path.join(directory, config) });
      const report = await probeSettingsInput(path.join(directory, config));
      assert.equal(report.domain, 'bounded-settings-rows');
      assert.equal(report.observations.length, 3);
      assert.deepEqual(report.observations.map(row => row.command.hex),
        ['032b0409010001', '042b040a010101', '052b0402010001']);
      assert.deepEqual(report.observations.map(row => row.value), [0, 1, 0]);
      const geometry = await compareSettingsGeometry(path.join(directory, config), originals[0]);
      assert.equal(geometry.rectangles, 5);
      assert(geometry.probes >= 300);
      assert.deepEqual(geometry.differences, []);
      const negative = await probeSettingsGeometryNegative(path.join(directory, config));
      assert.equal(negative.exact, true);
      assert.equal(negative.hostCalls.length, 0);
      assert.equal(negative.cases.length, 22);
      const alpha = await probeSettingsAlpha(path.join(directory, config));
      assert.equal(alpha.exact, true);
      assert.equal(alpha.cases, 544);
      const changed = structuredClone(originals[0]);
      changed.observations[0].probes[0].hit ^= 1;
      const mutation = await compareSettingsGeometry(path.join(directory, config), changed);
      assert.deepEqual(mutation.differences.map(row => row.field), ['hit']);
      if (config === 'diagnostic') {
        for (const mutate of [
          value => { value.observations.pop(); },
          value => { value.observations[0].probes = []; },
          value => { value.observations[0].probes[0].x += 1; },
          value => { value.observations[0].probes[0].hit = 2; },
          value => { value.transformation.instrumentedSha256 = '0'.repeat(64); },
          value => { value.transformation.exports.observe_hit = 948; },
          value => { value.driverSha256 = '0'.repeat(64); },
          value => { value.hostCalls.push({ name: 'unexpected' }); },
        ]) {
          const invalid = structuredClone(originals[0]);
          mutate(invalid);
          await assert.rejects(compareSettingsGeometry(path.join(directory, config), invalid));
        }
      }
    }
  } finally {
    await rm(directory, { recursive: true, force: true });
  }
});
