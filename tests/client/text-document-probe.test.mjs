import assert from 'node:assert/strict';
import test from 'node:test';
import { probeTextDocumentCandidate } from '../../tools/client/recovery/text-document-candidate-probe.mjs';

test('TextDocument preserves original text draw command order and measurement surfaces', async () => {
  const report = await probeTextDocumentCandidate();
  assert.equal(report.observations.length, 12);
  assert.equal(report.mismatches.length, 0, JSON.stringify(report.mismatches.slice(0, 2)));
});
