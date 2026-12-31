import assert from 'node:assert/strict';
import { test } from 'node:test';

import { probePetalCardBadgeRenderer } from '../../tools/client/recovery/petal-card-badge-renderer-probe.mjs';
import { decodeCanvasCommands } from '../../tools/client/recovery/canvas-commands.mjs';

test('whole original badge branch matches motion, path, text and persistent drawing state', async () => {
  const report = await probePetalCardBadgeRenderer();
  assert.equal(report.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(report.transformation.originalBodyCount, 7572);
  assert(report.cases.length > 400 && report.observations.length > 1000);
  assert(report.cases.some(item => item.name === 'continuous-retention'));
  assert.deepEqual(report.mismatches, []);
  const hidden = report.observations.find(row => row.name === 'motion-0-0-false');
  assert.equal(hidden.expected[5], '');
  assert.deepEqual(hidden.expected[6], []);
  const full = report.observations.find(row => row.name === 'motion-1-0-true');
  const commands = decodeCanvasCommands(Buffer.from(full.expected[5], 'hex'));
  assert(commands.length > 10);
  assert.equal(full.expected[8], 1);
  assert.equal(full.expected[10], 1);
  const fading = report.observations.filter(row => row.name === 'continuous-retention');
  assert(fading.some(row => row.frame > 150 && row.expected[5] !== ''));
  assert(fading.every(row => row.matches));
});
