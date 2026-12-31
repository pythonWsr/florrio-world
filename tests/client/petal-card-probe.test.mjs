import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probePetalCard } from '../../tools/client/recovery/petal-card-probe.mjs';

test('original card lifecycle and descriptor/side dirty/font/cache updates agree', async () => {
  const report = await probePetalCard();
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert(report.observations.length >= 5000);
  assert(report.steps.some(step => step.name === 'destroy-registry-before-card'));
  assert(report.steps.some(step => step.name === 'move-detached-card'));
  assert(report.steps.some(step => step.name === 'descriptor-equal-repeat'));
  assert(report.steps.some(step => step.name === 'side-sixty-equal-repeat'));
  assert.deepEqual(report.mismatches, []);
});
