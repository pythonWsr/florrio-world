import assert from 'node:assert/strict';
import test from 'node:test';
import { probeChangelogReadState } from '../../tools/client/recovery/changelog-read-state-probe.mjs';

for (const emscripten of [false, true]) {
  test(`Changelog read state matches unchanged original (${emscripten ? 'SDK' : 'native'})`, async () => {
    const report = await probeChangelogReadState({ emscripten });
    assert.equal(report.observations.length, 40);
    assert.equal(report.mismatches.length, 0,
      JSON.stringify(report.mismatches.slice(0, 1)));
    assert.equal(report.fingerprintLibraryVerified, emscripten);
    assert.equal(report.transformation.codeAndDataUnchanged, true);
    assert(report.transformation.preservedSections.every(
      row => row.originalSha256 === row.patchedSha256));
  });
}
