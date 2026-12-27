import assert from 'node:assert/strict';
import { test } from 'node:test';
import { probeWebArrival } from '../../tools/client/recovery/world-probe.mjs';
import { validateWebObservation } from '../../tools/client/recovery/web-render-compare.mjs';

test('Web observation identities and effective preconditions cannot be omitted or relabelled', async () => {
  const original = await probeWebArrival();
  validateWebObservation(original, 'original');
  assert.throws(() => validateWebObservation(original, 'made-up'));
  assert.throws(() => validateWebObservation(original, 'candidate'));
  const mutations = [
    value => { value.schema = 'unrelated-kind'; },
    value => { value.caseId = 'unrelated-case'; },
    value => { delete value.driverSha256; },
    value => { delete value.driverDependencies; },
    value => { delete value.originFunctions; },
    value => { delete value.instrumentedSha256; },
    value => { delete value.unchangedSections; },
    value => { delete value.environment; },
    value => { delete value.observations[0].preconditions; },
    value => { value.observations[0].preconditions.styleVisible = false; },
    value => { value.observations[0].preconditions.clockMilliseconds = -1; },
    value => { value.observations[0].preconditions.rootTranslation = [999, 999]; },
    value => { value.observations[0].nativeArriving = !value.observations[0].nativeArriving; },
    value => { delete value.observations[0].packetHex; },
    value => { delete value.observations[0].imports; },
    value => { value.driverSha256 = '0'.repeat(64); },
    value => { value.driverDependencies[0].sha256 = '0'.repeat(64); },
    value => { value.environment.node = 'different'; },
    value => { value.originFunctions[0].sha256 = '0'.repeat(64); },
    value => { value.originFunctions.push(value.originFunctions[0]); },
    value => { value.unchangedSections[0].sha256 = '0'.repeat(64); },
    value => { value.instrumentedSha256 = '0'.repeat(64); },
    value => { value.observations[0].packetHex = '00'; },
    value => { value.observations[0].imports = []; },
    value => { value.observations[0].imports[0].args[0] = 0; },
    value => { value.result = 'accepted'; },
  ];
  mutations.forEach((mutate, index) => {
    const changed = structuredClone(original);
    mutate(changed);
    assert.throws(() => validateWebObservation(changed, 'original'), `Invalid Web observation mutation ${index}`);
  });
});
