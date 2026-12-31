import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeGroupedQuantity } from '../../tools/client/recovery/grouped-quantity-probe.mjs';

test('whole original grouped formatter preserves unsigned arithmetic, output bounds and cache lifetime',
  async () => {
    const report = await probeGroupedQuantity();
    assert.equal(report.transformation.codeAndDataUnchanged, true);
    assert(report.observations.length > 3000);
    assert.deepEqual(report.unexplainedMismatches, []);
    assert.deepEqual(report.mismatches, report.hostLibcDifferences.map(value => value.index));
    assert(report.hostLibcDifferences.length <= 1);
    const text = (name, frame) => {
      const value = report.observations.find(value =>
        value.name === name && value.frame === frame);
      return Buffer.from(value.expected, 'hex').toString().split('\0')[0];
    };
    assert.equal(text('cached-grouping-live-suffix', 1), 'M1');
    assert.equal(text('deferred-initialization', 2), '-');
    assert.equal(text('deferred-initialization', 3), '12');
    assert.equal(text('deferred-initialization', 4), '12');
    assert.equal(report.cases.filter(value => value.name.startsWith('embedded-')).length, 7);
  });
