import assert from 'node:assert/strict';
import test from 'node:test';

import { probeHomeSocketOpen } from '../../tools/client/recovery/home-socket-open-probe.mjs';

test('physical open preserves original storage, readiness and notification order',
  { timeout: 120000 }, async () => {
    const report = await probeHomeSocketOpen();
    assert.equal(report.scenarios, 488);
    assert.deepEqual(report.mismatches, []);
    assert.equal(report.transformation.codeAndDataUnchanged, true);
  });
