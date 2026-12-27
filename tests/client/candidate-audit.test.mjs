import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { after, before, test } from 'node:test';
import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { parseWasm } from '../../tools/client/recovery/wasm-inventory.mjs';
import { auditCandidate, parseFunctionNames, parseObjectSymbols,
  verifyCandidateAudit, writeCandidateAudit } from '../../tools/client/recovery/candidate-audit.mjs';
import { buildCoverageReport, summarizeCoverage } from '../../tools/client/recovery/coverage.mjs';

let directory, diagnostic, release;
before(async () => {
  directory = await fs.mkdtemp(path.join(os.tmpdir(), 'client-candidate-audit-'));
  diagnostic = process.env.CLIENT_DIAGNOSTIC_DIRECTORY ?? path.join(directory, 'diagnostic');
  release = process.env.CLIENT_RELEASE_DIRECTORY ?? path.join(directory, 'release');
  if (!process.env.CLIENT_DIAGNOSTIC_DIRECTORY) await buildCandidate({ config: 'diagnostic', out: diagnostic });
  if (!process.env.CLIENT_RELEASE_DIRECTORY) await buildCandidate({ config: 'release', out: release });
});
after(async () => { if (directory) await fs.rm(directory, { recursive: true, force: true }); });

test('compiler POSIX symbols preserve full demangled names and reject malformed rows', () => {
  assert.deepEqual(parseObjectSymbols([
    '.debug_line d 0 0',
    'florr::sample(unsigned int, double) T a 1b',
    'T std::cast<int, long>(T0 const&) W 1 20',
    'local helper t 2 3',
  ].join('\n')), [
    { name: 'florr::sample(unsigned int, double)', binding: 'T', address: 10, bytes: 27 },
    { name: 'T std::cast<int, long>(T0 const&)', binding: 'W', address: 1, bytes: 32 },
    { name: 'local helper', binding: 't', address: 2, bytes: 3 },
  ]);
  assert.throws(() => parseObjectSymbols('invented T 0 nope'), /Malformed/);
  assert.throws(() => parseObjectSymbols('.debug_line d 0 0'), /no defined code/);
});

function withNameSection(payload) {
  const name = Buffer.from('name');
  const content = Buffer.from([name.length, ...name, ...payload]);
  const module = Buffer.from([0, 97, 115, 109, 1, 0, 0, 0,
    1, 4, 1, 0x60, 0, 0, 3, 2, 1, 0, 10, 4, 1, 2, 0, 0x0b,
    0, content.length, ...content]);
  return new WebAssembly.Module(module);
}

test('function-name decoding rejects duplicate indices, subsections, truncation and invalid UTF-8', () => {
  assert.deepEqual([...parseFunctionNames(withNameSection([1, 5, 1, 0, 2, 97, 98]), 1)], [[0, 'ab']]);
  assert.throws(() => parseFunctionNames(withNameSection([1, 7, 2, 0, 1, 97, 0, 1, 98]), 1), /duplicate function/);
  assert.throws(() => parseFunctionNames(withNameSection([1, 4, 1, 1, 1, 97]), 1), /function name index/);
  assert.throws(() => parseFunctionNames(withNameSection([1, 6, 1, 0, 1, 97]), 1), /Truncated/);
  assert.throws(() => parseFunctionNames(withNameSection([1, 4, 1, 0, 1, 255]), 1), /encoded data/);
  assert.throws(() => parseFunctionNames(withNameSection([1, 1, 0, 1, 1, 0]), 1), /Duplicate name subsection/);
});

test('both actual binaries supply the structural denominator independently of manual symbols', async () => {
  for (const candidate of [diagnostic, release]) {
    const artifacts = await auditCandidate({ candidate });
    const report = artifacts['report.json'], functions = artifacts['functions.json'];
    const inventory = parseWasm(await fs.readFile(path.join(candidate, 'client.wasm')));
    assert.equal(report.counts.functions, inventory.functions.length);
    assert.equal(report.counts.branches, inventory.branches.length);
    assert.equal(report.counts.basicBlocks, inventory.blocks.length);
    assert.equal(report.counts.selections, inventory.selections.length);
    assert.equal(report.compilerEvidence.translationUnits, report.candidate.inputs.filter(row => row.path.endsWith('.cpp')).length);
    assert(report.compilerEvidence.definedCodeSymbols > 0);
    assert(report.counts.functionsWithObjectNameCandidates > 0);
    assert.equal(report.counts.functionsWithoutObjectNameCandidates + report.counts.functionsWithObjectNameCandidates,
      functions.length);
    assert.equal(report.manualSymbolsUsed, false);
    assert.equal(report.structuralAuditComplete, true);
    assert.equal(report.compilerSourceMappingComplete, false);
    assert.equal(report.originalSemanticMappingComplete, false);
    assert.equal(report.counts.acceptedFunctions, 0);
    assert.equal(report.counts.semanticallyMappedFunctions, 0);
    assert(functions.every(row => row.originalSemanticMapping === 'unmapped' && row.originalOrigins.length === 0));
    if (candidate === release) assert.equal(report.counts.namedFunctions, 0);
    else assert.equal(report.counts.namedFunctions, functions.length);
    assert(artifacts['objects.json'].some(row => row.source === 'client/ui/settings.cpp' &&
      row.symbols.some(symbol => symbol.name.includes('advance_alpha'))));
  }
});

test('reports are reproducible and all semantic completeness and row tampering is rejected', async () => {
  const out = path.join(directory, 'audit');
  const first = await writeCandidateAudit({ candidate: diagnostic, out });
  assert.deepEqual(await verifyCandidateAudit({ candidate: diagnostic, audit: out }), first);
  const original = await fs.readFile(path.join(out, 'report.json'));
  await assert.rejects(writeCandidateAudit({ candidate: diagnostic, out }), /EEXIST/);
  for (const mutate of [
    report => { report.counts.acceptedFunctions = report.counts.functions; },
    report => { report.originalSemanticMappingComplete = true; },
    report => { report.compilerSourceMappingComplete = true; },
    report => { report.counts.branches = 0; },
  ]) {
    const changed = JSON.parse(original);
    mutate(changed);
    await fs.writeFile(path.join(out, 'report.json'), JSON.stringify(changed));
    await assert.rejects(verifyCandidateAudit({ candidate: diagnostic, audit: out }), /audit drift/);
  }
  await fs.writeFile(path.join(out, 'report.json'), original);
  const functions = JSON.parse(await fs.readFile(path.join(out, 'functions.json')));
  functions.pop();
  await fs.writeFile(path.join(out, 'functions.json'), JSON.stringify(functions));
  await assert.rejects(verifyCandidateAudit({ candidate: diagnostic, audit: out }), /functions.json/);
});

test('candidate and compile-database identity mutations fail before generating an audit', async () => {
  const copy = path.join(directory, 'copy');
  await fs.mkdir(copy);
  await fs.copyFile(path.join(release, 'client.wasm'), path.join(copy, 'client.wasm'));
  const manifest = JSON.parse(await fs.readFile(path.join(release, 'manifest.json')));
  for (const [label, mutate, message] of [
    ['wasm', row => { row.wasm.sha256 = '0'.repeat(64); }, /Wasm hash/],
    ['exports', row => row.exports.pop(), /export drift/],
    ['source', row => row.inputs.pop(), /source input drift/],
    ['driver', row => { row.buildDriver.sha256 = '0'.repeat(64); }, /Build driver/],
    ['dependency', row => { row.dependencies[0].sha256 = '0'.repeat(64); }, /dependency hash/],
  ]) {
    const changed = structuredClone(manifest);
    mutate(changed);
    await fs.writeFile(path.join(copy, 'manifest.json'), JSON.stringify(changed));
    await assert.rejects(auditCandidate({ candidate: copy }), message, label);
  }
  await fs.writeFile(path.join(copy, 'manifest.json'), JSON.stringify(manifest));
  await fs.mkdir(path.join(copy, 'cmake'));
  await fs.writeFile(path.join(copy, 'cmake/compile_commands.json'), '[]');
  await assert.rejects(auditCandidate({ candidate: copy }), /Empty compiler database/);
  await fs.writeFile(path.join(copy, 'cmake/compile_commands.json'), JSON.stringify([{
    directory: path.join(copy, 'cmake'), file: '/invented.cpp', output: 'invented.o',
  }]));
  await assert.rejects(auditCandidate({ candidate: copy }), /source set differs/);
});

test('coverage rederives both candidate denominators without promoting source names or semantics', async () => {
  const bytes = Buffer.from([0, 97, 115, 109, 1, 0, 0, 0,
    1, 4, 1, 0x60, 0, 0, 3, 2, 1, 0,
    4, 4, 1, 0x70, 0, 1,
    7, 7, 1, 3, 114, 117, 110, 0, 0, 10, 4, 1, 2, 0, 0x0b]);
  for (const candidate of [diagnostic, release]) {
    const audit = path.join(directory, `coverage-${path.basename(candidate)}`);
    const expected = await writeCandidateAudit({ candidate, out: audit });
    const original = { build: expected.build, module: parseWasm(bytes, { build: expected.build }),
      js: Buffer.from('void 0;'), assets: [] };
    const declared = { cards: [], candidateSymbols: [] };
    const without = summarizeCoverage(original, declared);
    assert.equal(without.candidateAudit, null);
    assert.equal(without.candidateReverseAuditComplete, false);
    assert.equal(without.releaseReady, false);
    await assert.rejects(buildCoverageReport(original, declared, { candidate }), /supplied together/);
    await assert.rejects(buildCoverageReport(original, declared, { 'candidate-audit': audit }),
      /supplied together/);
    const options = { candidate, 'candidate-audit': audit };
    const report = await buildCoverageReport(original, declared, options);
    assert.equal(report.candidateAudit.verification, 'all-artifacts-rederived');
    assert.deepEqual(report.candidateAudit.counts, expected.counts);
    assert.equal(report.candidateAudit.candidate.wasm.sha256, expected.candidate.wasm.sha256);
    assert.equal(report.candidateAudit.structuralAuditComplete, true);
    assert.equal(report.candidateAudit.compilerSourceMappingComplete, false);
    assert.equal(report.candidateAudit.originalSemanticMappingComplete, false);
    assert.equal(report.candidateAudit.manualSymbolsUsed, false);
    assert.equal(report.candidateReverseAuditComplete, false);
    assert.equal(report.releaseReady, false);
    assert.deepEqual(report.categories, without.categories);
    assert.deepEqual(report.reverseUnmapped, []);
    await assert.rejects(buildCoverageReport({ ...original, build: '0'.repeat(40) }, declared, options),
      /Candidate audit build mismatch/);
    const file = path.join(audit, 'functions.json');
    const functions = JSON.parse(await fs.readFile(file));
    await fs.writeFile(file, JSON.stringify(functions.slice(1)));
    await assert.rejects(buildCoverageReport(original, declared, options), /functions.json/);
  }
});
