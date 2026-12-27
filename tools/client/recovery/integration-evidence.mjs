import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { createHash } from 'node:crypto';
import { createStartupAudit, startupBuild, verifyStartupAudit } from './startup-audit.mjs';

const sha256 = bytes => createHash('sha256').update(bytes).digest('hex');
const artifact = 'startup-audit.json';
const scope = 'project-integration-audit-not-original-equivalence';

export function integrationEvidenceFiles(build) {
  return build === startupBuild ? [artifact] : [];
}

function reference(original, bytes, audit) {
  assert.equal(sha256(original.js), audit.derivative?.original?.sha256,
    'Project integration evidence JS differs from audited original');
  return { path: artifact, bytes: bytes.length, sha256: sha256(bytes),
    schema: 'florr.project-startup-audit/1', build: original.build, scope,
    role: 'project-integration',
    originalId: `${original.build}/host/javascript/${sha256(original.js)}` };
}

export async function writeIntegrationEvidence(original, directory) {
  if (!integrationEvidenceFiles(original.build).length) return { evidence: [], files: {} };
  const audit = await createStartupAudit();
  assert.equal(audit.build, original.build, 'Startup audit build differs from selected original');
  const bytes = Buffer.from(`${JSON.stringify(audit, null, 2)}\n`);
  const evidence = reference(original, bytes, audit);
  fs.writeFileSync(path.join(directory, artifact), bytes, { flag: 'wx' });
  return { evidence: [evidence],
    files: { [artifact]: { bytes: evidence.bytes, sha256: evidence.sha256 } } };
}

export async function verifyIntegrationEvidence(original, directory, evidence) {
  const files = integrationEvidenceFiles(original.build);
  assert(Array.isArray(evidence) && evidence.length === files.length,
    'Missing or duplicate project integration evidence');
  if (!files.length) return;
  const record = evidence[0];
  assert.equal(record?.path, artifact, 'Unexpected project integration evidence path');
  const base = fs.realpathSync(directory), full = path.join(base, artifact);
  const resolved = fs.realpathSync(full);
  assert(resolved.startsWith(`${base}${path.sep}`),
    'Project integration evidence symlink escapes inventory output');
  assert(fs.statSync(full).isFile(), 'Project integration evidence must be a file');
  const bytes = fs.readFileSync(full);
  const audit = JSON.parse(bytes);
  assert.deepEqual(record, reference(original, bytes, audit),
    'Changed project integration evidence identity, build, scope or original key');
  await verifyStartupAudit(audit);
}
