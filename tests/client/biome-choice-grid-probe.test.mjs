import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeBiomeChoiceGrid } from '../../tools/client/recovery/biome-choice-grid-probe.mjs';

test('biome choice grid and wrapper match original float32 caches and wrapping', async () => {
  const report = await probeBiomeChoiceGrid();
  assert.equal(report.exact, true);
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert.equal(report.caseCount, 1155);
  assert.deepEqual(Object.keys(report.hostCalls), ['a.Ka']);
  assert(report.hostCalls['a.Ka'] > 1000);
  assert(report.observations.every(row => row.exact));
  assert.equal(Object.keys(report.candidateSources).length, 3);
  const row = name => report.observations.find(value => value.name === name).snapshot;
  assert.equal(row('empty-source')[2], 0);
  assert.equal(row('empty-source')[3], 0);
  assert.equal(row('all-hidden-source')[2], 5);
  assert.equal(row('all-hidden-source')[3], 1);
  assert.equal(row('maximum-capacity')[2], 16);
  assert.equal(row('maximum-capacity')[3], 16);
  assert.equal(row('cache-grid-only-invalidated')[0], 0);
  assert.equal(row('cache-grid-only-invalidated')[1], 1);
  assert.deepEqual(row('cache-grid-fill'), row('cache-grid-stale'));
  assert.deepEqual(row('cache-wrapper-fill'), row('cache-wrapper-stale'));
});
