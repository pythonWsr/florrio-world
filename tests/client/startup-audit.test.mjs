import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readFile } from 'node:fs/promises';
import { test } from 'node:test';
import { adaptClient } from '../../tools/client/adapt.mjs';
import {
  analyzeStartupSource, createStartupAudit, deriveClientScript, observeCatalogPreparation,
  startupBuild, verifyClientDerivative, verifyStartupAudit,
} from '../../tools/client/recovery/startup-audit.mjs';

const root = new URL('../../', import.meta.url);
const read = path => readFile(new URL(path, root));
const sha256 = bytes => createHash('sha256').update(bytes).digest('hex');

test('startup text derivation independently locates exactly the three recorded edits', async () => {
  const original = await read('reference/52618cae/client.js');
  const derived = deriveClientScript(original), production = adaptClient({ source: original });
  const audit = JSON.parse(await read('docs/client-adaptations.json'));
  assert.deepEqual(derived.source, Buffer.from(production.source));
  const verified = verifyClientDerivative({ original, derived: derived.source, audit });
  assert.equal(verified.equal, true);
  assert.equal(verified.original.bytes, 133694);
  assert.equal(verified.derived.bytes, 133742);
  assert.equal(verified.derived.sha256, '309c7de63084c5b55673f1fd20ec6b609db4122d1af3f4162b389f4afde76580');
  assert.deepEqual(verified.changes.map(change => [change.id, change.sourceUtf8Offset]), [
    ['http-discovery-url', 27324],
    ['websocket-url-before-validation', 38864],
    ['startup-hostname', 48319],
  ]);
  for (const change of verified.changes) {
    const { fileOffset, bytes } = change.replacementRange;
    assert(bytes > 0 && fileOffset >= change.sourceUtf8Offset);
    assert(change.before.includes(original.subarray(fileOffset, fileOffset + bytes).toString()));
  }
  verified.original.path = 'caller-mutation';
  assert.equal(verifyClientDerivative({ original, derived: derived.source, audit }).original.path,
    'reference/52618cae/client.js');
});

test('startup text verification rejects original drift, unrecorded edits and forged records', async () => {
  const original = await read('reference/52618cae/client.js');
  const { source: derived } = deriveClientScript(original);
  const audit = JSON.parse(await read('docs/client-adaptations.json'));
  assert.throws(() => deriveClientScript(original.subarray(1)), /Original JS size changed/);
  const changedOriginal = Buffer.from(original);
  changedOriginal[0] ^= 1;
  assert.throws(() => deriveClientScript(changedOriginal), /Original JS identity changed/);
  const changedDerived = Buffer.from(derived);
  changedDerived[0] ^= 1;
  assert.throws(() => verifyClientDerivative({ original, derived: changedDerived, audit }), /unmapped or incorrect/);
  assert.throws(() => verifyClientDerivative({ original,
    derived: Buffer.concat([derived, Buffer.from('\n')]), audit }), /unmapped or incorrect/);

  const mutations = [
    record => { record.schemaVersion = 2; },
    record => { record.buildHash = 'other-build'; },
    record => { record.kind = 'all-host-behavior'; },
    record => { record.original.sha256 = '0'.repeat(64); },
    record => { record.derived.bytes -= 1; },
    record => { record.wasm.changed = true; },
    record => { record.requiredCompanion = null; },
    record => { record.changes.pop(); },
    record => { record.changes.push(record.changes[0]); },
    record => { record.changes.reverse(); },
    record => { record.changes[0].sourceUtf8Offset += 1; },
    record => { record.changes[1].matches = 0; },
    record => { record.changes[2].after += ';'; },
  ];
  for (const mutate of mutations) {
    const record = structuredClone(audit);
    mutate(record);
    assert.throws(() => verifyClientDerivative({ original, derived, audit: record }));
  }
});

test('startup AST preserves UTF-8 ranges and distinguishes syntax from runtime reachability', () => {
  const source = `
import { bridge } from './bridge.mjs';
const label = "\\u4e2d";
function inactive() { window.hidden = bridge(); }
function install() {
  window.handler = () => bridge(label);
  table[slot] += 1;
  table.size++;
  delete window.old;
  new Host(label);
}
install();
`.replace('\\u4e2d', '\u4e2d');
  const report = analyzeStartupSource(source, { sourcePath: 'fixture.mjs', sourceType: 'module' });
  assert.equal(report.imports[0].source, './bridge.mjs');
  assert.equal(report.calls.filter(call => call.callee === 'inactive').length, 0);
  assert.equal(report.calls.filter(call => call.callee === 'bridge').length, 2);
  assert.equal(report.calls.find(call => call.callee === 'install').owner, '<program>');
  assert.equal(report.calls.find(call => call.callee === 'Host').kind, 'construct');
  assert.deepEqual(report.writes.map(write => [write.kind, write.target]), [
    ['assign', 'window.hidden'], ['assign', 'window.handler'], ['assign', 'table[slot]'],
    ['update', 'table.size'], ['delete', 'window.old'],
  ]);
  const bytes = Buffer.from(source);
  for (const collection of ['functions', 'calls', 'writes', 'imports']) {
    for (const item of report[collection]) {
      const { fileOffset, bytes: size, sha256: identity } = item.range;
      assert.equal(sha256(bytes.subarray(fileOffset, fileOffset + size)), identity);
    }
  }
  const inactive = report.functions.find(fn => fn.name === 'inactive');
  assert(inactive.range.fileOffset > inactive.range.charOffset);
  assert(report.gaps.some(gap => gap.includes('inactive function bodies')));
  assert.throws(() => analyzeStartupSource('', { sourcePath: 'empty.js' }), /Empty startup source/);
  assert.throws(() => analyzeStartupSource('function {', { sourcePath: 'broken.js' }), SyntaxError);
  assert.throws(() => analyzeStartupSource('const value = 1;', { sourcePath: 'empty.js' }), /Empty startup AST/);
});

test('startup report freezes routing, host sources and bounded catalog transformation without acceptance', async () => {
  const report = await createStartupAudit();
  assert.equal(report.build, startupBuild);
  assert.equal(report.scope, 'project-integration-audit-not-original-equivalence');
  assert.equal(report.result, 'bounded-startup-audit-not-client-accepted');
  assert.equal(report.sourceInventories.length, 8);
  assert.equal(report.driver.dependencies[0].path, 'tools/client/recovery/wasm-inventory.mjs');
  for (const identity of [...report.identities, ...report.sourceInventories.map(source =>
    ({ path: source.source, bytes: source.bytes, sha256: source.sha256 }))]) {
    const bytes = await read(identity.path);
    assert.equal(identity.bytes, bytes.length);
    assert.equal(identity.sha256, sha256(bytes));
  }
  assert.deepEqual(report.startup.projectScripts, ['/catalog.js', '/local.js', '/bootstrap.js']);
  assert.deepEqual(report.startup.inactiveDirectCalls, ['installSocialUiFilter']);
  const prepared = report.catalogPreparation;
  assert.equal(prepared.boundary, 'project-catalog-preparation-only');
  assert.equal(prepared.originalWasmExecuted, false);
  assert.equal(prepared.nativeInitializationExecuted, false);
  assert.deepEqual(prepared.policy.catalog.petals, []);
  assert.deepEqual(prepared.policy.catalog.mobs, []);
  assert.deepEqual(prepared.fetches, [{ url: '/client.wasm', options: { credentials: 'same-origin' } }]);
  assert.deepEqual(prepared.changedSections, [3, 4, 7, 10]);
  assert.deepEqual(prepared.functions.changed.map(fn => fn.function), [423, 490, 7000, 7002]);
  assert.deepEqual(prepared.functions.appended.map(fn => fn.function), [7934, 7935]);
  assert.equal(prepared.functions.original, 7572);
  assert.equal(prepared.functions.prepared, 7574);
  assert.equal(prepared.tables.original[0].maximum, 18302);
  assert.equal(prepared.tables.prepared[0].maximum, 20350);
  assert.deepEqual(prepared.exportsAdded, [
    { name: '__catalog_attribute_1', kind: 'function' },
    { name: '__catalog_attribute_2', kind: 'function' },
  ]);
  assert.equal((await verifyStartupAudit(JSON.parse(JSON.stringify(report)))).matched, true);
});

test('startup report verifier rejects missing, duplicate, forged and source-drifting observations', async () => {
  const report = await createStartupAudit();
  await assert.rejects(() => verifyStartupAudit({}), /Wrong startup audit schema/);
  const mutations = [
    record => { record.sourceInventories.pop(); },
    record => { record.sourceInventories.push(record.sourceInventories[0]); },
    record => { record.identities[1].sha256 = '0'.repeat(64); },
    record => { record.catalogPreparation.originalWasmExecuted = true; },
    record => { record.sourceInventories[0].calls.pop(); },
    record => { record.driver.dependencies = []; },
  ];
  for (const mutate of mutations) {
    const record = structuredClone(report);
    mutate(record);
    await assert.rejects(() => verifyStartupAudit(record), /differs from rederived/);
  }
});

test('bounded catalog preparation rejects non-original Wasm before executing project source', async () => {
  const source = (await read('web/catalog.js')).toString('utf8');
  const wasm = await read('reference/52618cae/client.wasm');
  wasm[0] ^= 1;
  await assert.rejects(() => observeCatalogPreparation({ source, wasm }), /Original Wasm identity changed/);
});
