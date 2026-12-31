import assert from 'node:assert/strict';
import test from 'node:test';

import { probeMapResource } from '../../tools/client/recovery/map-resource-probe.mjs';

test('typed map resource descriptors match original f464 fields', async () => {
  const report = await probeMapResource();
  assert.equal(report.result, 'local-differential-passed');
  assert.deepEqual(report.mismatches, []);
  assert.equal(report.observations.length, 38);
  assert.equal(report.staticSources.length, 28);
  assert.deepEqual(report.hostCalls.map(item => item.name).filter(name => name !== 'Ka'), []);
});
