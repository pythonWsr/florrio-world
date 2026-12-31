import assert from 'node:assert/strict';
import test from 'node:test';

import { probeChangelog } from '../../tools/client/recovery/changelog-probe.mjs';
import { probeChangelogMotion } from '../../tools/client/recovery/changelog-motion-probe.mjs';

test('Changelog parser matches the original byte-preserving line groups', async () => {
  const report = await probeChangelog();
  assert.equal(report.observations.length, 30);
  assert.equal(report.mismatches.length, 0, JSON.stringify(report.mismatches.slice(0, 1)));
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert.equal(report.transformation.preservedSections.every(
    row => row.originalSha256 === row.patchedSha256), true);
  assert.equal(report.observations.every(row =>
    row.calls.join(',') === 'read-custom-changelog,remove-custom-changelog'), true);
  const find = name => report.observations.find(row => row.name === name);
  assert.equal(find('vi_VN').expected.length, 107);
  assert.equal(find('ru_RU').expected.length, 157);
  assert.deepEqual(find('edge-13').expected, [{ date: '', lines: [''] }]);
  assert.deepEqual(find('edge-9').expected, [{
    date: Buffer.from('Next').toString('hex'),
    lines: [Buffer.from('body').toString('hex')],
  }]);
});

test('Changelog motion matches the unchanged original expression slice', async () => {
  const report = await probeChangelogMotion();
  assert.equal(report.observations.length, 606);
  assert.equal(report.mismatches.length, 0, JSON.stringify(report.mismatches.slice(0, 1)));
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert.equal(report.transformation.slice.function, 3969);
});
