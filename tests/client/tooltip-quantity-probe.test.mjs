import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeTooltipQuantity } from '../../tools/client/recovery/tooltip-quantity-probe.mjs';

test('whole original quantity formatting preserves grouping, truncation and cache lifetime',
  async () => {
    const report = await probeTooltipQuantity();
    assert.equal(report.transformation.codeAndDataUnchanged, true);
    assert(report.observations.length > 6000);
    assert.deepEqual(report.mismatches, []);
    assert.equal(report.fatal.length, 5);
    assert.equal(report.cases.filter(item => item.name.startsWith('embedded-')).length, 7);
    const cached = report.observations.filter(row =>
      row.name === 'cached-grouping-current-suffix');
    assert.equal(cached.length, 4);
    assert.equal(Buffer.from(cached[1].expected, 'hex').toString().split('\0')[0], 'Y1.2');
  });
