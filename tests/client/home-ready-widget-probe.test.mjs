import assert from 'node:assert/strict';
import { test } from 'node:test';
import { probeHomeReadyWidget } from '../../tools/client/recovery/home-ready-widget-probe.mjs';

test('original Ready biome chooser retains mask, strict deadline and optional-owner gates', async () => {
  const observed = await probeHomeReadyWidget();
  assert.equal(observed.result, 'observed-not-accepted');
  assert(observed.transformation.codeAndDataUnchanged);
  assert.deepEqual(observed.functions,
    { observe_biome_allowed: 2007, observe_biome_choices_visible: 2009 });
  assert.equal(observed.allowed.length, 1024);
  assert.equal(observed.visibility.length, 1024);
  assert.equal(observed.ownerGates.length, 4);
  assert.deepEqual(observed.hostCalls, []);
  const allowed = (mask, deadline) => observed.allowed.find(
    row => row.mask === mask && row.deadline === deadline).values;
  const visible = (mask, deadline) => observed.visibility.find(
    row => row.mask === mask && row.deadline === deadline).visible;
  assert.deepEqual(allowed(0, 'absent'), [false, false, false, false, false, false, false, false, false]);
  assert.deepEqual(allowed(1, 'absent'), [false, true, false, false, false, false, false, false, false]);
  assert.deepEqual(allowed(2, 'absent'), [false, true, true, false, false, false, false, false, false]);
  assert.deepEqual(allowed(0, 'after'), [false, false, false, false, false, true, false, false, false]);
  assert.equal(visible(1, 'equal'), false);
  assert.equal(visible(2, 'equal'), true);
  assert.equal(visible(31, 'after'), false);
  assert.equal(visible(128, 'equal'), false);
  assert(observed.allowed.every(row => row.values[0] === false));
  assert(observed.preconditions.some(row => row.includes('explicit fixture inputs')));
  assert(observed.gaps.some(row => row.includes('does not observe natural startup')));
});
