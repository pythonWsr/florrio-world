import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probeInventoryTypeOrder } from '../../tools/client/recovery/inventory-type-order-probe.mjs';

test('whole original Inventory ordering matches all seven locales', async () => {
  const report = await probeInventoryTypeOrder();
  assert.equal(report.transformation.codeAndDataUnchanged, true);
  assert.equal(report.observations.length, 7);
  assert(report.caseCount > 4000);
  assert.deepEqual(report.mismatches, []);
  const portuguese = report.observations.find(row => row.locale === 'pt-BR');
  assert(portuguese.originalWarnings.join('').includes('Bad translation args'));
  assert.equal(Buffer.from(portuguese.expected.names[93].text, 'hex').toString(), 'Fragment');
  assert.equal(Buffer.from(portuguese.expected.uniqueMjolnir, 'hex').toString(), 'Mj\u00f6lnir');
});
