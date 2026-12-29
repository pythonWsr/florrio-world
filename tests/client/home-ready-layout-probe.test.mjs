import assert from 'node:assert/strict';
import test from 'node:test';
import {
  homeReadyLayoutCases, probeHomeReadyLayout,
} from '../../tools/client/recovery/home-ready-layout-probe.mjs';

test('Ready layout preserves original primary and sequential composite measurements',
  async () => {
    const cases = homeReadyLayoutCases();
    const report = await probeHomeReadyLayout();
    assert.equal(report.schema, 'client.home-ready-layout-observation/1');
    assert.equal(report.observations.length, cases.length);
    assert.equal(report.observations.length, 241);
    assert(report.observations.some(row => row.operation === 'primary'));
    assert(report.observations.some(row => row.operation === 'composite'));
    assert(report.transformation.codeAndDataUnchanged);
    assert.equal(report.imports.completeMemoryCopies, 0);
    assert.equal(report.nicknameFormatting.length, 9);
    assert(report.nicknameFormatting.every(row => row.guardPreserved));
    assert.equal(report.candidateSources.length, 3);
    assert.equal(report.result, 'measured-not-homepage-accepted');
  });
