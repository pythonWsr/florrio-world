import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readFile } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import test from 'node:test';
import { decodeCanvasCommands } from '../../tools/client/recovery/canvas-commands.mjs';
import {
  probeWebLifecycleBoundaries, webLifecycleBoundaryInputs,
} from '../../tools/client/recovery/web-lifecycle-boundaries-probe.mjs';
import { rederiveOriginalWebStateIdentity } from '../../tools/client/recovery/web-state-provenance.mjs';

const root = fileURLToPath(new URL('../../', import.meta.url));
const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const originalReport = probeWebLifecycleBoundaries();
const framesById = scenario => Object.fromEntries(scenario.frames.map(frame => [frame.id, frame]));
const byHandle = (state, handle) => state.live.find(component => component.handle === handle);
const prefixWith = (component, offset, value, width = 1) => {
  const bytes = Buffer.from(component.prefixHex, 'hex');
  if (width === 2) bytes.writeUInt16LE(value, offset);
  else bytes.writeUInt8(value, offset);
  return bytes.toString('hex');
};

function verifySnapshot(state, fixture) {
  assert.equal(state.count, state.live.length);
  assert(state.count <= fixture.snapshot.maximumLiveComponents);
  assert.equal(new Set(state.live.map(component => component.address)).size, state.count);
  assert.equal(new Set(state.live.map(component => component.entity)).size, state.count);
  for (const [index, component] of state.live.entries()) {
    const bytes = Buffer.from(component.prefixHex, 'hex');
    assert.equal(bytes.length, fixture.snapshot.componentPrefixBytes);
    assert.equal(component.poolIndex, index);
    assert.equal(bytes.readUInt32LE(0), component.entity);
    assert.equal(bytes.readUInt16LE(4), component.poolIndex);
    assert.equal(bytes.readUInt32LE(8), component.attachedTick);
    assert.equal(bytes.readUInt8(12), component.value);
    assert.equal(bytes.readUInt32LE(20), component.progressBits);
    assert.equal(bytes.readUInt32LE(24), component.phaseBits);
    const slot = state.slots.find(value => value.slot === (component.handle & 32767));
    assert(slot);
    assert.equal(slot.entity, component.entity);
    assert.equal(slot.storedHandle, component.handle);
    assert.equal(slot.component, component.address);
  }
  for (const slot of state.slots) {
    const component = state.live.find(value => value.entity === slot.entity);
    assert.equal(slot.component, component?.address ?? null);
    if (!slot.entity) {
      for (const field of ['storedHandle', 'flags', 'style', 'transform', 'component']) {
        assert.equal(slot[field], null);
      }
    }
  }
}

function verifyObservedInvariants(report) {
  const fixture = webLifecycleBoundaryInputs();
  assert.deepEqual(report.inputFixture, fixture);
  assert.equal(report.inputFixtureSha256, hash(JSON.stringify(fixture)));
  assert.equal(report.role, 'original');
  assert.equal(report.result, 'observed-not-accepted');
  assert.equal(report.comparisonEligible, false);
  assert.equal(report.semanticAcceptance, false);
  assert.equal(report.instrumentation.kind, 'exports-only');
  assert.deepEqual(report.stability.runHashes,
    report.runs.map(run => hash(JSON.stringify(run.scenarios))));
  assert.equal(report.stability.identical, true);
  assert(report.stability.runHashes.every(value => value === report.stability.runHashes[0]));
  for (const run of report.runs) {
    assert.deepEqual(run.scenarios.map(scenario => scenario.id), fixture.scenarios.map(scenario => scenario.id));
    for (const scenario of run.scenarios) {
      const input = fixture.scenarios.find(value => value.id === scenario.id);
      assert.deepEqual(scenario.frames.map(frame => frame.id), input.steps.map(step => step.id));
      assert.equal(scenario.supportedInput, input.supportedInput !== false);
      assert.equal(scenario.completed, scenario.supportedInput);
      for (const [index, frame] of scenario.frames.entries()) {
        const step = input.steps[index];
        verifySnapshot(frame.before, fixture);
        verifySnapshot(frame.after, fixture);
        if (index) assert.deepEqual(frame.before, scenario.frames[index - 1].after);
        assert.equal(frame.kind, step.kind);
        assert.equal(frame.handle, step.handle ?? null);
        const raw = Buffer.from(frame.commands.hex, 'hex');
        assert.equal(raw.length, frame.commands.bytes);
        assert.equal(hash(raw), frame.commands.sha256);
        assert.deepEqual(decodeCanvasCommands(raw).map(command => command.opcode), frame.commands.opcodes);
        assert.deepEqual(frame.commands.releases, []);
        assert(Array.isArray(frame.imports));
        if (step.kind === 'packet') {
          assert.match(frame.packetHex, /^[a-f0-9]+$/);
          assert.equal(frame.commands.bytes, 0);
        } else assert.equal(frame.packetHex, null);
        if (scenario.supportedInput) assert.equal(frame.failure, null);
        else if (index < scenario.frames.length - 1) assert.equal(frame.failure, null);
      }
    }
  }
}

test('original Web boundary evidence retains identities and three unchanged stable executions', async () => {
  const report = await originalReport, identity = await rederiveOriginalWebStateIdentity();
  verifyObservedInvariants(report);
  assert.equal(report.runs.length, 3);
  assert.equal(report.inputFixture.scenarios.length, 7);
  assert.equal(report.inputFixture.scenarios.reduce((sum, scenario) => sum + scenario.steps.length, 0), 617);
  for (const field of ['instrumentation', 'instrumentedSha256', 'unchangedSections', 'originFunctions']) {
    assert.deepEqual(report[field], identity[field]);
  }
  for (const source of [report.driver, ...report.driver.dependencies]) {
    assert.equal(hash(await readFile(path.join(root, source.path))), source.sha256);
  }
});

test('simultaneous original Web components animate independently and use dense swap removal', async () => {
  const report = await originalReport;
  for (const run of report.runs) {
    for (const scenario of run.scenarios.filter(value => value.family === 'simultaneous')) {
      const frames = framesById(scenario), attached = frames['attach-three'].after;
      assert.deepEqual(attached.live.map(component => component.handle), [32769, 32770, 32771]);
      for (const component of attached.live) {
        assert.equal(component.progressBits, 0);
        assert.equal(component.phaseBits, 0);
      }
      const seeded = frames['seed-third'].after;
      assert.equal(new Set(seeded.live.map(component => component.progressBits)).size, 3);
      assert.equal(new Set(seeded.live.map(component => component.phaseBits)).size, 3);
      for (const id of ['draw-first', 'draw-second', 'draw-third']) {
        const frame = frames[id];
        for (const component of frame.before.live.filter(value => value.handle !== frame.handle)) {
          assert.deepEqual(byHandle(frame.after, component.handle), component);
        }
      }
      assert.deepEqual(frames['absent-three'].after, frames['absent-three'].before);
      const removed = frames['delete-middle'], last = byHandle(removed.before, 32771);
      assert.deepEqual(removed.after.live.map(component => component.handle), [32769, 32771]);
      assert.deepEqual(byHandle(removed.after, 32769), byHandle(removed.before, 32769));
      assert.deepEqual(byHandle(removed.after, 32771), {
        ...last, poolIndex: 1, prefixHex: prefixWith(last, 4, 1, 2),
      });
      assert.deepEqual(frames['repeat-middle-delete'].before, frames['repeat-middle-delete'].after);
      const reattached = frames['reuse-middle'].after;
      const fresh = byHandle(reattached, 65538), old = byHandle(removed.before, 32770);
      assert.deepEqual(reattached.live.map(component => component.handle), [32769, 32771, 65538]);
      assert.equal(fresh.entity, old.entity);
      assert.equal(fresh.address, old.address);
      assert.equal(fresh.poolIndex, 2);
      assert(fresh.attachedTick > old.attachedTick);
      assert.equal(fresh.progressBits, 0);
      assert.equal(fresh.phaseBits, 0);
      assert.deepEqual(frames['delete-stale-middle'].before, frames['delete-stale-middle'].after);
      assert(frames['draw-old-slot-reference'].commands.composites.length > 0);
      const firstRemoved = frames['delete-first'];
      assert.deepEqual(firstRemoved.after.live.map(component => component.handle), [65538, 32771]);
      const swapped = byHandle(firstRemoved.before, 65538);
      assert.deepEqual(byHandle(firstRemoved.after, 65538), {
        ...swapped, poolIndex: 0, prefixHex: prefixWith(swapped, 4, 0, 2),
      });
      assert.equal(frames['delete-remaining'].after.count, 0);
      assert.equal(frames['draw-deleted-first'].commands.hex, '03000000000e000000000400000000');
    }
  }
});

test('all original sparse Web u8 updates change only byte 12 and retain live animation', async () => {
  const report = await originalReport;
  for (const run of report.runs) {
    for (const scenario of run.scenarios.filter(value => value.family === 'value-updates')) {
      const frames = framesById(scenario);
      for (let value = 0; value < 256; ++value) {
        const frame = frames[`value-${value}`], before = frame.before.live[0];
        const expected = structuredClone(frame.before);
        expected.live[0] = { ...before, value, prefixHex: prefixWith(before, 12, value) };
        assert.deepEqual(frame.after, expected, `${scenario.id}/value-${value}`);
        assert.equal(frame.after.live[0].progressBits, frames['seed-animation'].after.live[0].progressBits);
        assert.equal(frame.after.live[0].phaseBits, frames['seed-animation'].after.live[0].phaseBits);
      }
      for (const value of [0, 1, 2, 3, 255]) {
        const frame = frames[`draw-value-${value}`];
        assert.equal(frame.after.live[0].value, value);
        assert.equal(frame.commands.composites.length, value & 2 ? 2 : 1);
      }
    }
  }
});

test('original deletion guards do not conflate full-handle deletion with direct slot drawing', async () => {
  const report = await originalReport;
  const unchangedDeletes = [
    'delete-before-allocation', 'delete-invalid-low-handles', 'delete-unattached-same-chunk',
    'delete-unallocated-chunks', 'delete-wrong-generation', 'repeat-current-delete',
    'delete-previous-generation', 'delete-lower-generations', 'repeat-chunk-boundaries-delete',
  ];
  for (const run of report.runs) {
    const scenario = run.scenarios.find(value => value.family === 'generation-boundaries');
    const frames = framesById(scenario);
    for (const id of unchangedDeletes) assert.deepEqual(frames[id].after, frames[id].before, id);
    for (const id of ['delete-current', 'delete-next-generation', 'delete-highest-generation',
      'delete-chunk-boundaries']) {
      const frame = frames[id];
      assert.equal(frame.after.count, 0);
      for (const component of frame.before.live) {
        const slot = frame.after.slots.find(value => value.slot === (component.handle & 32767));
        assert.equal(slot.storedHandle, component.handle & 32767);
        assert.equal(slot.style, 0);
        assert.equal(slot.transform, 0);
        assert.equal(slot.component, null);
      }
    }
    const staleDraw = frames['draw-previous-slot-reference'];
    assert.equal(staleDraw.handle, 32769);
    assert.equal(staleDraw.before.live[0].handle, 65537);
    assert(staleDraw.commands.composites.length > 0);
    assert.notEqual(staleDraw.after.live[0].phaseBits, staleDraw.before.live[0].phaseBits);
    assert.deepEqual(frames['attach-chunk-boundaries'].after.live.map(component => component.handle),
      [33279, 33280, 0xffffffff]);
    assert.equal(frames['draw-deleted-maximum-slot'].commands.hex, '03000000000e000000000400000000');
  }
});

test('unsupported repeated fresh full-record fixtures retain the native trap and stop', async () => {
  const report = await originalReport;
  assert.equal(report.failures.length, 6);
  for (const run of report.runs) {
    for (const scenario of run.scenarios.filter(value => value.family === 'unsupported-full-record')) {
      assert.equal(scenario.supportedInput, false);
      assert.equal(scenario.completed, false);
      assert.deepEqual(scenario.frames.map(frame => frame.id), ['attach', 'seed-animation', 'repeat-full-record']);
      const failed = scenario.frames.at(-1), before = failed.before.live[0];
      assert.equal(failed.failure.name, 'RuntimeError');
      assert.equal(failed.failure.message, 'memory access out of bounds');
      assert.match(failed.failure.stack, /wasm-function\[1568\]:0x1451bf/);
      assert.equal(failed.failure.stoppedAfterOriginalFailure, true);
      assert.match(failed.packetHex, /^02002f00000001000200(?:ca|4a)/);
      assert.deepEqual(failed.imports, []);
      assert.equal(before.value, 255);
      assert.deepEqual(failed.after.live[0], {
        ...before, value: 2, prefixHex: prefixWith(before, 12, 2),
      });
    }
  }
});

test('single-field mutations cannot pass original boundary evidence invariants', async () => {
  const report = await originalReport;
  const changed = structuredClone(report);
  changed.runs[0].scenarios[0].frames[0].after.live[0].progressBits ^= 1;
  changed.stability.runHashes = changed.runs.map(run => hash(JSON.stringify(run.scenarios)));
  changed.stability.identical = false;
  assert.throws(() => verifyObservedInvariants(changed), assert.AssertionError);
  const internallyChanged = structuredClone(report);
  for (const run of internallyChanged.runs) {
    run.scenarios[0].frames[0].after.live[0].progressBits ^= 1;
  }
  internallyChanged.stability.runHashes = internallyChanged.runs.map(run => hash(JSON.stringify(run.scenarios)));
  assert.throws(() => verifyObservedInvariants(internallyChanged), assert.AssertionError);
});
