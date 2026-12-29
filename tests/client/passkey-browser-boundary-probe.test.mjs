import assert from 'node:assert/strict';
import test from 'node:test';

import { probePasskeyBrowserBoundary } from '../../tools/client/recovery/passkey-browser-boundary-probe.mjs';

test('unchanged original WebAuthn browser expressions preserve their bounded API contract', async () => {
  const report = await probePasskeyBrowserBoundary();
  assert.equal(report.schema, 'client.passkey-browser-boundary/1');
  assert.equal(report.caseCount, 20);
  assert.equal(report.expressions.create.line, 85);
  assert.equal(report.expressions.get.line, 87);
  assert.equal(report.expressions.relyingParty.line, 107);
  assert.equal(report.cases.length, 20);
  assert.equal(new Set(report.cases.map(entry => entry.name)).size, 20);
});
