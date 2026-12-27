import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { createHash } from 'node:crypto';
import { fileURLToPath } from 'node:url';
import { CATEGORIES, GENERATOR_FILES, STRUCTURAL_FIELDS, ROOT, hostChain, loadOriginal,
  obligations, parseOptions } from './inventory.mjs';
import { sha256 } from './wasm-inventory.mjs';
import { integrationEvidenceFiles, verifyIntegrationEvidence } from './integration-evidence.mjs';
import { verifyCandidateAudit } from './candidate-audit.mjs';

const HELP = `Usage: client:coverage --scope <all|category|owner> --stage <inventory|release> --out <new-directory>

Options: --build <archived-build> (default 52618cae), --inventory <generated-directory>,
  --cards <behavior-cards.json>, --candidate <build-directory>,
  --candidate-audit <audit-directory>, --scope, --stage, --out, --help.
Inventory stage reports unknowns. Release refuses any unresolved or unsigned item.
Candidate and candidate-audit must be supplied together; all audit artifacts are rederived.
Cards default to docs/client/recovery/inventory-cards.json when that file exists.`;
const STATES = ['listed', 'traced', 'implemented', 'compared', 'accepted', 'blocked', 'reopened'];
const TRANSITIONS = { listed: ['traced', 'blocked'], traced: ['implemented', 'blocked', 'reopened'],
  implemented: ['compared', 'blocked', 'reopened'], compared: ['accepted', 'blocked', 'reopened'],
  accepted: ['reopened'], blocked: ['listed', 'traced', 'implemented', 'compared', 'reopened'],
  reopened: ['traced', 'implemented', 'compared', 'blocked'] };
const RANK = { listed: 0, blocked: 0, reopened: 0, traced: 1, implemented: 2, compared: 3, accepted: 4 };
const SEMANTIC_DISCOVERY = Object.freeze(Object.fromEntries(CATEGORIES.map(category =>
  [category, category === 'functions'])));

function fingerprint(rows) {
  const digest = createHash('sha256');
  let count = 0;
  for (const row of rows) {
    ++count;
    digest.update(`${JSON.stringify(row)}\n`);
  }
  return { count, sha256: digest.digest('hex') };
}

function requiredText(value, label) {
  assert(typeof value === 'string' && value.trim().length > 0, `Missing ${label}`);
}

function requiredDigest(value, label) {
  assert(typeof value === 'string' && /^[a-f0-9]{64}$/.test(value), `Invalid ${label} SHA-256`);
}

function requiredCount(value, label, minimum = 0) {
  assert(Number.isSafeInteger(value) && value >= minimum, `Invalid ${label} count`);
}

function verifyFile(reference, label) {
  assert(reference && typeof reference === 'object' && !Array.isArray(reference), `Missing ${label} reference`);
  requiredText(reference.path, `${label}.path`);
  assert(!path.isAbsolute(reference.path) && !reference.path.includes('\\')
    && reference.path === path.posix.normalize(reference.path)
    && reference.path.split('/').every(part => part !== '' && part !== '.' && part !== '..'),
    `Invalid ${label} path`);
  assert(!['goals', 'server'].includes(reference.path.split('/')[0]),
    `${label} cannot depend on plans or server implementation`);
  const full = path.join(ROOT, reference.path);
  const resolved = path.relative(ROOT, fs.realpathSync(full));
  assert(!resolved.startsWith(`..${path.sep}`) && !path.isAbsolute(resolved), `${label} symlink escapes workspace`);
  assert(!['goals', 'server'].includes(resolved.split(path.sep)[0]),
    `${label} symlink depends on plans or server implementation`);
  assert(fs.statSync(full).isFile(), `Missing ${label}: ${reference.path}`);
  requiredDigest(reference.sha256, `${label}.sha256`);
  return { ...reference, resolvedPath: resolved.split(path.sep).join('/'),
    actualSha256: sha256(fs.readFileSync(full)) };
}

function verifyCandidateFile(reference, label, originalDigests) {
  const actual = verifyFile(reference, label);
  assert(![actual.path, actual.resolvedPath].some(relative => relative.split('/')[0] === 'reference'),
    'Original artifacts cannot be candidate implementations');
  assert(!originalDigests.has(actual.actualSha256), 'Copied original bytes cannot be candidate implementations');
  return actual;
}

export function behaviorEvidenceDigest(card) {
  return sha256(JSON.stringify(Object.fromEntries(['id', 'build', 'owner', 'history', 'originalSha256', 'originSha256',
    'origin', 'contract', 'effects', 'edges', 'noEdgesProof', 'reachability', 'dependencies',
    'implementation', 'witnesses'].map(key => [key, card[key]]))));
}

function verifyAttestation(reference, label, schema, card, required) {
  const actual = verifyFile(reference, label);
  if (actual.sha256 !== actual.actualSha256) return { invalidation: `${label}-changed` };
  const document = JSON.parse(fs.readFileSync(path.join(ROOT, actual.path)));
  assert.equal(document.schema, schema, `Invalid ${label} schema`);
  assert.equal(document.build, card.build, `${label} build mismatch`);
  assert.equal(document.originalSha256, card.originalSha256, `${label} original mismatch`);
  assert(Array.isArray(document.originalIds) && document.originalIds.every(id => typeof id === 'string')
    && new Set(document.originalIds).size === document.originalIds.length
    && document.originalIds.includes(card.id), `${label} does not cover this original key`);
  assert.equal(document.subjectSha256, behaviorEvidenceDigest(card), `${label} evidence binding mismatch`);
  for (const field of required) {
    assert.equal(document.attestations?.[field], true, `${label} does not attest ${field}`);
  }
  return { document };
}

function verifyComparisonWitness(witness, card, reportFile, originalDigests) {
  const report = JSON.parse(fs.readFileSync(path.join(ROOT, reportFile.path)));
  assert.equal(report.schema, 'florr.client-comparison/1', 'Witness must reference an O/R comparison report');
  assert.equal(report.kind, 'original-candidate', 'Original-only results cannot establish comparison');
  assert.equal(report.caseId, witness.caseId, 'Witness case identity mismatch');
  assert.equal(report.baselineIdentity?.build, card.build, 'Witness build mismatch');
  assert.equal(report.baselineIdentity?.originalSha256, card.originalSha256, 'Witness original mismatch');
  assert.equal(report.baselineIdentity?.environmentSha256, witness.environmentHash, 'Witness environment mismatch');
  assert.equal(report.passed, true, 'Witness comparison failed');
  for (const field of ['expectedCount', 'observedCount', 'comparedCount', 'mismatches', 'missing', 'unexpected']) {
    requiredCount(report[field], `report.${field}`);
  }
  assert(report.comparedCount > 0 && report.expectedCount === report.observedCount
    && report.expectedCount === report.comparedCount, 'Incomplete/empty witness comparison');
  assert.equal(witness.comparisons, report.comparedCount, 'Witness comparison count mismatch');
  assert.equal(report.mismatches + report.missing + report.unexpected, 0, 'Witness contains differences');
  assert.equal(report.firstDifference, null, 'Witness has an unresolved first difference');
  assert.equal(report.candidateIdentity?.build, card.build, 'Missing candidate identity');
  requiredDigest(report.candidateIdentity.candidateSha256, 'candidate identity');
  assert(!originalDigests.has(report.candidateIdentity.candidateSha256),
    'Original bytes cannot be candidate identity');
  assert(['diagnostic', 'release'].includes(report.candidateIdentity.configuration),
    'Witness lacks candidate build configuration');
  const executionFile = verifyFile(witness.execution, 'witness.execution');
  if (executionFile.sha256 !== executionFile.actualSha256) {
    return { invalidation: `execution-changed:${executionFile.path}` };
  }
  const execution = JSON.parse(fs.readFileSync(path.join(ROOT, executionFile.path)));
  assert.equal(execution.schema, 'florr.client-execution/1', 'Invalid candidate execution schema');
  assert.equal(execution.role, 'candidate', 'Candidate execution role mismatch');
  assert.equal(execution.build, card.build, 'Candidate execution build mismatch');
  assert.deepEqual(execution.identity, report.candidateIdentity, 'Candidate execution identity mismatch');
  assert(Array.isArray(execution.observations), 'Candidate observations must be an array');
  assert.equal(execution.observations.length, report.comparedCount, 'Candidate observation gap');
  assert(execution.observations.some(row => row.obligation === card.id),
    'Witness does not observe this original obligation');
  return { configuration: report.candidateIdentity.configuration };
}

export function validateCards(cards, rowsById, { build, originalSha256, originalJsSha256 }) {
  assert(Array.isArray(cards), 'Behavior cards must be an array');
  const originalDigests = new Set([originalSha256, originalJsSha256].filter(Boolean));
  const indexed = new Map(), stale = new Map();
  for (const card of cards) {
    assert(card && typeof card === 'object', 'Malformed behavior card');
    requiredText(card.id, 'card.id');
    assert(!indexed.has(card.id), `Duplicate behavior key ${card.id}`);
    assert(rowsById.has(card.id), `Unknown original obligation ${card.id}`);
    assert(rowsById.get(card.id).kind !== 'discovery-gap' || card.status === 'listed'
      || card.status === 'blocked' || card.status === 'reopened',
    'Discovery gaps cannot be promoted to recovered behavior');
    assert.equal(card.build, build, `Wrong card build: ${card.id}`);
    assert(STATES.includes(card.status), `Unsupported semantic state ${card.status}`);
    assert(['unknown', 'natural', 'internal', 'unreachable'].includes(card.reachability),
      `Unsupported reachability: ${card.id}`);
    requiredText(card.owner, 'card.owner');
    assert(Array.isArray(card.gaps), `Missing gaps: ${card.id}`);
    assert(Array.isArray(card.dependencies), `Missing dependencies: ${card.id}`);
    if (card.previousStatus !== undefined) {
      assert(STATES.includes(card.previousStatus), `Unsupported previous semantic state ${card.previousStatus}`);
    }
    if (card.previousStatus !== undefined && card.previousStatus !== card.status) {
      assert(TRANSITIONS[card.previousStatus]?.includes(card.status),
        `Invalid state transition ${card.previousStatus} -> ${card.status}`);
    }
    if (RANK[card.status] >= 1) {
      assert(Array.isArray(card.history) && card.history.length > 0, `Missing state history: ${card.id}`);
    }
    if (card.history !== undefined) {
      assert(Array.isArray(card.history), `Invalid state history: ${card.id}`);
      let state = 'listed';
      for (const step of card.history) {
        assert(step && typeof step === 'object' && !Array.isArray(step), `Malformed state history: ${card.id}`);
        assert.equal(step.from, state, `Broken state history: ${card.id}`);
        assert(TRANSITIONS[state]?.includes(step.to), `Invalid history transition: ${card.id}`);
        requiredText(step.evidence, 'history evidence');
        state = step.to;
      }
      assert.equal(state, card.status, `History does not reach current state: ${card.id}`);
      if (card.previousStatus !== undefined && card.history.length > 0) {
        assert.equal(card.previousStatus, card.history.at(-1).from, `Previous state does not match history: ${card.id}`);
      }
    }
    const changes = [];
    if (card.originalSha256 !== originalSha256) changes.push('original-module-changed');
    if (card.originSha256 !== (rowsById.get(card.id).originSha256 ?? originalSha256)) {
      changes.push('original-obligation-changed');
    }
    if (RANK[card.status] >= 1) {
      assert(card.contract && typeof card.contract === 'object'
        && Object.keys(card.contract).length > 0, `Missing contract: ${card.id}`);
      assert(Array.isArray(card.effects) && card.effects.length > 0, `Missing effects/no-effects proof: ${card.id}`);
      assert(Array.isArray(card.edges), `Missing producer/consumer edges: ${card.id}`);
      assert(card.edges.length > 0 || card.noEdgesProof, `Missing consumer/no-consumer proof: ${card.id}`);
      assert(Array.isArray(card.origin) && card.origin.length > 0, `Missing origin: ${card.id}`);
      for (const origin of card.origin) {
        assert(origin.fact === 'static' || origin.fact === 'observed', 'Inferred origin cannot establish a contract');
        requiredText(origin.evidence, 'origin evidence');
      }
    }
    if (RANK[card.status] >= 2) {
      assert(Array.isArray(card.implementation) && card.implementation.length > 0,
        `Missing implementation: ${card.id}`);
    }
    for (const source of card.implementation ?? []) {
      requiredText(source.symbol, 'implementation.symbol');
      const actual = verifyCandidateFile(source, 'implementation', originalDigests);
      if (actual.sha256 !== actual.actualSha256) changes.push(`source-changed:${source.path}`);
    }
    if (RANK[card.status] >= 3) {
      assert(Array.isArray(card.witnesses) && card.witnesses.length > 0, `Missing witnesses: ${card.id}`);
    }
    const witnessedConfigurations = new Set();
    for (const witness of card.witnesses ?? []) {
      requiredText(witness.caseId, 'witness.caseId');
      requiredText(witness.command, 'witness.command');
      requiredText(witness.environmentHash, 'witness.environmentHash');
      requiredCount(witness.assertions, 'witness.assertions', 1);
      requiredCount(witness.comparisons, 'witness.comparisons', 1);
      assert(witness.passed === true,
        `Witness has no successful assertions: ${card.id}`);
      for (const field of ['positive', 'negative', 'boundaries']) {
        if (witness[field] !== undefined) assert.equal(typeof witness[field], 'boolean', `Invalid witness.${field}`);
      }
      let reportFile;
      for (const field of ['test', 'report']) {
        const actual = verifyFile(witness[field], `witness.${field}`);
        if (actual.sha256 !== actual.actualSha256) changes.push(`${field}-changed:${actual.path}`);
        if (field === 'report') reportFile = actual;
      }
      if (RANK[card.status] >= 3 && reportFile.sha256 === reportFile.actualSha256) {
        const comparison = verifyComparisonWitness(witness, card, reportFile, originalDigests);
        if (comparison.invalidation) changes.push(comparison.invalidation);
        else witnessedConfigurations.add(comparison.configuration);
      }
    }
    if (card.status === 'accepted') {
      requiredText(card.reviewer, 'card.reviewer');
      assert.notEqual(card.reviewer, card.owner, 'Implementer cannot self-sign acceptance');
      assert.equal(card.gaps.length, 0, `Accepted card has unresolved gaps: ${card.id}`);
      assert.notEqual(card.reachability, 'unknown', 'Unknown reachability cannot be signed');
      assert(card.witnesses.some(witness => witness.positive === true && witness.negative === true
        && witness.boundaries === true),
        `Accepted card lacks positive/negative/boundary evidence: ${card.id}`);
      if (changes.length === 0) {
        assert(witnessedConfigurations.has('diagnostic') && witnessedConfigurations.has('release'),
          'Acceptance requires diagnostic and release comparison evidence');
      }
      if (card.reachability === 'natural') {
        assert(card.witnesses.some(witness => witness.mode === 'controlled-full-client'),
          'Naturally reachable behavior requires a full-client witness');
      }
      if (card.reachability === 'unreachable') {
        const proof = verifyAttestation(card.unreachableProof, 'unreachable-proof',
          'world.client-unreachable-proof/1', card, ['allEntrypoints', 'allDispatchTargets',
            'allHostMutations', 'blockEquivalence', 'counterexampleSearch']);
        if (proof.invalidation) changes.push(proof.invalidation);
      }
      const review = verifyAttestation(card.review, 'review', 'world.client-independent-review/1',
        card, ['contractComplete', 'allBranches', 'allConsumers', 'allEffects', 'sourceReviewed', 'evidenceReviewed']);
      if (review.invalidation) changes.push(review.invalidation);
      else {
        assert.equal(review.document.reviewer, card.reviewer, 'Independent review signer mismatch');
        assert.deepEqual(review.document.unreachableProof ?? null, card.unreachableProof ?? null,
          'Independent review unreachable proof binding mismatch');
      }
    }
    indexed.set(card.id, card);
    if (changes.length) stale.set(card.id, changes);
  }
  for (const card of cards) {
    for (const dependency of card.dependencies) {
      assert(rowsById.has(dependency), `Missing dependency ${dependency}`);
    }
    for (const edge of card.edges ?? []) {
      requiredText(edge.target, 'edge.target');
      assert(rowsById.has(edge.target), `Dangling behavior edge ${edge.target}`);
      requiredText(edge.guard, 'edge.guard');
      assert(typeof edge.dynamicVerified === 'boolean', 'Edge must state dynamic verification');
    }
  }
  let changed = true;
  while (changed) {
    changed = false;
    for (const card of cards) {
      if (stale.has(card.id)) continue;
      const invalid = card.dependencies.find(id => stale.has(id)
        || (card.status === 'accepted' && indexed.get(id)?.status !== 'accepted'));
      if (invalid) {
        stale.set(card.id, [`dependency-invalidated:${invalid}`]);
        changed = true;
      }
    }
  }
  return { cards: indexed, invalidated: stale };
}

export function summarizeCoverage(original, cardsDocument = { cards: [] }, { scope = 'all' } = {}) {
  assert.equal(cardsDocument.schema ?? 'world.client-behavior-cards/1', 'world.client-behavior-cards/1',
    'Unsupported behavior card schema');
  const rowsById = new Map(), categoryRows = new Map();
  for (const category of CATEGORIES) {
    const rows = [];
    for (const row of obligations(original, category)) {
      assert(!rowsById.has(row.id), `Duplicate original key ${row.id}`);
      rowsById.set(row.id, row);
      rows.push(row);
    }
    assert(rows.length > 0, `Empty ${category} denominator`);
    categoryRows.set(category, rows);
  }
  const validated = validateCards(cardsDocument.cards, rowsById,
    { build: original.build, originalSha256: original.module.sha256, originalJsSha256: sha256(original.js) });
  const selectedCategory = CATEGORIES.includes(scope);
  assert(scope === 'all' || selectedCategory
    || [...validated.cards.values()].some(card => card.owner === scope), `Empty/unknown coverage scope ${scope}`);
  const categories = {}, unresolved = [];
  const coveredCandidate = new Set();
  for (const [category, rows] of categoryRows) {
    if (selectedCategory && category !== scope) continue;
    const counts = { total: 0, explained: 0, implemented: 0, dynamicVerified: 0,
      staticEquivalence: 0, accepted: 0, unresolved: 0, reopened: 0 };
    for (const row of rows) {
      const card = validated.cards.get(row.id);
      if (scope !== 'all' && !selectedCategory && card?.owner !== scope) continue;
      ++counts.total;
      const status = validated.invalidated.has(row.id) ? 'reopened' : card?.status ?? 'listed';
      if (RANK[status] >= 1) ++counts.explained;
      if (RANK[status] >= 2) ++counts.implemented;
      if (RANK[status] >= 3 && card?.witnesses?.some(witness => witness.passed)) {
        ++counts.dynamicVerified;
      }
      if (status === 'accepted' && card?.unreachableProof) ++counts.staticEquivalence;
      if (status === 'accepted') ++counts.accepted;
      else {
        ++counts.unresolved;
        unresolved.push({ id: row.id, category, status,
          reasons: validated.invalidated.get(row.id) ?? card?.gaps ?? ['Semantics not yet traced.'] });
      }
      if (status === 'reopened') ++counts.reopened;
      for (const source of card?.implementation ?? []) coveredCandidate.add(`${source.path}#${source.symbol}`);
    }
    categories[category] = { ...counts,
      discoveryComplete: SEMANTIC_DISCOVERY[category],
      denominatorSha256: fingerprint(rows).sha256 };
  }
  const candidateDeclarations = cardsDocument.candidateSymbols ?? [];
  assert(Array.isArray(candidateDeclarations), 'candidateSymbols must be an array');
  const candidateKeys = new Set();
  const reverseUnmapped = [];
  for (const symbol of candidateDeclarations) {
    const source = verifyCandidateFile(symbol, 'candidate-symbol',
      new Set([original.module.sha256, sha256(original.js)]));
    requiredText(symbol.symbol, 'candidate-symbol.symbol');
    const key = `${symbol.path}#${symbol.symbol}`;
    assert(!candidateKeys.has(key), `Duplicate candidate symbol ${key}`);
    candidateKeys.add(key);
    if (source.sha256 !== source.actualSha256 || !coveredCandidate.has(key)) reverseUnmapped.push(key);
  }
  return { schema: 'world.client-recovery-coverage/1', build: original.build,
    originalSha256: original.module.sha256, scope, categories, unresolved, reverseUnmapped,
    invalidated: Object.fromEntries(validated.invalidated),
    semanticDenominatorsComplete: Object.values(SEMANTIC_DISCOVERY).every(Boolean),
    candidateAudit: null, candidateReverseAuditComplete: false,
    releaseReady: false,
    gaps: ['No complete semantic denominators exist yet for control, dispatch, storage, host, wire, visual, interaction or assets.',
      'Candidate symbol declarations do not establish whole-source coverage; a verified candidate audit is required.',
      'Compiler/source provenance and original semantic mappings remain incomplete even when the structural candidate audit verifies.'] };
}

export async function buildCoverageReport(original, cardsDocument = { cards: [] }, options = {}) {
  assert(Boolean(options.candidate) === Boolean(options['candidate-audit']),
    '--candidate and --candidate-audit must be supplied together');
  const report = summarizeCoverage(original, cardsDocument, options);
  if (!options.candidate) return report;
  const candidate = path.resolve(options.candidate);
  const audit = path.resolve(options['candidate-audit']);
  const verified = await verifyCandidateAudit({ candidate, audit });
  assert.equal(verified.build, original.build, 'Candidate audit build mismatch');
  report.candidateAudit = {
    directory: path.relative(ROOT, audit),
    reportSha256: sha256(fs.readFileSync(path.join(audit, 'report.json'))),
    verification: 'all-artifacts-rederived',
    candidate: verified.candidate,
    counts: verified.counts,
    structuralAuditComplete: verified.structuralAuditComplete,
    compilerSourceMappingComplete: verified.compilerSourceMappingComplete,
    originalSemanticMappingComplete: verified.originalSemanticMappingComplete,
    manualSymbolsUsed: verified.manualSymbolsUsed,
    gaps: verified.gaps,
  };
  report.candidateReverseAuditComplete = verified.structuralAuditComplete
    && verified.compilerSourceMappingComplete && verified.originalSemanticMappingComplete
    && verified.counts.acceptedFunctions === verified.counts.functions;
  report.releaseReady = report.semanticDenominatorsComplete
    && Object.values(report.categories).every(row => row.discoveryComplete && row.unresolved === 0)
    && report.reverseUnmapped.length === 0 && report.candidateReverseAuditComplete;
  return report;
}

export async function verifyInventory(original, directory) {
  const manifest = JSON.parse(fs.readFileSync(path.join(directory, 'manifest.json')));
  assert.equal(manifest.schema, 'world.client-recovery-inventory/1', 'Unsupported inventory schema');
  assert.equal(manifest.build, original.build, 'Inventory build mismatch');
  assert.equal(manifest.originalSha256, original.module.sha256, 'Inventory original mismatch');
  assert.deepEqual(manifest.counts, original.module.counts, 'Changed inventory structural counts');
  assert(Array.isArray(manifest.generator), 'Missing generator identity');
  assert.deepEqual(manifest.generator.map(item => item.path), GENERATOR_FILES, 'Missing generator source');
  for (const source of manifest.generator) {
    const actual = verifyFile(source, 'inventory-generator');
    assert.equal(actual.sha256, actual.actualSha256, 'Inventory generator changed; regenerate denominator');
  }
  const expectedFiles = [...STRUCTURAL_FIELDS.map(field => `${field}.ndjson`), 'wasm.json',
    ...CATEGORIES.map(category => `${category}.ndjson`), 'identity.json',
    ...integrationEvidenceFiles(original.build)];
  assert.deepEqual(Object.keys(manifest.files).sort(), expectedFiles.sort(), 'Missing/extra inventory artifact');
  for (const [relative, expected] of Object.entries(manifest.files)) {
    assert(!path.isAbsolute(relative) && !relative.split('/').includes('..'), 'Invalid inventory output path');
    const bytes = fs.readFileSync(path.join(directory, relative));
    assert.equal(sha256(bytes), expected.sha256, `Changed/missing inventory output ${relative}`);
    assert.equal(bytes.length, expected.bytes, `Changed inventory length ${relative}`);
  }
  for (const field of STRUCTURAL_FIELDS) {
    const expected = fingerprint(original.module[field]);
    assert.equal(manifest.files[`${field}.ndjson`].sha256, expected.sha256,
      `Changed structural inventory ${field}`);
    assert.equal(manifest.files[`${field}.ndjson`].count, expected.count, `Changed structural count ${field}`);
  }
  const compact = Object.fromEntries(Object.entries(original.module)
    .filter(([field]) => !STRUCTURAL_FIELDS.includes(field)));
  assert.equal(manifest.files['wasm.json'].sha256, sha256(`${JSON.stringify(compact, null, 2)}\n`),
    'Changed Wasm structure, bytes or references');
  const identity = JSON.parse(fs.readFileSync(path.join(directory, 'identity.json')));
  assert.equal(identity.build, original.build, 'Changed identity build');
  assert.equal(identity.original.wasm.sha256, original.module.sha256, 'Changed identity original');
  assert.equal(identity.original.js.sha256, sha256(original.js), 'Changed identity host');
  const { evidence, ...integration } = identity.integration ?? {};
  assert.deepEqual(integration, hostChain(), 'Changed project host chain; regenerate inventory');
  await verifyIntegrationEvidence(original, directory, evidence);
  for (const category of CATEGORIES) {
    const expected = fingerprint(obligations(original, category));
    const entry = manifest.categories[category];
    assert(entry && entry.count === expected.count, `Missing/removed ${category} obligation`);
    assert.equal(entry.discoveryComplete, category === 'functions', 'Forged discovery completion');
    assert.equal(entry.structuralComplete, ['functions', 'control', 'dispatch'].includes(category),
      'Forged structural completion');
    assert.equal(entry.file, `${category}.ndjson`, 'Unexpected category file');
    const bytes = fs.readFileSync(path.join(directory, entry.file));
    assert.equal(sha256(bytes), expected.sha256,
      `Changed/duplicate/missing original obligations in ${category}`);
  }
  return manifest;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    const options = parseOptions(process.argv.slice(2),
      ['build', 'inventory', 'cards', 'candidate', 'candidate-audit', 'scope', 'stage', 'out'],
      ['scope', 'stage', 'out']);
    if (options.help) console.log(HELP);
    else {
      assert(['inventory', 'release'].includes(options.stage), 'Stage must be inventory or release');
      assert(Boolean(options.candidate) === Boolean(options['candidate-audit']),
        '--candidate and --candidate-audit must be supplied together');
      const original = loadOriginal(options.build ?? '52618cae');
      if (options.inventory) await verifyInventory(original, path.resolve(options.inventory));
      const defaultCards = path.join(ROOT, 'docs/client/recovery/inventory-cards.json');
      const cards = options.cards ? JSON.parse(fs.readFileSync(path.resolve(options.cards)))
        : fs.existsSync(defaultCards) ? JSON.parse(fs.readFileSync(defaultCards)) : { cards: [] };
      const report = await buildCoverageReport(original, cards, options);
      const output = path.resolve(options.out);
      fs.mkdirSync(path.dirname(output), { recursive: true });
      fs.mkdirSync(output, { recursive: false });
      const { unresolved, ...summary } = report;
      fs.writeFileSync(path.join(output, 'summary.json'), `${JSON.stringify(summary, null, 2)}\n`, { flag: 'wx' });
      const stream = fs.createWriteStream(path.join(output, 'unresolved.ndjson'), { flags: 'wx' });
      stream.on('error', () => {});
      for (const row of unresolved) {
        if (!stream.write(`${JSON.stringify(row)}\n`)) await new Promise(resolve => stream.once('drain', resolve));
      }
      stream.end();
      await new Promise((resolve, reject) => { stream.once('finish', resolve); stream.once('error', reject); });
      console.log(JSON.stringify(summary, null, 2));
      if (options.stage === 'release' && !report.releaseReady) process.exitCode = 1;
    }
  } catch (error) {
    console.error(`Client coverage failed: ${error.message}`);
    process.exitCode = 1;
  }
}
