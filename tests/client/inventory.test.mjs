import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { execFileSync, spawnSync } from 'node:child_process';
import { Reader, parseWasm, sha256 } from '../../tools/client/recovery/wasm-inventory.mjs';
import { ROOT, CATEGORIES, GENERATOR_FILES, STRUCTURAL_FIELDS, hostChain, loadOriginal,
  obligations, parseOptions } from '../../tools/client/recovery/inventory.mjs';
import { behaviorEvidenceDigest, validateCards, summarizeCoverage,
  verifyInventory } from '../../tools/client/recovery/coverage.mjs';

const build = '0123456789abcdef0123456789abcdef01234567';
const leb = value => {
  const result = [];
  do { result.push((value & 127) | (value > 127 ? 128 : 0)); value >>>= 7; } while (value);
  return result;
};
const string = text => [...leb(Buffer.byteLength(text)), ...Buffer.from(text)];
const vector = rows => [...leb(rows.length), ...rows.flat()];
const section = (id, bytes) => [id, ...leb(bytes.length), ...bytes];
const body = instructions => { const bytes = [0, ...instructions]; return [...leb(bytes.length), ...bytes]; };
function fixture() {
  const functions = [
    body([0x41, 1, 0x04, 0x40, 0x10, 0, 0x05, 0x01, 0x0b,
      0x41, 0, 0x11, 0, 0,
      0x02, 0x40, 0x03, 0x40, 0x41, 0, 0x0d, 0, 0x0c, 1, 0x0b, 0x0b,
      0x02, 0x40, 0x41, 0, 0x0e, 2, 0, 0, 0, 0x0b,
      0x41, 1, 0x41, 2, 0x41, 0, 0x1b, 0x1a, 0x0b]),
    body([0x00, 0x0b]),
  ];
  return Buffer.from([0, 97, 115, 109, 1, 0, 0, 0,
    ...section(1, vector([[0x60, 0, 0]])),
    ...section(2, vector([[...string('env'), ...string('host'), 0, 0]])),
    ...section(3, vector([[0], [0]])),
    ...section(4, vector([[0x70, 0, 3]])),
    ...section(5, vector([[1, 1, 1]])),
    ...section(6, vector([[0x7f, 1, 0x41, 0, 0x0b]])),
    ...section(7, vector([[...string('run'), 0, 1], [...string('memory'), 2, 0],
      [...string('table'), 1, 0]])),
    ...section(9, vector([[0, 0x41, 1, 0x0b, 2, 1, 2]])),
    ...section(10, vector(functions)),
    ...section(11, vector([[0, 0x41, 4, 0x0b, 4, 97, 98, 99, 100]])),
  ]);
}

function fixtureInventory(directory) {
  const original = { build, module: parseWasm(fixture(), { build }), js: Buffer.from('void 0;'), assets: [] };
  const manifest = { schema: 'world.client-recovery-inventory/1', build,
    originalSha256: original.module.sha256, categories: {}, files: {}, counts: original.module.counts,
    generator: GENERATOR_FILES.map(relative => ({ path: relative,
      sha256: sha256(fs.readFileSync(path.join(ROOT, relative))) })) };
  const write = (name, bytes, extra = {}) => {
    fs.writeFileSync(path.join(directory, name), bytes);
    manifest.files[name] = { bytes: Buffer.byteLength(bytes), sha256: sha256(bytes), ...extra };
  };
  const lines = items => [...items].map(item => `${JSON.stringify(item)}\n`).join('');
  for (const field of STRUCTURAL_FIELDS) {
    write(`${field}.ndjson`, lines(original.module[field]), { count: original.module[field].length });
  }
  const compact = Object.fromEntries(Object.entries(original.module)
    .filter(([field]) => !STRUCTURAL_FIELDS.includes(field)));
  write('wasm.json', `${JSON.stringify(compact, null, 2)}\n`);
  for (const category of CATEGORIES) {
    const rows = [...obligations(original, category)];
    write(`${category}.ndjson`, lines(rows), { count: rows.length });
    manifest.categories[category] = { file: `${category}.ndjson`, count: rows.length,
      structuralComplete: ['functions', 'control', 'dispatch'].includes(category),
      discoveryComplete: category === 'functions' };
  }
  write('identity.json', JSON.stringify({ build, integration: { ...hostChain(), evidence: [] }, original: {
    wasm: { sha256: original.module.sha256 }, js: { sha256: sha256(original.js) } } }));
  const save = () => fs.writeFileSync(path.join(directory, 'manifest.json'), JSON.stringify(manifest));
  save();
  return { original, manifest, write, save };
}

test('binary decoder enumerates calls, complete instruction spans, control edges and null slots', () => {
  const bytes = fixture(), parsed = parseWasm(bytes, { build });
  assert.equal(parsed.counts.importedFunctions, 1);
  assert.equal(parsed.counts.internalFunctions, 2);
  assert.equal(parsed.counts.indirectCalls, 1);
  assert.equal(parsed.counts.tableSlots, 3);
  assert.equal(parsed.counts.initializedTableEntries, 2);
  assert.equal(parsed.tableSlots[0].function, null);
  assert.deepEqual(parsed.functions[1].callees, [0]);
  assert.deepEqual(parsed.functions[0].callers, [1]);
  assert.equal(parsed.functions[1].exports[0], 'run');
  assert.equal(parsed.data[0].memoryOffset, 4);
  assert.equal(parsed.data[0].sha256, sha256(Buffer.from('abcd')));
  assert.equal(parsed.branches.filter(row => row.kind === 'if-true').length, 1);
  assert.equal(parsed.branches.filter(row => row.kind === 'if-false').length, 1);
  assert.equal(parsed.branches.filter(row => row.kind === 'case').length, 2);
  assert.equal(parsed.branches.filter(row => row.kind === 'default').length, 1);
  assert.equal(parsed.branches.filter(row => row.kind === 'trap').length, 1);
  assert.equal(parsed.selections.length, 1);
  for (const fn of parsed.instructions) {
    const body = parsed.functions[fn.function];
    let cursor = body.instructionOffset - body.fileOffset;
    for (const [offset, length] of fn.items) {
      assert.equal(offset, cursor);
      cursor += length;
      const owners = parsed.blocks.filter(block => block.function === fn.function
        && offset >= block.functionOffset && offset < block.functionOffset + block.bytes);
      assert.equal(owners.length, 1, 'Every instruction belongs to exactly one block');
    }
    assert.equal(cursor, body.bytes);
  }
});

test('binary decoder fails closed on truncated, invalid and unsupported artifacts', () => {
  const bytes = fixture();
  assert.throws(() => parseWasm(bytes.subarray(0, -1)), /rejected|Truncated/);
  assert.throws(() => parseWasm(Buffer.alloc(8)), /WebAssembly v1/);
  assert.throws(() => new Reader(Buffer.from([0x80])).unsigned(), /Unexpected end/);
  assert.throws(() => new Reader(Buffer.from([0xff, 0xff, 0xff, 0xff, 0x1f])).unsigned(), /overflow/);
});

test('nine structural categories have independent keys and explicit discovery gaps', () => {
  const original = { build, module: parseWasm(fixture(), { build }), js: Buffer.from('void 0;'), assets: [] };
  const keys = new Set();
  for (const category of CATEGORIES) {
    const rows = [...obligations(original, category)];
    assert(rows.length > 0);
    for (const row of rows) {
      assert(!keys.has(row.id), `Duplicate ${row.id}`);
      keys.add(row.id);
      assert.equal(row.status, 'listed');
      assert.equal(row.reachability, 'unknown');
    }
  }
  const report = summarizeCoverage(original);
  assert.equal(report.releaseReady, false);
  assert.equal(report.categories.wire.discoveryComplete, false);
  assert.equal(report.categories.functions.accepted, 0);
});

test('coverage rejects duplicate keys, false applicability, missing references and bad transitions', () => {
  const id = `${build}/func/1`, originalSha256 = sha256(fixture());
  const rows = new Map([[id, { id, originSha256: originalSha256 }]]);
  const card = { id, build, status: 'listed', reachability: 'unknown', owner: 'fixture',
    gaps: ['not traced'], dependencies: [], originalSha256, originSha256: originalSha256 };
  const validate = cards => validateCards(cards, rows, { build, originalSha256 });
  assert.equal(validate([card]).invalidated.size, 0);
  assert.throws(() => validate([card, card]), /Duplicate/);
  assert.throws(() => validate([{ ...card, id: 'missing' }]), /Unknown original/);
  assert.throws(() => validateCards([{ ...card, status: 'traced' }],
    new Map([[id, { id, kind: 'discovery-gap' }]]), { build, originalSha256 }), /Discovery gaps/);
  assert.throws(() => validate([{ ...card, status: 'not-applicable' }]), /Unsupported semantic/);
  assert.throws(() => validate([{ ...card, status: 'accepted', previousStatus: 'listed' }]), /Invalid state transition/);
  assert.throws(() => validate([{ ...card, implementation: [
    { path: 'client/does-not-exist.cpp', sha256: 'f'.repeat(64), symbol: 'missing' },
  ] }]), /ENOENT/);
  assert.throws(() => validate([{ ...card, dependencies: ['missing'] }]), /Missing dependency/);
  assert.throws(() => validate([{ ...card, witnesses: [{ caseId: 'invalid', command: 'node test',
    environmentHash: 'fixture', assertions: 1, comparisons: 1, passed: true,
    test: { path: 'tests/client/missing.test.mjs', sha256: 'f'.repeat(64) } }] }]), /ENOENT/);
});

test('source, origin and dependency drift reopen cards transitively', () => {
  const originalSha256 = sha256(fixture());
  const ids = [1, 2].map(index => `${build}/func/${index}`);
  const rows = new Map(ids.map(id => [id, { id, originSha256: originalSha256 }]));
  const base = { build, status: 'listed', reachability: 'unknown', owner: 'fixture',
    gaps: [], originalSha256, originSha256: originalSha256 };
  const cards = [
    { ...base, id: ids[0], dependencies: [], implementation: [
      { path: 'tools/client/recovery/wasm-inventory.mjs', sha256: '0'.repeat(64), symbol: 'parseWasm' },
    ] },
    { ...base, id: ids[1], dependencies: [ids[0]] },
  ];
  const report = validateCards(cards, rows, { build, originalSha256 });
  assert.equal(report.invalidated.size, 2);
  assert.match(report.invalidated.get(ids[0])[0], /source-changed/);
  assert.match(report.invalidated.get(ids[1])[0], /dependency-invalidated/);
  const changedOrigin = validateCards([{ ...base, id: ids[0], dependencies: [],
    originSha256: 'f'.repeat(64) }], rows, { build, originalSha256 });
  assert.match(changedOrigin.invalidated.get(ids[0])[0], /original-obligation-changed/);
  const changedModule = validateCards([{ ...base, id: ids[0], dependencies: [],
    originalSha256: 'f'.repeat(64) }], rows, { build, originalSha256 });
  assert.match(changedModule.invalidated.get(ids[0])[0], /original-module-changed/);
});

test('compared cards require real nonempty O/R report identity and matching obligation observations', () => {
  const parent = path.join(ROOT, 'build/client');
  fs.mkdirSync(parent, { recursive: true });
  const directory = fs.mkdtempSync(path.join(parent, 'inventory-cards-'));
  const external = fs.mkdtempSync(path.join(os.tmpdir(), 'client-undeclared-input-'));
  try {
    const id = `${build}/func/1`, originalSha256 = sha256(fixture());
    const rows = new Map([[id, { id, originSha256: originalSha256 }]]);
    const identity = { build, configuration: 'diagnostic', candidateSha256: '1'.repeat(64),
      maturity: 'subsystem-only' };
    const report = { schema: 'florr.client-comparison/1', kind: 'original-candidate',
      caseId: 'fixture', baselineIdentity: { build, originalSha256, environmentSha256: 'environment' },
      candidateIdentity: identity, passed: true, expectedCount: 1, observedCount: 1, comparedCount: 1,
      mismatches: 0, missing: 0, unexpected: 0, firstDifference: null };
    const execution = { schema: 'florr.client-execution/1', role: 'candidate', build, identity,
      observations: [{ obligation: id }] };
    const write = (name, document) => {
      const full = path.join(directory, name), bytes = JSON.stringify(document);
      fs.writeFileSync(full, bytes);
      return { path: path.relative(ROOT, full), sha256: sha256(bytes) };
    };
    const implementation = { path: 'tools/client/recovery/wasm-inventory.mjs', symbol: 'parseWasm',
      sha256: sha256(fs.readFileSync(path.join(ROOT, 'tools/client/recovery/wasm-inventory.mjs'))) };
    const witness = { caseId: 'fixture', command: 'node fixture', environmentHash: 'environment',
      passed: true, assertions: 1, comparisons: 1, test: { path: 'tests/client/inventory.test.mjs',
        sha256: sha256(fs.readFileSync(path.join(ROOT, 'tests/client/inventory.test.mjs'))) },
      report: write('comparison.json', report), execution: write('candidate.json', execution) };
    const card = { id, build, status: 'compared', owner: 'fixture', reachability: 'internal',
      originalSha256, originSha256: originalSha256, gaps: ['fixture only'], dependencies: [],
      origin: [{ fact: 'static', evidence: 'fixture decoder' }], contract: { precondition: 'fixture' },
      effects: [{ fact: 'observed', effect: 'fixture' }], edges: [], noEdgesProof: 'fixture isolated',
      implementation: [implementation], witnesses: [witness],
      history: [{ from: 'listed', to: 'traced', evidence: 'fixture' },
        { from: 'traced', to: 'implemented', evidence: 'fixture' },
        { from: 'implemented', to: 'compared', evidence: 'fixture' }] };
    const validate = () => validateCards([card], rows, { build, originalSha256 });
    assert.equal(validate().invalidated.size, 0);
    witness.report = write('comparison.json', { ...report, kind: 'original-original' });
    assert.throws(validate, /Original-only/);
    witness.report = write('comparison.json', { ...report, comparedCount: 0 });
    assert.throws(validate, /Incomplete\/empty/);
    witness.report = write('comparison.json', report);
    witness.execution = write('candidate.json', { ...execution, observations: [{ obligation: 'wrong' }] });
    assert.throws(validate, /does not observe/);
    witness.execution = write('candidate.json', execution);
    fs.writeFileSync(path.join(directory, 'comparison.json'), '{}');
    assert.match(validate().invalidated.get(id)[0], /report-changed/);
    witness.report = write('comparison.json', report);
    fs.writeFileSync(path.join(directory, 'candidate.json'), '{}');
    assert.match(validate().invalidated.get(id)[0], /execution-changed/);
    witness.execution = write('candidate.json', execution);
    const rejectsCard = (change, pattern) => assert.throws(() => validateCards(
      [change(structuredClone(card))], rows, { build, originalSha256 }), pattern);
    rejectsCard(value => ({ ...value, history: undefined, previousStatus: 'implemented' }), /Missing state history/);
    rejectsCard(value => ({ ...value, history: {} }), /Missing state history|Invalid state history/);
    rejectsCard(value => {
      value.witnesses[0].assertions = '1';
      return value;
    }, /witness.assertions count/);
    rejectsCard(value => {
      value.witnesses[0].comparisons = 1.5;
      return value;
    }, /witness.comparisons count/);
    rejectsCard(value => {
      value.witnesses[0].positive = 'true';
      return value;
    }, /Invalid witness.positive/);
    for (const invalid of [
      { ...report, mismatches: -1, missing: 1 },
      { ...report, comparedCount: '1' },
      { ...report, candidateIdentity: { ...identity, candidateSha256: '' } },
      { ...report, candidateIdentity: { ...identity, candidateSha256: originalSha256 } },
    ]) {
      witness.report = write('comparison.json', invalid);
      assert.throws(validate, /count|SHA-256|Original bytes/);
    }
    witness.report = write('comparison.json', report);
    rejectsCard(value => {
      value.witnesses[0].comparisons = 2;
      return value;
    }, /comparison count mismatch/);
    rejectsCard(value => {
      value.implementation[0].path = './reference/52618cae/client.js';
      return value;
    }, /Invalid implementation path/);
    const originalLink = path.join(directory, 'original.mjs');
    fs.symlinkSync(path.join(ROOT, 'reference/52618cae/client.js'), originalLink);
    rejectsCard(value => {
      value.implementation = [{ path: path.relative(ROOT, originalLink), symbol: 'original', sha256: '0'.repeat(64) }];
      return value;
    }, /Original artifacts/);
    const originalCopy = path.join(directory, 'copied.wasm');
    fs.writeFileSync(originalCopy, fixture());
    rejectsCard(value => {
      value.implementation = [{ path: path.relative(ROOT, originalCopy), symbol: 'copied', sha256: originalSha256 }];
      return value;
    }, /Copied original bytes/);
    const jsCopy = path.join(directory, 'copied.js'), js = Buffer.from('void 0;');
    fs.writeFileSync(jsCopy, js);
    assert.throws(() => summarizeCoverage({ build, module: parseWasm(fixture(), { build }), js, assets: [] },
      { cards: [], candidateSymbols: [{ path: path.relative(ROOT, jsCopy), symbol: 'copied', sha256: sha256(js) }] }),
    /Copied original bytes/);

    const releaseIdentity = { ...identity, configuration: 'release' };
    const accepted = { ...structuredClone(card), status: 'accepted', reviewer: 'independent', gaps: [],
      history: [...card.history, { from: 'compared', to: 'accepted', evidence: 'independent review' }],
      witnesses: [{ ...structuredClone(witness), positive: true, negative: true, boundaries: true },
        { ...structuredClone(witness), report: write('release-comparison.json',
          { ...report, candidateIdentity: releaseIdentity }),
        execution: write('release-candidate.json', { ...execution, identity: releaseIdentity }) }] };
    const review = { schema: 'world.client-independent-review/1', build, originalSha256, originalIds: [id],
      reviewer: accepted.reviewer, subjectSha256: behaviorEvidenceDigest(accepted), attestations: {
        contractComplete: true, allBranches: true, allConsumers: true, allEffects: true,
        sourceReviewed: true, evidenceReviewed: true } };
    accepted.review = write('review.json', review);
    const validateAccepted = () => validateCards([accepted], rows, { build, originalSha256 });
    assert.equal(validateAccepted().invalidated.size, 0);
    accepted.review = write('review.json', { ...review, attestations: { ...review.attestations, allBranches: 'true' } });
    assert.throws(validateAccepted, /does not attest allBranches/);
    accepted.review = write('review.json', { ...review, originalIds: ['other'] });
    assert.throws(validateAccepted, /does not cover/);
    accepted.review = write('review.json', review);
    accepted.contract = { changed: 'unreviewed contract' };
    assert.throws(validateAccepted, /evidence binding mismatch/);
    accepted.contract = structuredClone(card.contract);
    accepted.reachability = 'unreachable';
    const proof = { schema: 'world.client-unreachable-proof/1', build, originalSha256, originalIds: [id],
      subjectSha256: behaviorEvidenceDigest(accepted), attestations: { allEntrypoints: true,
        allDispatchTargets: true, allHostMutations: true, blockEquivalence: true, counterexampleSearch: true } };
    accepted.unreachableProof = write('proof.json', proof);
    const unreachableReview = { ...review, subjectSha256: behaviorEvidenceDigest(accepted),
      unreachableProof: accepted.unreachableProof };
    accepted.review = write('review.json', unreachableReview);
    assert.equal(validateAccepted().invalidated.size, 0);
    accepted.unreachableProof = write('proof.json',
      { ...proof, attestations: { ...proof.attestations, allHostMutations: 1 } });
    assert.throws(validateAccepted, /does not attest allHostMutations/);
    const escaped = path.join(directory, 'outside.mjs');
    fs.writeFileSync(path.join(external, 'outside.mjs'), 'void 0;');
    fs.symlinkSync(path.join(external, 'outside.mjs'), escaped);
    card.implementation = [{ path: path.relative(ROOT, escaped), sha256: '0'.repeat(64), symbol: 'escaped' }];
    assert.throws(validate, /escapes workspace/);
  } finally {
    fs.rmSync(directory, { recursive: true, force: true });
    fs.rmSync(external, { recursive: true, force: true });
  }
});

test('inventory rejects removed, duplicated and edited obligations despite forged counts/hashes', async () => {
  const directory = fs.mkdtempSync(path.join(os.tmpdir(), 'client-inventory-'));
  try {
    let state = fixtureInventory(directory);
    await assert.doesNotReject(() => verifyInventory(state.original, directory));
    const original = fs.readFileSync(path.join(directory, 'functions.ndjson'), 'utf8');
    const rows = original.trimEnd().split('\n');
    state.write('functions.ndjson', `${rows.slice(1).join('\n')}\n`, { count: rows.length - 1 });
    state.manifest.categories.functions.count = rows.length - 1;
    state.save();
    await assert.rejects(() => verifyInventory(state.original, directory), /Missing\/removed/);
    state.write('functions.ndjson', `${rows.concat(rows[0]).join('\n')}\n`, { count: rows.length + 1 });
    state.manifest.categories.functions.count = rows.length;
    state.save();
    await assert.rejects(() => verifyInventory(state.original, directory), /duplicate\/missing/);
    state = fixtureInventory(directory);
    state.manifest.files['wasm.json'] = { bytes: 2, sha256: sha256('{}') };
    fs.writeFileSync(path.join(directory, 'wasm.json'), '{}');
    state.save();
    await assert.rejects(() => verifyInventory(state.original, directory), /Changed Wasm structure/);
    const clean = fixtureInventory(directory);
    delete clean.manifest.files['identity.json'];
    clean.save();
    await assert.rejects(() => verifyInventory(clean.original, directory), /Missing\/extra/);
    const forged = fixtureInventory(directory);
    forged.manifest.categories.wire.discoveryComplete = true;
    forged.save();
    await assert.rejects(() => verifyInventory(forged.original, directory), /Forged discovery/);
  } finally {
    fs.rmSync(directory, { recursive: true, force: true });
  }
});

test('CLI rejects unknown, missing and duplicate options and provides explicit help', () => {
  assert.throws(() => parseOptions(['--unknown', 'x'], ['build']), /Unsupported/);
  assert.throws(() => parseOptions(['--build'], ['build']), /requires/);
  assert.throws(() => parseOptions(['--build', 'x', '--build', 'y'], ['build']), /Duplicate/);
  const help = execFileSync(process.execPath, ['tools/client/recovery/inventory.mjs', '--help'], { cwd: ROOT, encoding: 'utf8' });
  assert.match(help, /Usage/);
  const invalid = spawnSync(process.execPath, ['tools/client/recovery/coverage.mjs', '--stage', 'release'], { cwd: ROOT, encoding: 'utf8' });
  assert.notEqual(invalid.status, 0);
});

test('frozen original identity, segment counts and every instruction are independently reproducible', () => {
  const readFile = fs.readFileSync, reads = [];
  let original;
  try {
    fs.readFileSync = (file, ...args) => {
      const resolved = path.resolve(file);
      assert(resolved.startsWith(`${ROOT}/reference/52618cae/`),
        `Original denominator read undeclared input ${resolved}`);
      reads.push(resolved);
      return readFile(file, ...args);
    };
    original = loadOriginal('52618cae');
  } finally {
    fs.readFileSync = readFile;
  }
  assert(reads.length > 0);
  const parsed = original.module;
  assert.equal(parsed.counts.types, 182);
  assert.equal(parsed.counts.internalFunctions, 7572);
  assert.equal(parsed.counts.importedFunctions, 362);
  assert.equal(parsed.counts.exports, 49);
  assert.equal(parsed.counts.dataSegments, 5669);
  assert.equal(parsed.counts.indirectCalls, 8269);
  assert.equal(parsed.counts.tableSlots, 18302);
  assert.equal(parsed.counts.initializedTableEntries, 18301);
  assert.equal(parsed.counts.distinctTableFunctions, 5834);
  assert.equal(parsed.counts.tableWrites, 0);
  assert.equal(parsed.memories[0].minimum, 4096);
  assert.equal(parsed.memories[0].maximum, 4096);
  let count = 0;
  for (const fn of parsed.instructions) {
    const body = parsed.functions[fn.function];
    let cursor = body.instructionOffset - body.fileOffset;
    for (const [offset, length] of fn.items) {
      assert.equal(offset, cursor);
      cursor += length;
      ++count;
    }
    assert.equal(cursor, body.bytes);
  }
  assert.equal(count, parsed.counts.instructions);
  assert.throws(() => loadOriginal('52618cae00000000000000000000000000000000'), /mismatch/);
  assert.throws(() => loadOriginal('../52618cae'), /hex/);
});
