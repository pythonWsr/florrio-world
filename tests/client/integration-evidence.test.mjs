import test from 'node:test';
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { integrationEvidenceFiles, verifyIntegrationEvidence,
  writeIntegrationEvidence } from '../../tools/client/recovery/integration-evidence.mjs';
import { startupBuild } from '../../tools/client/recovery/startup-audit.mjs';

const root = fileURLToPath(new URL('../../', import.meta.url));
const sha256 = bytes => createHash('sha256').update(bytes).digest('hex');
const original = { build: startupBuild,
  js: fs.readFileSync(path.join(root, 'reference/52618cae/client.js')) };

test('startup audit binds only integration evidence to the existing original JS key', async () => {
  const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'client-integration-evidence-'));
  try {
    const result = await writeIntegrationEvidence(original, directory);
    assert.deepEqual(integrationEvidenceFiles(original.build), ['startup-audit.json']);
    assert.equal(result.evidence.length, 1);
    const [record] = result.evidence;
    assert.equal(record.role, 'project-integration');
    assert.equal(record.originalId, `${startupBuild}/host/javascript/${sha256(original.js)}`);
    assert.deepEqual(result.files[record.path], { bytes: record.bytes, sha256: record.sha256 });
    await verifyIntegrationEvidence(original, directory, result.evidence);
    const wrongOriginal = { ...original, js: Buffer.from('not the archived JS') };
    await assert.rejects(() => verifyIntegrationEvidence(wrongOriginal, directory, result.evidence),
      /JS differs from audited original/);
    const wrongDirectory = path.join(directory, 'wrong-original');
    fs.mkdirSync(wrongDirectory);
    await assert.rejects(() => writeIntegrationEvidence(wrongOriginal, wrongDirectory),
      /JS differs from audited original/);
    const other = { ...original, build: '0'.repeat(40) };
    assert.deepEqual(await writeIntegrationEvidence(other, directory), { evidence: [], files: {} });
    await verifyIntegrationEvidence(other, directory, []);
    await assert.rejects(() => verifyIntegrationEvidence(other, directory, result.evidence),
      /Missing or duplicate/);
  } finally {
    fs.rmSync(directory, { recursive: true, force: true });
  }
});

test('integration evidence rejects omitted, duplicated, forged, untrusted and stale reports', async () => {
  const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'client-integration-negative-'));
  const outside = fs.mkdtempSync(path.join(os.tmpdir(), 'client-integration-outside-'));
  try {
    const { evidence } = await writeIntegrationEvidence(original, directory);
    const [clean] = evidence;
    for (const changed of [[], [clean, clean]]) {
      await assert.rejects(() => verifyIntegrationEvidence(original, directory, changed),
        /Missing or duplicate/);
    }
    for (const changes of [
      { schema: 'florr.client-comparison/1' }, { role: 'original-candidate' },
      { build: '0'.repeat(40) }, { scope: 'original-equivalence' },
      { originalId: `${startupBuild}/host/discovery-incomplete` },
      { bytes: clean.bytes + 1 }, { sha256: '0'.repeat(64) },
      { path: '../startup-audit.json' }, { path: '/private/tmp/startup-audit.json' },
      { path: 'goals/client/README.md' }, { path: 'server/main.cpp' },
      { path: 'missing.json' },
    ]) {
      await assert.rejects(() => verifyIntegrationEvidence(original, directory, [{ ...clean, ...changes }]));
    }
    const full = path.join(directory, clean.path), originalBytes = fs.readFileSync(full);
    for (const mutate of [
      report => { report.sourceInventories.pop(); },
      report => { report.sourceInventories.push(report.sourceInventories[0]); },
      report => { report.driver.sha256 = '0'.repeat(64); },
      report => { report.environment.node = 'different-environment'; },
      report => { report.catalogPreparation.originalWasmExecuted = true; },
    ]) {
      const report = JSON.parse(originalBytes);
      mutate(report);
      const bytes = Buffer.from(JSON.stringify(report));
      fs.writeFileSync(full, bytes);
      const forged = { ...clean, bytes: bytes.length, sha256: sha256(bytes) };
      await assert.rejects(() => verifyIntegrationEvidence(original, directory, [forged]),
        /differs from rederived/);
    }
    fs.unlinkSync(full);
    const externalFile = path.join(outside, 'audit.json');
    fs.writeFileSync(externalFile, originalBytes);
    fs.symlinkSync(externalFile, full);
    await assert.rejects(() => verifyIntegrationEvidence(original, directory, evidence), /symlink escapes/);
    fs.unlinkSync(full);
    fs.symlinkSync(path.join(outside, 'missing.json'), full);
    await assert.rejects(() => verifyIntegrationEvidence(original, directory, evidence), /symlink escapes|ENOENT/);
  } finally {
    fs.rmSync(directory, { recursive: true, force: true });
    fs.rmSync(outside, { recursive: true, force: true });
  }
});
