import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeMeasuredTextDraw } from '../../tools/client/recovery/measured-text-draw-probe.mjs';

test('complete original measured text drawing preserves commands and host call order', async () => {
  const report = await probeMeasuredTextDraw();
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert(report.observations.length >= 620);
  assert.deepEqual(report.mismatches, []);
  assert(report.cases.some(item => item.native && !item.cache));
  assert(report.cases.some(item => Buffer.from(item.text, 'hex').includes(0)));
});
