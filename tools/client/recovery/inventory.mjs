import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { once } from 'node:events';
import { createHash } from 'node:crypto';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { parseWasm, sha256 } from './wasm-inventory.mjs';
import { writeIntegrationEvidence } from './integration-evidence.mjs';

export const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../..');
export const CATEGORIES = ['functions', 'control', 'dispatch', 'storage', 'host',
  'wire', 'visual', 'interaction', 'assets'];
export const STRUCTURAL_FIELDS = ['instructions', 'controls', 'blocks', 'branches',
  'memoryAccesses', 'localAccesses'];
export const GENERATOR_FILES = ['tools/client/recovery/inventory.mjs',
  'tools/client/recovery/wasm-inventory.mjs', 'tools/client/recovery/integration-evidence.mjs'];
const HELP = `Usage: client:inventory --build <archived-build> --out <new-directory>

Reads only an explicitly selected reference archive and audited host-chain files.
Emits deterministic binary/host/resource inventories. Unknown semantics stay listed.
Options: --build, --out, --help. No downloads, server data, or plan files are read.`;

export function parseOptions(args, allowed, required = []) {
  const options = {};
  for (let index = 0; index < args.length; ++index) {
    const name = args[index];
    if (name === '--help') {
      options.help = true;
      continue;
    }
    assert(name.startsWith('--') && allowed.includes(name.slice(2)), `Unsupported option ${name}`);
    assert(!(name.slice(2) in options), `Duplicate option ${name}`);
    const value = args[++index];
    assert(value && !value.startsWith('--'), `${name} requires a value`);
    options[name.slice(2)] = value;
  }
  if (!options.help) for (const name of required) assert(options[name], `--${name} is required`);
  return options;
}

function command(program, args, { optional = false } = {}) {
  try {
    return execFileSync(program, args, { encoding: 'utf8', cwd: ROOT, maxBuffer: 4 * 1024 * 1024 }).trim();
  } catch (error) {
    if (!optional) throw error;
    return { unavailable: true, reason: error.message.split('\n')[0] };
  }
}

function archivePath(build) {
  assert(/^[a-f0-9]{8}(?:[a-f0-9]{32})?$/.test(build), 'Build must be an 8- or 40-digit hex hash');
  return `reference/${build.slice(0, 8)}`;
}

function safeInput(relative, prefix) {
  assert(typeof relative === 'string' && !path.isAbsolute(relative)
    && relative.startsWith(`${prefix}/`) && !relative.split('/').includes('..'),
  `Input is outside the selected archive: ${relative}`);
  const input = path.join(ROOT, relative);
  const resolved = fs.realpathSync(input), archive = fs.realpathSync(path.join(ROOT, prefix));
  assert(resolved.startsWith(`${archive}${path.sep}`), `Archive symlink escapes selected original: ${relative}`);
  return input;
}

export function loadOriginal(build) {
  const archive = archivePath(build);
  const manifestPath = `${archive}/client-manifest.json`;
  const manifestBytes = fs.readFileSync(path.join(ROOT, manifestPath));
  const manifest = JSON.parse(manifestBytes);
  assert.equal(manifest.schemaVersion, 1, 'Unsupported reference manifest');
  assert(manifest.buildHash.startsWith(build) && manifest.buildHash.length === 40, 'Archive build mismatch');
  assert.equal(manifest.snapshotDirectory, archive, 'Archive directory mismatch');
  assert(Array.isArray(manifest.files) && manifest.files.length > 0, 'Empty resource manifest');
  const paths = new Set(), assets = [];
  let wasm, js;
  for (const entry of manifest.files) {
    assert(!paths.has(entry.path), `Duplicate reference path ${entry.path}`);
    paths.add(entry.path);
    const bytes = fs.readFileSync(safeInput(entry.path, archive));
    assert.equal(bytes.length, entry.bytes, `Reference size mismatch: ${entry.path}`);
    assert.equal(sha256(bytes), entry.sha256, `Reference identity mismatch: ${entry.path}`);
    assets.push({ id: `${manifest.buildHash}/asset/${entry.path.slice(archive.length + 1)}`,
      path: entry.path, bytes: bytes.length, sha256: entry.sha256, role: entry.role,
      serveAt: entry.serveAt ?? null, sourceWasmSha256: entry.sourceWasmSha256 ?? null });
    if (entry.path === `${archive}/client.wasm`) wasm = bytes;
    if (entry.path === `${archive}/client.js`) js = bytes;
  }
  assert(wasm && js, 'Archive lacks original Wasm or JS');
  const module = parseWasm(wasm, { build: manifest.buildHash, source: `${archive}/client.wasm` });
  const engineModule = new WebAssembly.Module(wasm);
  assert.deepEqual(WebAssembly.Module.imports(engineModule).map(({ module, name, kind }) =>
    ({ module, name, kind })), module.imports.map(item => ({
    module: item.module, name: item.name, kind: ['function', 'table', 'memory', 'global'][item.kind] })));
  assert.deepEqual(WebAssembly.Module.exports(engineModule), module.exports.map(item => ({
    name: item.name, kind: ['function', 'table', 'memory', 'global'][item.kind] })));
  return { archive, build: manifest.buildHash, manifestPath, manifestSha256: sha256(manifestBytes),
    manifest, wasm, js, assets, module };
}

export function hostChain() {
  const files = ['tools/client/adapt.mjs', 'tools/client/resources.mjs', 'tools/client/serve.mjs',
    'tools/client/cdn-fallback.mjs', 'tools/client/verify.mjs', 'web/bootstrap.js',
    'web/index.html', 'web/local.js', 'web/catalog.js', 'docs/client-adaptations.json',
    'docs/protocol/catalog-display-hooks.md'];
  return { scope: 'project-integration-only-not-original-behavior',
    files: files.map(relative => {
      const full = path.join(ROOT, relative);
      if (!fs.existsSync(full)) return { path: relative, status: 'absent' };
      const bytes = fs.readFileSync(full);
      return { path: relative, bytes: bytes.length, sha256: sha256(bytes) };
    }),
    gaps: ['Hash inventory records the selected host chain; it is not a complete JS AST or dynamic host audit.'] };
}

function structuredDiscovery(original) {
  const { module, build } = original;
  const common = { fact: 'static', status: 'listed', reachability: 'unknown' };
  const discoveryGap = kind => ({
    id: `${build}/${kind}/discovery-incomplete`, kind: 'discovery-gap', ...common,
    gaps: [`Complete ${kind} semantic enumeration and consumer tracing is not yet established.`],
  });
  return {
    *functions() {
      for (const fn of module.functions) yield { id: fn.id, ...common, function: fn.index,
        originSha256: fn.sha256 ?? module.sha256, imported: fn.imported };
    },
    *control() {
      for (const row of module.controls) yield { id: row.id, ...common, kind: 'structured-control',
        function: row.function, functionOffset: row.functionOffset };
      for (const row of module.blocks) yield { id: row.id, ...common, kind: 'basic-block',
        function: row.function, functionOffset: row.functionOffset };
      for (const row of module.branches) yield { id: row.id, ...common, kind: 'control-edge',
        function: row.function, functionOffset: row.functionOffset };
      for (const row of module.selections) yield { id: row.id, ...common, kind: 'select',
        function: row.function, functionOffset: row.functionOffset };
    },
    *dispatch() {
      for (const row of module.indirectCalls) yield { id: row.id, ...common, kind: 'call-indirect',
        function: row.function, functionOffset: row.functionOffset, type: row.type, table: row.table };
      for (const row of module.tableSlots) yield { id: row.id, ...common, kind: 'table-slot',
        table: row.table, slot: row.index, function: row.function };
    },
    *storage() {
      for (const row of module.globals) yield { id: `${build}/global/${row.index}`, ...common, kind: 'global' };
      for (const row of module.data) yield { id: row.id, ...common, kind: 'data-segment',
        originSha256: row.sha256 };
      for (const [fn, offset] of module.memoryAccesses) yield {
        id: `${build}/func/${fn}/offset/${offset}/memory`, ...common, kind: 'memory-access',
        function: fn, functionOffset: offset };
      yield discoveryGap('storage');
    },
    *host() {
      for (const row of module.imports) yield { id: `${build}/host/import/${row.index}`, ...common,
        kind: 'import', module: row.module, name: row.name };
      for (const row of module.exports) yield { id: `${build}/host/export/${row.name}`, ...common,
        kind: 'export', name: row.name, externalKind: row.kind };
      yield { id: `${build}/host/javascript/${sha256(original.js)}`, ...common, kind: 'script',
        gaps: ['JS selectors, event registration, callbacks, and direct memory views require a complete AST/runtime audit.'] };
      yield discoveryGap('host');
    },
    *wire() { yield discoveryGap('wire'); },
    *visual() { yield discoveryGap('visual'); },
    *interaction() { yield discoveryGap('interaction'); },
    *assets() {
      for (const asset of original.assets) yield { id: asset.id, ...common, kind: 'archived-resource',
        originSha256: asset.sha256, path: asset.path };
      yield discoveryGap('assets');
    },
  };
}

export function obligations(original, category) {
  assert(CATEGORIES.includes(category), `Unknown inventory category ${category}`);
  return structuredDiscovery(original)[category]();
}

async function writeLines(file, items) {
  const output = fs.createWriteStream(file, { flags: 'wx' });
  const digest = createHash('sha256');
  let count = 0, bytes = 0;
  output.on('error', () => {});
  try {
    for (const item of items) {
      const line = `${JSON.stringify(item)}\n`;
      digest.update(line);
      bytes += Buffer.byteLength(line);
      ++count;
      if (!output.write(line)) await once(output, 'drain');
    }
    output.end();
    await once(output, 'finish');
  } catch (error) {
    output.destroy();
    throw error;
  }
  return { count, bytes, sha256: digest.digest('hex') };
}

function writeJson(file, document) {
  const bytes = `${JSON.stringify(document, null, 2)}\n`;
  fs.writeFileSync(file, bytes, { flag: 'wx' });
  return { bytes: Buffer.byteLength(bytes), sha256: sha256(bytes) };
}

export async function createInventory({ build, out }) {
  const original = loadOriginal(build);
  const output = path.resolve(out);
  fs.mkdirSync(path.dirname(output), { recursive: true });
  fs.mkdirSync(output, { recursive: false });
  const fileManifest = {};
  const { module } = original;
  const integration = await writeIntegrationEvidence(original, output);
  Object.assign(fileManifest, integration.files);
  for (const field of STRUCTURAL_FIELDS) {
    fileManifest[`${field}.ndjson`] = await writeLines(path.join(output, `${field}.ndjson`), module[field]);
  }
  const compact = Object.fromEntries(Object.entries(module).filter(([field]) => !STRUCTURAL_FIELDS.includes(field)));
  fileManifest['wasm.json'] = writeJson(path.join(output, 'wasm.json'), compact);
  const categoryManifest = {};
  for (const category of CATEGORIES) {
    const name = `${category}.ndjson`;
    const stats = await writeLines(path.join(output, name), obligations(original, category));
    assert(stats.count > 0, `Empty ${category} denominator`);
    fileManifest[name] = stats;
    categoryManifest[category] = { file: name, count: stats.count,
      structuralComplete: ['functions', 'control', 'dispatch'].includes(category),
      discoveryComplete: category === 'functions',
      semanticStatus: 'listed', accepted: 0 };
  }
  const objectDump = command('wasm-objdump', ['-h', module.source]);
  const toolVersion = command('wasm-objdump', ['--version']);
  const sectionNames = new Map([[1, 'Type'], [2, 'Import'], [3, 'Function'], [4, 'Table'],
    [5, 'Memory'], [6, 'Global'], [7, 'Export'], [9, 'Elem'], [10, 'Code'], [11, 'Data']]);
  for (const section of module.sections) {
    const name = sectionNames.get(section.id);
    if (!name) continue;
    const line = objectDump.split('\n').find(line => line.trimStart().startsWith(`${name} `));
    assert(line && line.trimEnd().endsWith(`count: ${section.count}`), `WABT cross-check failed for ${name}`);
    assert(line.includes(`start=0x${section.payloadOffset.toString(16).padStart(8, '0')}`)
      && line.includes(`end=0x${(section.payloadOffset + section.bytes).toString(16).padStart(8, '0')}`),
    `WABT section range mismatch for ${name}`);
  }
  const identity = { schema: 'world.client-original-identity/1', build: original.build,
    archive: original.archive, manifest: original.manifestPath, manifestSha256: original.manifestSha256,
    original: { wasm: { path: module.source, bytes: module.bytes, sha256: module.sha256 },
      js: { path: `${original.archive}/client.js`, bytes: original.js.length, sha256: sha256(original.js) } },
    assets: { count: original.assets.length, digest: sha256(JSON.stringify(original.assets)) },
    tools: { node: process.version, wabt: toolVersion,
      cmake: command('cmake', ['--version'], { optional: true }),
      clang: command('clang++', ['--version'], { optional: true }) },
    repository: { commit: command('git', ['rev-parse', 'HEAD']),
      worktree: command('git', ['status', '--short', '--untracked-files=all']) },
    crossChecks: { webAssemblyModule: 'imports-and-exports-exact',
      wabtSections: 'counts-and-byte-ranges-exact', wasmObjdump: objectDump },
    integration: { ...hostChain(), evidence: integration.evidence },
    restrictions: { candidateGeneration: false, serverRead: false, planRead: false } };
  fileManifest['identity.json'] = writeJson(path.join(output, 'identity.json'), identity);
  const summary = { schema: 'world.client-recovery-inventory/1', build: original.build,
    originalSha256: module.sha256, jsSha256: sha256(original.js), categories: categoryManifest,
    generator: GENERATOR_FILES
      .map(relative => ({ path: relative, sha256: sha256(fs.readFileSync(path.join(ROOT, relative))) })),
    counts: module.counts, files: fileManifest,
    gaps: [
      'Structural instruction/control indexing is not recovered function semantics.',
      'Per-call indirect feasible target sets and JS table mutations remain unknown; signature sets are upper bounds only.',
      'Local/global/memory operations are indexed; cross-block stack/value flow, aliases, object ownership and lifetimes remain unresolved.',
      'Heap/stack layouts, persistent keys, JS selectors, wire, visual and interaction semantic denominators are incomplete.',
      'Resource hashes cover the selected archive; dynamic names, runtime factories, fallback and missing-resource semantics remain unresolved.',
      'No behavior is signed off by inventory generation.',
    ] };
  writeJson(path.join(output, 'manifest.json'), summary);
  return summary;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    const options = parseOptions(process.argv.slice(2), ['build', 'out'], ['build', 'out']);
    if (options.help) console.log(HELP);
    else {
      const inventory = await createInventory(options);
      console.log(JSON.stringify({ build: inventory.build, counts: inventory.counts,
        accepted: 0, out: path.resolve(options.out), gaps: inventory.gaps }, null, 2));
    }
  } catch (error) {
    console.error(`Client inventory failed: ${error.message}`);
    process.exitCode = 1;
  }
}
