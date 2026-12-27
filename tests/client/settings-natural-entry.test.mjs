import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { after, before, test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { canonical, sha256 } from '../../tools/client/recovery/fixture.mjs';
import {
  auditSettingsNaturalEntry, deriveSettingsHostContract,
  verifySettingsNaturalEntry, writeSettingsNaturalEntry,
} from '../../tools/client/recovery/settings-natural-entry.mjs';

const root = fileURLToPath(new URL('../../', import.meta.url));
const tool = 'tools/client/recovery/settings-natural-entry.mjs';
let directory, diagnostic, release;
before(async () => {
  directory = await fs.mkdtemp(path.join(os.tmpdir(), 'client-settings-natural-entry-'));
  diagnostic = process.env.CLIENT_DIAGNOSTIC_DIRECTORY ?? path.join(directory, 'diagnostic');
  release = process.env.CLIENT_RELEASE_DIRECTORY ?? path.join(directory, 'release');
  if (!process.env.CLIENT_DIAGNOSTIC_DIRECTORY) await buildCandidate({ config: 'diagnostic', out: diagnostic });
  if (!process.env.CLIENT_RELEASE_DIRECTORY) await buildCandidate({ config: 'release', out: release });
});
after(async () => { if (directory) await fs.rm(directory, { recursive: true, force: true }); });

test('the natural startup contract is derived from frozen JS and actual original exports', async () => {
  const host = await deriveSettingsHostContract();
  assert.equal(host.referenceCount, 50);
  assert.equal(host.referencedExports.length, 49);
  assert.equal(host.startup.mainExport, 'ug');
  assert.equal(host.startup.stackAllocationExport, 'Bg');
  assert.equal(host.startup.invokeMain.range.fileOffset, 34195);
  assert.equal(host.referencedExports.find(row => row.name === 'ug').references[0].owner, 'k._main');
  assert.equal(host.referencedExports.find(row => row.name === 'Bg').references[0].owner, 'k.stackAlloc');
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  wasm[wasm.length - 1] ^= 1;
  await assert.rejects(deriveSettingsHostContract({ wasm }), /original Wasm identity/);
  const js = await fs.readFile(path.join(root, 'reference/52618cae/client.js'));
  js[js.length - 1] ^= 1;
  await assert.rejects(deriveSettingsHostContract({ js }), /original JS identity/);
});

test('both candidate binaries fail closed without invoking their Settings fixtures', async () => {
  for (const candidate of [diagnostic, release]) {
    const report = await auditSettingsNaturalEntry({ candidate });
    assert.equal(report.status, 'blocked');
    assert.equal(report.scope, 'natural-entry-preflight-not-execution');
    assert.equal(report.naturalCandidateEntry, false);
    assert.equal(report.comparisonPerformed, false);
    assert.equal(report.semanticAcceptance, false);
    assert.equal(report.original, null);
    assert.deepEqual(report.candidate.matchingHostExports, ['Nf', 'Of', 'Pf', 'Qf', 'yg']);
    assert.equal(report.candidate.missingHostExports.length, 44);
    assert.deepEqual(report.candidate.mismatchedHostExports, []);
    assert.deepEqual(report.blockers.find(row =>
      row.code === 'missing-natural-startup-exports').exports, ['ug', 'Bg']);
    assert(report.blockers.some(row => row.code === 'original-natural-settings-sample-not-supplied'));
    assert(report.refusedSubstitution.availableFixtureExports.includes('settings_pointer_release'));
    assert(report.refusedSubstitution.availableFixtureExports.includes('settings_readiness'));
    assert(Object.values(report.restrictions).every(value => value === false));
    assert.equal(report.candidate.wasm.sha256,
      sha256(await fs.readFile(path.join(candidate, 'client.wasm'))));
    canonical(report);
  }
});

test('fixture-driver substitutions and forged candidate declarations are rejected', async () => {
  await assert.rejects(auditSettingsNaturalEntry({
    candidate: diagnostic, driver: 'settings-input-probe.mjs',
  }), /Unsupported option driver/);
  await assert.rejects(auditSettingsNaturalEntry({
    candidate: diagnostic, entrypoints: ['settings_page', 'settings_pointer_release'],
  }), /Unsupported option entrypoints/);
  const copy = path.join(directory, 'changed-candidate');
  await fs.mkdir(copy);
  await fs.copyFile(path.join(diagnostic, 'client.wasm'), path.join(copy, 'client.wasm'));
  const initial = JSON.parse(await fs.readFile(path.join(diagnostic, 'manifest.json')));
  for (const [label, mutate, message] of [
    ['exports', manifest => manifest.exports.push({ name: 'ug', kind: 'function' }), /exports mismatch/],
    ['imports', manifest => manifest.imports.push({ module: 'a', name: 'fake', kind: 'function' }), /imports mismatch/],
    ['maturity', manifest => { manifest.maturity = 'complete-client'; }, /maturity claim/],
    ['build', manifest => { manifest.build = '0'.repeat(40); }, /Candidate build mismatch/],
    ['wasm', manifest => { manifest.wasm.sha256 = '0'.repeat(64); }, /Wasm hash mismatch/],
    ['path', manifest => { manifest.wasm.path = '../client.wasm'; }, /Wasm path/],
    ['duplicate', manifest => manifest.inputs.push(manifest.inputs[0]), /Duplicate candidate source/],
    ['source', manifest => { manifest.inputs[0].sha256 = '0'.repeat(64); }, /source hash mismatch/],
    ['driver', manifest => { manifest.buildDriver.sha256 = '0'.repeat(64); }, /build driver drift/],
  ]) {
    const manifest = structuredClone(initial);
    mutate(manifest);
    await fs.writeFile(path.join(copy, 'manifest.json'), JSON.stringify(manifest));
    await assert.rejects(auditSettingsNaturalEntry({ candidate: copy }), message, label);
  }
});

test('preflight reports are reproducible, reverified and cannot be relabelled as a natural comparison', async () => {
  const out = path.join(directory, 'preflight');
  const { report } = await writeSettingsNaturalEntry({ candidate: diagnostic, out });
  assert.deepEqual(await verifySettingsNaturalEntry(out), report);
  const originalBytes = await fs.readFile(path.join(out, 'report.json'));
  await assert.rejects(writeSettingsNaturalEntry({ candidate: diagnostic, out }), /EEXIST/);
  assert.deepEqual(await fs.readFile(path.join(out, 'report.json')), originalBytes);
  const gate = spawnSync(process.execPath, [tool, '--verify', out, '--require-natural-entry'], {
    cwd: root, encoding: 'utf8', timeout: 60000,
  });
  assert.notEqual(gate.status, 0);
  assert.match(gate.stderr, /natural-entry comparison rejected/);
  assert.deepEqual(await fs.readFile(path.join(out, 'report.json')), originalBytes);
  const changed = JSON.parse(originalBytes);
  changed.status = 'compared';
  changed.naturalCandidateEntry = true;
  changed.comparisonPerformed = true;
  changed.semanticAcceptance = true;
  await fs.writeFile(path.join(out, 'report.json'), JSON.stringify(changed));
  await assert.rejects(verifySettingsNaturalEntry(out), /preflight drift/);
  const unknown = spawnSync(process.execPath, [
    tool, '--candidate', diagnostic, '--out', path.join(directory, 'unknown'),
    '--fixture', 'settings-input-probe.mjs',
  ], { cwd: root, encoding: 'utf8' });
  assert.notEqual(unknown.status, 0);
  await assert.rejects(fs.access(path.join(directory, 'unknown')));
});

test('a supplied natural original Settings sample is revalidated without accepting the candidate', {
  skip: !process.env.CLIENT_SETTINGS_ORIGINAL_SAMPLE &&
    'Set CLIENT_SETTINGS_ORIGINAL_SAMPLE to a retained natural Settings browser run.',
}, async () => {
  const sample = process.env.CLIENT_SETTINGS_ORIGINAL_SAMPLE;
  const out = path.join(directory, 'with-original');
  const { report } = await writeSettingsNaturalEntry({ candidate: release, sample, out });
  assert.equal(report.original.chain.changes.length, 6);
  assert.equal(report.original.chain.trustedActions, 36);
  assert.equal(report.original.captures.length, 11);
  assert.equal(report.status, 'blocked');
  assert.equal(report.naturalCandidateEntry, false);
  assert(!report.blockers.some(row => row.code === 'original-natural-settings-sample-not-supplied'));
  assert.deepEqual(await verifySettingsNaturalEntry(out), report);
  const copy = path.join(directory, 'changed-original');
  await fs.cp(sample, copy, { recursive: true });
  const originalReport = JSON.parse(await fs.readFile(path.join(copy, 'report.json')));
  originalReport.driverSha256 = '0'.repeat(64);
  await fs.writeFile(path.join(copy, 'report.json'), JSON.stringify(originalReport));
  await assert.rejects(auditSettingsNaturalEntry({ candidate: release, sample: copy }),
    /Original browser driver drift/);
});
