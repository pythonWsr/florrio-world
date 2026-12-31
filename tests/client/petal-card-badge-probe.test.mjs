import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probePetalCardBadge } from '../../tools/client/recovery/petal-card-badge-probe.mjs';

test('original badge preparation retains text, restores fonts and fits once with independent caches',
  async () => {
    const report = await probePetalCardBadge();
    assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
    assert(report.observations.length > 1000);
    assert.deepEqual(report.mismatches, []);
    const row = (name, frame) => report.observations.find(value =>
      value.name === name && value.frame === frame).expected;
    const text = (name, frame) => Buffer.from(row(name, frame)[0], 'hex').toString();
    assert.equal(text('deferred-grouping-initialization', 1), '12');
    assert.equal(text('deferred-grouping-initialization', 2), '12');
    assert.equal(text('cached-grouping-live-template', 1), 'M1');
    assert.equal(text('nul-prefix-equality', 1), 'before');
    assert.equal(row('nul-prefix-equality', 0)[3], 1);
    assert.deepEqual(row('nul-prefix-equality', 0)[5], []);
  });
