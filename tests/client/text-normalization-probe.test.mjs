import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeTextNormalization } from '../../tools/client/recovery/text-normalization-probe.mjs';
import { probeUtf8procTables } from '../../tools/client/recovery/utf8proc-tables-probe.mjs';

test('vendored Unicode tables exactly match the frozen static data', async () => {
  const result = await probeUtf8procTables();
  assert(result.arrays.every(array => array.byteMismatches === 0));
  assert.equal(result.properties.codepointMismatches, 0);
  assert.equal(result.properties.sourceSha256, result.properties.originalSha256);
});

test('unchanged utf8proc matches whole original text normalization', async () => {
  const result = await probeTextNormalization();
  assert.equal(result.transformation.codeAndDataUnchanged, true);
  assert.equal(result.scalarCount, 1112064);
  assert(result.sequenceCount > 77000);
  assert.equal(result.mismatchCount, 0);
  assert.deepEqual(result.mismatches, []);
  assert.equal(result.originalOutputSha256, result.candidateOutputSha256);
});
