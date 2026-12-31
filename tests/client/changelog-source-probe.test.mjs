import assert from 'node:assert/strict';
import test from 'node:test';
import { probeChangelogSource } from '../../tools/client/recovery/changelog-source-probe.mjs';

for (const emscripten of [false, true]) {
  test(`Changelog source lifecycle matches unchanged original (${emscripten ? 'SDK' : 'native'})`, async () => {
    const report = await probeChangelogSource({ emscripten });
    assert.equal(report.observations.length, 216);
    assert.equal(report.mismatches.length, 0,
      JSON.stringify(report.mismatches.slice(0, 1)));
    assert.equal(report.fingerprintLibraryVerified, emscripten);
    assert.equal(report.transformation.codeAndDataUnchanged, true);
    const empty = report.observations.find(row => row.name === 'custom-2:old:lazy');
    assert.equal(empty.revision, '1718946846');
    const delayed = report.observations.find(
      row => row.name === 'custom-6:other-locale:lazy');
    assert.equal(delayed.expected[0].sourceInitialized, false);
    assert.equal(delayed.expected[0].revision, null);
    assert.equal(delayed.expected[2].sourceInitialized, true);
    assert.equal(delayed.expected[2].revision, null);
  });
}
