import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { parseWasm } from './wasm-inventory.mjs';
import { newOutput, writeJson, fail } from './replay-cli.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const files = ['report.json', 'functions.json', 'control.json', 'objects.json'];
const dependencies = ['candidate-audit.mjs', 'wasm-inventory.mjs', 'fixture.mjs', 'replay-cli.mjs'];

async function regular(file) {
  const stat = await fs.lstat(file);
  assert(stat.isFile() && !stat.isSymbolicLink(), `Expected a regular non-symlink file: ${file}`);
  return fs.readFile(file);
}

async function identity(file) {
  const bytes = await regular(file);
  return { path: path.relative(root, file), bytes: bytes.length, sha256: sha256(bytes) };
}

async function sourceInputs(directory) {
  const result = [];
  for (const entry of (await fs.readdir(directory, { withFileTypes: true }))
    .sort((a, b) => a.name.localeCompare(b.name))) {
    assert(!entry.isSymbolicLink(), `Candidate source cannot be a symlink: ${entry.name}`);
    const file = path.join(directory, entry.name);
    if (entry.isDirectory()) result.push(...await sourceInputs(file));
    else if (/\.(cpp|hpp|json|txt)$/.test(entry.name)) result.push(await identity(file));
  }
  return result;
}

function inside(directory, file) {
  const relative = path.relative(directory, file);
  return relative && relative !== '..' && !relative.startsWith(`..${path.sep}`) && !path.isAbsolute(relative);
}

export function parseObjectSymbols(text) {
  const rows = [];
  for (const line of text.trim().split('\n').filter(Boolean)) {
    const match = line.match(/^(.+) ([A-Za-z?]) ([0-9a-fA-F]+) ([0-9a-fA-F]+)$/);
    assert(match, `Malformed llvm-nm POSIX row: ${line}`);
    if (!['T', 't', 'W', 'w'].includes(match[2])) continue;
    rows.push({ name: match[1], binding: match[2],
      address: Number.parseInt(match[3], 16), bytes: Number.parseInt(match[4], 16) });
  }
  assert(rows.length > 0, 'Compiler object contains no defined code symbols');
  return rows;
}

export function parseFunctionNames(module, functionCount) {
  const sections = WebAssembly.Module.customSections(module, 'name');
  assert(sections.length <= 1, 'Ambiguous Wasm name sections');
  if (!sections.length) return new Map();
  const bytes = new Uint8Array(sections[0]);
  let offset = 0;
  const unsigned = end => {
    let value = 0, shift = 0;
    for (let index = 0; index < 5; ++index) {
      assert(offset < end, 'Truncated name-section integer');
      const byte = bytes[offset++];
      value += (byte & 127) * 2 ** shift;
      if (!(byte & 128)) {
        assert(value <= 0xffffffff, 'Name-section integer overflow');
        return value;
      }
      shift += 7;
    }
    assert.fail('Name-section integer overflow');
  };
  const names = new Map(), seen = new Set();
  while (offset < bytes.length) {
    const id = bytes[offset++], length = unsigned(bytes.length), end = offset + length;
    assert(end <= bytes.length, 'Truncated name subsection');
    assert(!seen.has(id), 'Duplicate name subsection');
    seen.add(id);
    if (id === 1) {
      const count = unsigned(end);
      for (let index = 0; index < count; ++index) {
        const target = unsigned(end), size = unsigned(end);
        assert(target < functionCount && !names.has(target), 'Invalid or duplicate function name index');
        assert(offset + size <= end, 'Truncated function name');
        const name = new TextDecoder('utf8', { fatal: true }).decode(bytes.subarray(offset, offset + size));
        assert(name, 'Empty compiler function name');
        names.set(target, name);
        offset += size;
      }
      assert.equal(offset, end, 'Unconsumed function name bytes');
    } else offset = end;
  }
  return names;
}

async function bindCandidate(candidate) {
  assert(typeof candidate === 'string' && candidate, 'Candidate directory is required');
  const directory = await fs.realpath(path.resolve(candidate));
  const manifestBytes = await regular(path.join(directory, 'manifest.json'));
  const manifest = JSON.parse(manifestBytes);
  assert.equal(manifest.schema, 'florr.client-candidate/1', 'Wrong candidate schema');
  assert.equal(manifest.build, BUILD, 'Wrong candidate build');
  assert(['diagnostic', 'release'].includes(manifest.configuration), 'Wrong candidate configuration');
  assert.equal(manifest.maturity, 'subsystem-only', 'Unexpected candidate maturity');
  assert.equal(manifest.originalWasmRequired, false, 'Candidate requires original Wasm');
  assert.equal(manifest.wasm?.path, 'client.wasm', 'Invalid candidate Wasm path');
  const bytes = await regular(path.join(directory, 'client.wasm'));
  assert.equal(manifest.wasm.bytes, bytes.length, 'Candidate Wasm size drift');
  assert.equal(manifest.wasm.sha256, sha256(bytes), 'Candidate Wasm hash drift');
  assert.notEqual(sha256(bytes), ORIGINAL_SHA, 'Original Wasm cannot be the candidate');
  const module = await WebAssembly.compile(bytes);
  assert.deepEqual(manifest.imports, WebAssembly.Module.imports(module), 'Candidate import drift');
  assert.deepEqual(manifest.exports, WebAssembly.Module.exports(module), 'Candidate export drift');
  assert.deepEqual(manifest.inputs, await sourceInputs(path.join(root, 'client')), 'Candidate source input drift');
  const driver = await identity(path.join(root, 'tools/client/recovery/build.mjs'));
  assert.deepEqual(manifest.buildDriver, { path: driver.path, sha256: driver.sha256 }, 'Build driver drift');
  const lockBytes = await regular(path.join(root, 'client/toolchain-lock.json'));
  assert.equal(manifest.compiler?.lockSha256, sha256(lockBytes), 'Compiler lock drift');
  const lock = JSON.parse(lockBytes);
  const compilerDirectory = path.resolve(path.dirname(manifest.compiler.toolchain), '../../..');
  const executables = [];
  for (const [relative, digest] of Object.entries(lock.executables)) {
    const file = path.join(compilerDirectory, relative);
    const resolved = await fs.realpath(file);
    assert(inside(compilerDirectory, resolved), 'Compiler executable symlink escapes toolchain');
    assert.equal(sha256(await regular(resolved)), digest, `Compiler executable drift: ${relative}`);
    executables.push({ path: file, sha256: digest });
  }
  assert.deepEqual(manifest.compiler.executables, executables, 'Compiler executable declarations drift');
  assert(Array.isArray(manifest.dependencies) && manifest.dependencies.length > 0, 'Missing compiler dependencies');
  const seen = new Set();
  for (const dependency of manifest.dependencies) {
    assert(path.isAbsolute(dependency.path) && !seen.has(dependency.path), 'Invalid or duplicate compiler dependency');
    seen.add(dependency.path);
    assert(inside(path.join(root, 'client'), dependency.path) || inside(compilerDirectory, dependency.path),
      'Unauthorized compiler dependency');
    const bytes = await regular(dependency.path);
    assert.equal(bytes.length, dependency.bytes, 'Compiler dependency size drift');
    assert.equal(sha256(bytes), dependency.sha256, 'Compiler dependency hash drift');
  }
  return { directory, bytes, module, manifest, manifestSha256: sha256(manifestBytes), compilerDirectory };
}

export async function auditCandidate({ candidate }) {
  const bound = await bindCandidate(candidate);
  const { directory, bytes, module, manifest, compilerDirectory } = bound;
  const inventory = parseWasm(bytes, { build: `${BUILD}/candidate/${manifest.configuration}/${sha256(bytes)}`,
    source: path.relative(root, path.join(directory, 'client.wasm')) });
  const names = parseFunctionNames(module, inventory.functions.length);
  const cmake = path.join(directory, 'cmake');
  const databaseFile = path.join(cmake, 'compile_commands.json');
  const database = JSON.parse(await regular(databaseFile));
  assert(Array.isArray(database) && database.length > 0, 'Empty compiler database');
  const expectedSources = manifest.inputs.filter(item => item.path.endsWith('.cpp'))
    .map(item => path.join(root, item.path)).sort();
  assert.deepEqual(database.map(item => item.file).sort(), expectedSources,
    'Compiler database source set differs from candidate inputs');
  const nm = await fs.realpath(path.join(compilerDirectory, 'llvm/bin/llvm-nm'));
  assert(inside(compilerDirectory, nm), 'Compiler symbol tool symlink escapes toolchain');
  const nmIdentity = await identity(nm);
  const runNm = args => execFileSync(nm, args, { encoding: 'utf8', timeout: 30000, maxBuffer: 16 * 1024 * 1024 });
  const objects = [];
  for (const entry of database) {
    assert.equal(entry.directory, cmake, 'Compiler database directory drift');
    assert.equal(entry.output, `CMakeFiles/client.dir/${path.relative(path.join(root, 'client'), entry.file)}.o`,
      'Compiler object path differs from its declared source');
    const file = path.join(cmake, entry.output);
    assert.equal(await fs.realpath(file), file, 'Compiler object path contains a symlink');
    const symbols = parseObjectSymbols(runNm(['--format=posix', '--defined-only', '--demangle', file]));
    objects.push({ source: path.relative(root, entry.file), object: await identity(file), symbols });
  }
  const byName = new Map();
  for (const object of objects) {
    for (const symbol of object.symbols) {
      const matches = byName.get(symbol.name) ?? [];
      matches.push({ source: object.source, objectSha256: object.object.sha256, binding: symbol.binding });
      byName.set(symbol.name, matches);
    }
  }
  const functions = inventory.functions.map(fn => {
    const name = names.get(fn.index) ?? null;
    const lookupNames = name ? [name] : fn.exports;
    const candidates = lookupNames.flatMap(name => (byName.get(name) ?? []).map(row => ({ ...row, name })));
    return { ...fn, compilerName: name, compilerObjectNameCandidates: candidates,
      nameRelation: candidates.length ? 'exact-name-only-not-code-provenance' : 'unresolved',
      originalSemanticMapping: 'unmapped', originalOrigins: [] };
  });
  const control = { blocks: inventory.blocks, branches: inventory.branches,
    selections: inventory.selections, instructions: inventory.instructions,
    indirectCalls: inventory.indirectCalls, tableWrites: inventory.tableWrites };
  const report = {
    schema: 'florr.client-candidate-structural-audit/1', build: BUILD,
    status: 'structural-audit-not-semantic-acceptance',
    candidate: { directory: path.relative(root, directory), configuration: manifest.configuration,
      wasm: manifest.wasm, manifestSha256: bound.manifestSha256, inputs: manifest.inputs,
      buildDriver: manifest.buildDriver, compiler: manifest.compiler },
    drivers: await Promise.all(dependencies.map(name => identity(path.join(root, 'tools/client/recovery', name)))),
    compilerEvidence: { database: await identity(databaseFile), nm: nmIdentity,
      nmVersion: runNm(['--version']).trim(), translationUnits: objects.length,
      definedCodeSymbols: objects.reduce((sum, item) => sum + item.symbols.length, 0),
      objectSourceRelation: 'compile-database-declaration-not-recompiled-provenance' },
    counts: { functions: functions.length, importedFunctions: functions.filter(item => item.imported).length,
      internalFunctions: functions.filter(item => !item.imported).length,
      instructions: inventory.instructions.reduce((sum, item) => sum + item.items.length, 0),
      basicBlocks: control.blocks.length, branches: control.branches.length,
      selections: control.selections.length, indirectCalls: control.indirectCalls.length,
      namedFunctions: names.size,
      functionsWithObjectNameCandidates: functions.filter(item => item.compilerObjectNameCandidates.length).length,
      functionsWithoutObjectNameCandidates: functions.filter(item => !item.compilerObjectNameCandidates.length).length,
      semanticallyMappedFunctions: 0, acceptedFunctions: 0 },
    structuralAuditComplete: true, compilerSourceMappingComplete: false,
    originalSemanticMappingComplete: false, manualSymbolsUsed: false,
    gaps: [
      'Exact compiler/object names are search links, not proof of source or original-code equivalence.',
      'Objects are hashed and tied to compile-database declarations, but are not independently recompiled here.',
      'Inlining, optimized-out functions, runtime libraries, stripped names and original behavior mappings remain open.',
      'Machine control-flow denominators do not enumerate all C++ semantic branches or original obligations.',
      'This audit cannot grant release acceptance or replace the independently generated original denominator.',
    ],
  };
  return { 'report.json': report, 'functions.json': functions, 'control.json': control, 'objects.json': objects };
}

export async function writeCandidateAudit({ candidate, out }) {
  const artifacts = await auditCandidate({ candidate });
  const directory = await newOutput(out);
  for (const file of files) await writeJson(path.join(directory, file), artifacts[file]);
  return artifacts['report.json'];
}

export async function verifyCandidateAudit({ candidate, audit }) {
  const expected = await auditCandidate({ candidate });
  for (const file of files) {
    const actual = JSON.parse(await regular(path.join(audit, file)));
    assert.deepEqual(actual, expected[file], `Candidate audit drift: ${file}`);
  }
  return expected['report.json'];
}

async function main() {
  const args = parseArgs({ options: { candidate: { type: 'string' }, out: { type: 'string' },
    verify: { type: 'string' }, help: { type: 'boolean', short: 'h' } }, strict: true, allowPositionals: false }).values;
  if (args.help) {
    console.log('Usage: node tools/client/recovery/candidate-audit.mjs --candidate <build-dir> (--out <new-dir> | --verify <audit-dir>)');
    return;
  }
  assert(args.candidate && Boolean(args.out) !== Boolean(args.verify), 'Candidate and exactly one output/verification directory required');
  const report = args.verify ? await verifyCandidateAudit({ candidate: args.candidate, audit: args.verify })
    : await writeCandidateAudit(args);
  console.log(`${report.candidate.configuration}: ${report.counts.internalFunctions} internal functions; ${report.status}`);
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) main().catch(fail);
