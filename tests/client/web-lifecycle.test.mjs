import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { mkdtemp, readFile, rm } from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import test from 'node:test';
import { decodeCanvasCommands } from '../../tools/client/recovery/canvas-commands.mjs';
import { probeWebLifecycle, webLifecycleInputs } from '../../tools/client/recovery/web-lifecycle-probe.mjs';
import { rederiveOriginalWebStateIdentity } from '../../tools/client/recovery/web-state-provenance.mjs';

const root = fileURLToPath(new URL('../../', import.meta.url));
const hash = bytes => createHash('sha256').update(bytes).digest('hex');

test('original Web deletion detaches components, respects generations and retains raster caches', async () => {
  const report = await probeWebLifecycle(), fixture = webLifecycleInputs();
  const identity = await rederiveOriginalWebStateIdentity();
  assert.equal(report.role, 'original');
  assert.equal(report.result, 'observed-not-accepted');
  assert.deepEqual(report.inputFixture, fixture);
  assert.equal(report.inputFixtureSha256, hash(JSON.stringify(fixture)));
  for (const field of ['instrumentation', 'instrumentedSha256', 'unchangedSections', 'originFunctions']) {
    assert.deepEqual(report[field], identity[field]);
  }
  assert.equal(report.observations.length, 8);
  const zeroCommandHash = hash(Buffer.alloc(0));
  for (const scenario of report.observations) {
    assert.deepEqual(scenario.frames.map(frame => frame.id), fixture.steps.map(step => step.id));
    const byId = Object.fromEntries(scenario.frames.map(frame => [frame.id, frame]));
    const first = byId.install.after, warm = byId['warm-cache'];
    assert.equal(first.entityHandle, 32769);
    assert.equal(first.webCount, 1);
    assert.equal(first.activeWeb.value, scenario.value);
    assert.equal(Boolean(first.flags & 1), scenario.arriving);
    assert.equal(first.activeWeb.progressBits, 0);
    assert.equal(first.activeWeb.phaseBits, 0);
    const layers = scenario.value & 2 ? 2 : 1;
    assert.equal(warm.commands.creates.length, layers);
    assert.equal(warm.commands.composites.length, layers);
    assert.equal(warm.after.activeWeb.progressBits, 0x3f800000);
    const surfaces = warm.commands.composites.map(command => command[1]);
    assert.deepEqual(warm.commands.creates.map(command => command[0]), surfaces);
    for (const name of ['absent-tick', 'delete-stale-generation']) {
      const retained = byId[name].after;
      assert.equal(retained.webCount, 1);
      assert.equal(retained.activeWeb.address, first.activeWeb.address);
      assert.equal(retained.activeWeb.value, scenario.value);
    }
    assert.equal(byId['absent-tick'].after.activeWeb.progressBits, warm.after.activeWeb.progressBits);
    assert.equal(byId['absent-tick'].after.activeWeb.phaseBits, warm.after.activeWeb.phaseBits);
    for (const name of ['delete-first', 'delete-current', 'delete-other-slot']) {
      const deleted = byId[name].after;
      assert.equal(deleted.webCount, 0);
      assert.equal(deleted.activeWeb, null);
      assert.equal(deleted.style, 0);
      assert.equal(deleted.transform, 0);
      assert.equal(deleted.entityHandle, name === 'delete-other-slot' ? 2 : 1);
      assert(deleted.trackedComponent);
    }
    for (const name of ['draw-deleted', 'draw-after-current-delete', 'draw-other-deleted']) {
      const deleted = byId[name];
      assert.equal(deleted.precondition, null);
      assert.equal(deleted.commands.bytes, 15);
      assert.equal(deleted.commands.creates.length, 0);
      assert.equal(deleted.commands.composites.length, 0);
      assert.equal(deleted.commands.rootAlphas.length, 0);
    }
    const reused = byId['reuse-same-slot'].after;
    assert.equal(reused.entity, first.entity);
    assert.equal(reused.entityHandle, 65537);
    assert.equal(reused.activeWeb.address, first.activeWeb.address);
    assert.equal(reused.activeWeb.progressBits, 0);
    assert.equal(reused.activeWeb.phaseBits, 0);
    const other = byId['install-other-slot'].after;
    assert.equal(other.entity, first.entity + 408);
    assert.equal(other.activeWeb.address, first.activeWeb.address);
    assert.equal(other.activeWeb.progressBits, 0);
    assert.equal(other.activeWeb.phaseBits, 0);
    for (const name of ['draw-retained', 'draw-reused', 'draw-after-stale-delete', 'draw-other-slot']) {
      const frame = byId[name];
      assert.equal(frame.commands.creates.length, 0, `${scenario.id}/${name}`);
      assert.deepEqual(frame.commands.composites.map(command => command[1]), surfaces);
    }
    for (const name of ['draw-reused', 'draw-other-slot']) {
      assert.deepEqual(byId[name].commands.composites, warm.commands.composites);
      assert.deepEqual(byId[name].commands.rootAlphas, warm.commands.rootAlphas);
      assert.deepEqual(byId[name].precondition.progressBits, fixture.internalDrawPrecondition.progressBits);
    }
    assert.equal(byId['delete-stale-generation'].after.entityHandle, 65537);
    assert.equal(byId['delete-stale-generation'].after.activeWeb.progressBits,
      byId['draw-reused'].after.activeWeb.progressBits);
    assert.equal(byId['delete-stale-generation'].after.activeWeb.phaseBits,
      byId['draw-reused'].after.activeWeb.phaseBits);
    for (const frame of scenario.frames) {
      const raw = Buffer.from(frame.commands.hex, 'hex');
      assert.equal(raw.length, frame.commands.bytes);
      assert.equal(hash(raw), frame.commands.sha256);
      assert(decodeCanvasCommands(raw).length || frame.kind === 'packet');
      if (frame.kind === 'packet') {
        assert.equal(frame.commands.bytes, 0);
        assert.equal(frame.commands.sha256, zeroCommandHash);
        assert.match(frame.packetHex, /^[a-f0-9]+$/);
      } else assert.equal(frame.packetHex, null);
    }
  }
  const directory = await mkdtemp(path.join(os.tmpdir(), 'client-web-lifecycle-repeat-'));
  try {
    for (const repetition of [1, 2]) {
      const out = path.join(directory, String(repetition));
      execFileSync(process.execPath, ['tools/client/recovery/web-lifecycle-probe.mjs', '--out', out],
        { cwd: root, encoding: 'utf8' });
      const repeated = JSON.parse(await readFile(path.join(out, 'observations.json'), 'utf8'));
      assert.deepEqual(repeated, report, `Original execution repetition ${repetition + 1}`);
    }
  } finally {
    await rm(directory, { recursive: true, force: true });
  }
});
