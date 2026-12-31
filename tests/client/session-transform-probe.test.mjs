import assert from 'node:assert/strict';
import test from 'node:test';

import {
  probeSessionTransform, sessionTransformCases,
} from '../../tools/client/recovery/session-transform-probe.mjs';

test('session snapshot consumption preserves original transform animation ownership',
  { timeout: 120000 }, async () => {
    const report = await probeSessionTransform();
    assert.equal(report.scenarios, sessionTransformCases().length);
    assert(report.frames >= 80);
    assert.deepEqual(report.mismatches, []);
    assert.equal(report.instrumentation.kind, 'exports-only');
    assert(report.unchangedSections.some(section => section.id === 10));
    assert(report.unchangedSections.some(section => section.id === 11));
  });
