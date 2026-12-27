import assert from 'node:assert/strict';
import fs from 'node:fs';
import { mkdtemp, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { test } from 'node:test';
import { analyzeHostSource, createHostInventory, verifyHostInventory } from '../../tools/client/recovery/host-inventory.mjs';
import { loadOriginal } from '../../tools/client/recovery/inventory.mjs';
import { sha256 } from '../../tools/client/recovery/wasm-inventory.mjs';

const fixture = `
const label = "多语言";
var moduleObject = {};
function register(callback) { addEventListener("resize", callback); }
var heap, dispatch = { 41: value => { heap[value >> 2] = value; return heap[value >> 2]; } };
function install(buffer) {
  moduleObject.HEAPU32 = heap = new Uint32Array(buffer);
  window.onmessage = event => dispatch[41](event.data);
  document.addEventListener("click", register, { capture: true });
  heap.set([3], 0);
}
function shadow(heap) { heap[0] = 9; return heap[1]; }
var wasmExports = { asm: {} };
var exported = wasmExports.asm.Qf;
var imports = { malloc: install };
const shorthand = { install };
`;

test('host AST keeps byte identities, lexical heap shadows, dispatch, events and export/import links', () => {
  const report = analyzeHostSource(fixture, { build: 'fixture',
    wasmImports: [{ index: 0, module: 'a', name: 'malloc' }], wasmExports: [{ name: 'Qf', kind: 'function' }] });
  assert.equal(report.counts.selectors, 1);
  assert.equal(report.selectors[0].selector, 41);
  assert.equal(report.counts.eventSites, 3);
  assert.equal(report.counts.heapBindings, 1);
  assert.equal(report.counts.memoryAccesses, 3);
  assert.equal(report.memoryAccesses.filter(access => access.access === 'write').length, 1);
  assert.equal(report.memoryAccesses.filter(access => access.access === 'read').length, 1);
  assert.equal(report.memoryAccesses.filter(access => access.access === 'method').length, 1);
  assert.equal(report.objectLookups.find(lookup => lookup.key.literal === 41)?.table, report.selectors[0].table);
  assert.equal(report.wasmReferences[0].export, 'Qf');
  assert.equal(report.wasmReferences[0].declaredInOriginal, true);
  assert.equal(report.imports[0].members[0].functionCandidates.length, 1);
  const sourceBytes = Buffer.from(fixture);
  for (const collection of ['functions', 'calls', 'selectors', 'eventSites', 'memoryAccesses', 'identifierReferences']) {
    const ids = new Set();
    for (const row of report[collection]) {
      assert(!ids.has(row.id), `Repeated ${collection} identity`);
      ids.add(row.id);
      const actual = sourceBytes.subarray(row.range.fileOffset, row.range.fileOffset + row.range.bytes);
      assert.equal(sha256(actual), row.range.sha256);
    }
  }
  const install = report.functions.find(fn => fn.name === 'install');
  assert(install.range.fileOffset > install.range.charOffset, 'UTF-8 byte offsets differ after non-ASCII text');
  assert.equal(report.boundaries.semanticAcceptance, false);
  assert.equal(report.boundaries.dynamicAliasComplete, false);
});

test('host parser rejects empty, malformed and duplicate numeric dispatch sources', () => {
  assert.throws(() => analyzeHostSource('', { build: 'fixture' }), /empty/);
  assert.throws(() => analyzeHostSource('function {', { build: 'fixture' }), SyntaxError);
  assert.throws(() => analyzeHostSource('var d={1:()=>0,"1":()=>1}', { build: 'fixture' }),
    /Duplicate numeric dispatch selector 1/);
});

test('archived host inventory is deterministic and rejects missing, duplicate, forged and drifting artifacts', async () => {
  const original = loadOriginal('52618cae');
  const report = analyzeHostSource(original.js.toString('utf8'), { build: original.build,
    sourcePath: `${original.archive}/client.js`, wasmImports: original.module.imports, wasmExports: original.module.exports });
  assert.equal(report.counts.functions, 1120);
  assert.equal(report.counts.selectors, 140);
  assert.equal(report.counts.heapBindings, 8);
  assert.equal(report.imports.length, 1);
  assert.equal(report.imports[0].exactPropertyNames, true);
  assert.equal(report.imports[0].members.length, original.module.imports.length);
  assert(report.imports[0].members.every(member => member.functionCandidates.length > 0));
  assert(report.wasmReferences.every(reference => reference.declaredInOriginal));
  const directory = await mkdtemp(path.join(tmpdir(), 'client-host-inventory-'));
  try {
    const first = path.join(directory, 'first'), second = path.join(directory, 'second');
    const a = await createHostInventory({ build: '52618cae', out: first });
    const b = await createHostInventory({ build: '52618cae', out: second });
    assert.deepEqual(a, b);
    assert.deepEqual(verifyHostInventory(first), a);
    const host = fs.readFileSync(path.join(first, 'host.json'));
    const summary = JSON.parse(fs.readFileSync(path.join(first, 'summary.json')));
    const identity = fs.readFileSync(path.join(first, 'identity.json'));
    const forge = document => {
      const bytes = Buffer.from(`${JSON.stringify(document, null, 2)}\n`);
      fs.writeFileSync(path.join(first, 'host.json'), bytes);
      const changed = structuredClone(summary);
      changed.files['host.json'] = { bytes: bytes.length, sha256: sha256(bytes) };
      fs.writeFileSync(path.join(first, 'summary.json'), JSON.stringify(changed));
    };
    const missing = JSON.parse(host);
    missing.selectors.pop();
    forge(missing);
    assert.throws(() => verifyHostInventory(first), /rederived original/);
    const duplicate = JSON.parse(host);
    duplicate.selectors.push(duplicate.selectors[0]);
    forge(duplicate);
    assert.throws(() => verifyHostInventory(first), /rederived original/);
    const accepted = JSON.parse(host);
    accepted.boundaries.semanticAcceptance = true;
    forge(accepted);
    assert.throws(() => verifyHostInventory(first), /rederived original/);
    fs.writeFileSync(path.join(first, 'host.json'), host);
    const changedIdentity = JSON.parse(identity);
    changedIdentity.generators.pop();
    const changedBytes = Buffer.from(JSON.stringify(changedIdentity));
    fs.writeFileSync(path.join(first, 'identity.json'), changedBytes);
    summary.files['identity.json'] = { bytes: changedBytes.length, sha256: sha256(changedBytes) };
    fs.writeFileSync(path.join(first, 'summary.json'), JSON.stringify(summary));
    assert.throws(() => verifyHostInventory(first), /generator identity drift/);
    await assert.rejects(() => createHostInventory({ build: '52618cae', out: second }), /EEXIST/);
  } finally {
    await rm(directory, { recursive: true, force: true });
  }
});
