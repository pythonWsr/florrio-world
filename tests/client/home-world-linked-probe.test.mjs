import assert from 'node:assert/strict';
import test from 'node:test';

import {
  homeWorldLinkedCases, probeHomeWorldLinked,
} from '../../tools/client/recovery/home-world-linked-probe.mjs';

test('linked world references preserve exact identity and independent ownership',
  { timeout: 120000 }, async () => {
    const report = await probeHomeWorldLinked();
    assert.equal(report.scenarios, homeWorldLinkedCases().length);
    assert(report.frames > 200);
    assert.equal(report.partialFrames, 3);
    assert.deepEqual(report.mismatches, []);
    assert.equal(report.instrumentation.kind, 'exports-only');
    assert(report.unchangedSections.some(section => section.id === 10));
    assert(report.unchangedSections.some(section => section.id === 11));
  });
