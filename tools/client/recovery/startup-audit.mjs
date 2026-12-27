import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readFile, mkdir, writeFile } from 'node:fs/promises';
import path from 'node:path';
import vm from 'node:vm';
import { fileURLToPath } from 'node:url';
import { parse, version as acornVersion } from 'acorn';
import { adaptClient } from '../adapt.mjs';
import { createResources, resourceBody, renderPage } from '../resources.mjs';
import { Reader } from './wasm-inventory.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const hash = bytes => createHash('sha256').update(bytes).digest('hex');
export const startupBuild = '52618caec8c835bda88ce34c17aa6214ef3f7f84';
const originalJs = { path: 'reference/52618cae/client.js', bytes: 133694,
  sha256: 'bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef' };
const originalWasm = { path: 'reference/52618cae/client.wasm',
  sha256: '049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42' };
const sourcePaths = [
  'tools/client/adapt.mjs', 'tools/client/serve.mjs', 'tools/client/resources.mjs',
  'tools/client/cdn-fallback.mjs', 'tools/client/verify.mjs', 'web/bootstrap.js',
  'web/catalog.js', 'web/local.js',
];
const functionTypes = new Set(['FunctionDeclaration', 'FunctionExpression', 'ArrowFunctionExpression']);

function visit(node, callback, parent = null, owners = []) {
  if (!node || typeof node !== 'object' || typeof node.type !== 'string') return;
  let current = owners;
  if (functionTypes.has(node.type)) {
    const name = node.id?.name ?? (parent?.type === 'VariableDeclarator' ? parent.id.name :
      parent?.type === 'AssignmentExpression' ? sourceName(parent.left) :
        parent?.type === 'Property' ? String(parent.key.name ?? parent.key.value) : null);
    current = [...owners, name ?? `<anonymous@${node.start}>`];
  }
  callback(node, parent, current);
  for (const value of Object.values(node)) {
    if (Array.isArray(value)) value.forEach(child => visit(child, callback, node, current));
    else if (value && typeof value === 'object') visit(value, callback, node, current);
  }
}

function sourceName(node) {
  if (node?.type === 'Identifier') return node.name;
  if (node?.type === 'ThisExpression') return 'this';
  if (node?.type === 'MemberExpression') {
    const base = sourceName(node.object);
    const key = node.computed ? node.property.type === 'Literal' ? node.property.value : null :
      node.property.name;
    return base && key !== null ? `${base}.${key}` : null;
  }
  return null;
}

function one(values, message) {
  assert.equal(values.length, 1, message);
  return values[0];
}

const isIdentifier = (node, name) => node?.type === 'Identifier' && node.name === name;
const isCall = (node, name, argument) => node?.type === 'CallExpression' &&
  isIdentifier(node.callee, name) && node.arguments.length === 1 && isIdentifier(node.arguments[0], argument);

export function deriveClientScript(original) {
  const bytes = Buffer.from(original);
  assert.equal(bytes.length, originalJs.bytes, 'Original JS size changed');
  assert.equal(hash(bytes), originalJs.sha256, 'Original JS identity changed');
  const source = bytes.toString('utf8'), tree = parse(source, { ecmaVersion: 2022 });
  const nodes = [];
  visit(tree, node => nodes.push(node));
  const declaration = one(nodes.filter(node => node.type === 'VariableDeclaration' && node.kind === 'var' &&
    node.declarations.length === 3 && isIdentifier(node.declarations[0].id, 'n') &&
    isCall(node.declarations[0].init, 'y', 'h') && isIdentifier(node.declarations[1].id, 'q') &&
    node.declarations[1].init?.type === 'BinaryExpression' && node.declarations[1].init.operator === '+' &&
    isIdentifier(node.declarations[1].init.left, 'a') && node.declarations[1].init.right.value === 112 &&
    isIdentifier(node.declarations[2].id, 't') && isCall(node.declarations[2].init, 'y', 'q')),
  'Expected one independent HTTP bridge declaration');
  const socket = one(nodes.filter(node => node.type === 'Property' && node.key.value === 4612512),
    'Expected one independent WebSocket selector');
  assert.equal(socket.value.type, 'ArrowFunctionExpression');
  assert.deepEqual(socket.value.params.map(node => node.name), ['a']);
  const socketAssignment = socket.value.body.body[0];
  assert.equal(socketAssignment.type, 'ExpressionStatement');
  assert.equal(socketAssignment.expression.type, 'AssignmentExpression');
  assert(isIdentifier(socketAssignment.expression.left, 'a') &&
    isCall(socketAssignment.expression.right, 'y', 'a'), 'Unexpected WebSocket URL assignment');
  const socketConstructor = socket.value.body.body[1];
  assert.equal(socketConstructor.type, 'VariableDeclaration');
  const instance = one(socketConstructor.declarations, 'Unexpected WebSocket declaration count').init;
  assert.equal(instance.type, 'NewExpression');
  assert(isIdentifier(instance.callee, 'WebSocket') && instance.arguments.length === 1 &&
    isIdentifier(instance.arguments[0], 'a'), 'Unexpected WebSocket constructor');
  const hostname = one(nodes.filter(node => node.type === 'Property' && node.key.value === 4625081),
    'Expected one independent hostname selector');
  assert.equal(hostname.value.type, 'ArrowFunctionExpression');
  assert.equal(hostname.value.params.length, 0);
  assert.equal(sourceName(hostname.value.body.callee), 'R');
  assert.equal(hostname.value.body.arguments.length, 1);
  const hostnameArgument = hostname.value.body.arguments[0];
  assert.equal(sourceName(hostnameArgument), 'location.hostname');

  const edits = [
    { id: 'http-discovery-url', node: declaration.declarations[0].init,
      replacement: 'window.__worldLocal.http(y(h))', anchor: declaration },
    { id: 'websocket-url-before-validation', node: socketAssignment.expression.right,
      replacement: 'window.__worldLocal.socket(y(a))', anchor: {
        start: socket.start, end: socketConstructor.end,
      } },
    { id: 'startup-hostname', node: hostnameArgument, replacement: '"localhost"', anchor: hostname },
  ];
  let derived = source;
  for (const edit of [...edits].sort((a, b) => b.node.start - a.node.start)) {
    derived = derived.slice(0, edit.node.start) + edit.replacement + derived.slice(edit.node.end);
  }
  const changes = edits.map(({ id, node, replacement, anchor }) => {
    const before = source.slice(anchor.start, anchor.end);
    const after = source.slice(anchor.start, node.start) + replacement + source.slice(node.end, anchor.end);
    return { id, before, after, expectedMatches: 1, matches: 1,
      sourceUtf8Offset: Buffer.byteLength(source.slice(0, anchor.start)),
      replacementRange: { charOffset: node.start, charLength: node.end - node.start,
        fileOffset: Buffer.byteLength(source.slice(0, node.start)),
        bytes: Buffer.byteLength(source.slice(node.start, node.end)) } };
  });
  return { source: Buffer.from(derived), changes };
}

export function verifyClientDerivative({ original, derived, audit }) {
  const expected = deriveClientScript(original), actual = Buffer.from(derived);
  assert.deepEqual(actual, expected.source, 'Derived JS has an unmapped or incorrect change');
  assert.equal(audit.schemaVersion, 1, 'Wrong adaptation record schema');
  assert.equal(audit.buildHash, startupBuild, 'Wrong adaptation build');
  assert.equal(audit.kind, 'network-compatibility-only', 'Wrong text adaptation scope');
  assert.deepEqual(audit.original, originalJs, 'Wrong recorded original JS identity');
  assert.deepEqual(audit.derived, { bytes: actual.length, sha256: hash(actual) },
    'Wrong recorded derived JS identity');
  assert.deepEqual(audit.wasm, { changed: false, sha256: originalWasm.sha256 },
    'Wrong archived Wasm identity');
  assert.equal(audit.requiredCompanion, 'web/local.js', 'Missing local companion');
  const changes = expected.changes.map(({ replacementRange: ignored, ...change }) => change);
  assert.deepEqual(audit.changes.map(({ purpose: ignored, ...change }) => change), changes,
    'Adaptation record omits, duplicates or mislocates a text change');
  return { original: { ...originalJs }, derived: { bytes: actual.length, sha256: hash(actual) },
    changes: expected.changes, equal: true };
}

export function analyzeStartupSource(source, { sourcePath, sourceType = 'script' }) {
  assert(typeof source === 'string' && source.length > 0, 'Empty startup source');
  const tree = parse(source, { ecmaVersion: 2022, sourceType, locations: true });
  const functions = [], calls = [], writes = [], imports = [];
  const range = node => ({
    source: sourcePath, charOffset: node.start, charLength: node.end - node.start,
    fileOffset: Buffer.byteLength(source.slice(0, node.start)),
    bytes: Buffer.byteLength(source.slice(node.start, node.end)),
    line: node.loc.start.line, column: node.loc.start.column,
    sha256: hash(source.slice(node.start, node.end)),
  });
  const describe = node => source.slice(node.start, node.end);
  visit(tree, (node, parent, owners) => {
    const owner = owners.at(-1) ?? '<program>';
    if (functionTypes.has(node.type)) {
      functions.push({ name: owner, owners, range: range(node) });
    } else if (node.type === 'ImportDeclaration') {
      imports.push({ source: node.source.value, range: range(node) });
    } else if (node.type === 'CallExpression' || node.type === 'NewExpression') {
      calls.push({ kind: node.type === 'NewExpression' ? 'construct' : 'call',
        callee: sourceName(node.callee), expression: describe(node.callee),
        arguments: node.arguments.map(describe), owner, owners, range: range(node) });
    } else if (node.type === 'AssignmentExpression' && node.left.type === 'MemberExpression') {
      writes.push({ kind: 'assign', target: describe(node.left), operator: node.operator,
        owner, owners, range: range(node) });
    } else if (node.type === 'UpdateExpression' && node.argument.type === 'MemberExpression') {
      writes.push({ kind: 'update', target: describe(node.argument), operator: node.operator,
        owner, owners, range: range(node) });
    } else if (node.type === 'UnaryExpression' && node.operator === 'delete' &&
      node.argument.type === 'MemberExpression') {
      writes.push({ kind: 'delete', target: describe(node.argument), owner, owners, range: range(node) });
    }
  });
  assert(functions.length > 0 && calls.length > 0, `Empty startup AST inventory: ${sourcePath}`);
  return { source: sourcePath, bytes: Buffer.byteLength(source), sha256: hash(source),
    functions, calls, writes, imports,
    gaps: ['Member writes and all syntactic calls are listed, including inactive function bodies.',
      'Aliases, callback scheduling, guard feasibility and transitive imported behavior remain unproven.'] };
}

function wasmSections(bytes) {
  assert.deepEqual(bytes.subarray(0, 8), Buffer.from('0061736d01000000', 'hex'));
  const reader = new Reader(bytes, 8), sections = new Map();
  while (reader.offset < reader.end) {
    const fileOffset = reader.offset, id = reader.byte(), size = reader.unsigned();
    assert(!sections.has(id), 'Duplicate Wasm section in startup audit');
    const payloadOffset = reader.offset, payload = reader.take(size);
    sections.set(id, { id, fileOffset, payloadOffset, bytes: size, sha256: hash(payload), payload });
  }
  reader.done();
  return sections;
}

function bodyIdentities(section) {
  const reader = new Reader(section.payload);
  const bodies = reader.vector(reader => {
    const bytes = reader.take(reader.unsigned());
    return { bytes: bytes.length, sha256: hash(bytes) };
  });
  reader.done();
  return bodies;
}

function tableLimits(section) {
  const reader = new Reader(section.payload);
  const tables = reader.vector(reader => {
    const elementType = reader.byte(), flags = reader.unsigned(), minimum = reader.unsigned();
    assert(flags <= 1, 'Unsupported table limits');
    return { elementType, minimum, maximum: flags & 1 ? reader.unsigned() : null };
  });
  reader.done();
  return tables;
}

export async function observeCatalogPreparation({ source, wasm }) {
  assert.equal(hash(wasm), originalWasm.sha256, 'Original Wasm identity changed');
  const originalModule = await WebAssembly.compile(wasm), fetches = [];
  let preparedBytes, preparedImports, received;
  const fakeInstance = { exports: {
    Nf: new WebAssembly.Memory({ initial: 1 }),
    yg: new WebAssembly.Table({ initial: 1, element: 'anyfunc' }),
  } };
  const window = { __worldPolicy: { catalog: { schema: 'world.content-catalog/1',
    clientBuild: startupBuild, petals: [], mobs: [] } },
  fetch: async (url, options) => {
    fetches.push({ url, options });
    return { ok: true, arrayBuffer: async () =>
      wasm.buffer.slice(wasm.byteOffset, wasm.byteOffset + wasm.byteLength) };
  } };
  const bridge = () => 0, imports = { a: { a: bridge } };
  const runtime = { locateFile: name => '/' + name };
  let resolve, reject;
  const complete = new Promise((accept, fail) => { resolve = accept; reject = fail; });
  runtime.onAbort = reject;
  const api = { Memory: WebAssembly.Memory, Table: WebAssembly.Table,
    instantiate: async (bytes, wrapped) => {
      assert(!preparedBytes, 'Catalog instantiated more than once');
      preparedBytes = Buffer.from(bytes);
      preparedImports = wrapped;
      return { instance: fakeInstance };
    } };
  vm.runInNewContext(source, { window, WebAssembly: api, TextEncoder, TextDecoder,
    Uint8Array, DataView, performance }, { timeout: 10_000 });
  window.__worldInstallCatalog(runtime);
  runtime.instantiateWasm(imports, instance => { received = instance; resolve(); });
  let timer;
  try {
    await Promise.race([complete, new Promise((_, fail) => {
      timer = setTimeout(() => fail(new Error('Catalog startup audit timed out')), 10_000);
    })]);
  } finally { clearTimeout(timer); }
  assert.equal(received, fakeInstance, 'Catalog did not forward the bound instance');
  assert.notEqual(preparedImports.a.a, bridge, 'Catalog dispatch was not wrapped');
  assert.equal(typeof runtime.onRuntimeInitialized, 'function', 'Catalog initialization was not installed');
  const preparedModule = await WebAssembly.compile(preparedBytes);
  const originalSections = wasmSections(wasm), preparedSections = wasmSections(preparedBytes);
  assert.deepEqual([...preparedSections.keys()], [...originalSections.keys()], 'Unexpected catalog section set');
  const sections = [...originalSections].map(([id, original]) => {
    const prepared = preparedSections.get(id);
    const identity = ({ payload: ignored, ...record }) => record;
    return { id, original: identity(original), prepared: identity(prepared),
      equal: original.sha256 === prepared.sha256 };
  });
  const beforeBodies = bodyIdentities(originalSections.get(10));
  const afterBodies = bodyIdentities(preparedSections.get(10));
  assert(afterBodies.length >= beforeBodies.length, 'Catalog removed original function bodies');
  const importCount = WebAssembly.Module.imports(originalModule).filter(entry => entry.kind === 'function').length;
  return {
    fact: 'observed', boundary: 'project-catalog-preparation-only',
    policy: structuredClone(window.__worldPolicy), fetches: structuredClone(fetches),
    original: { bytes: wasm.length, sha256: hash(wasm) },
    prepared: { bytes: preparedBytes.length, sha256: hash(preparedBytes) },
    sections, changedSections: sections.filter(section => !section.equal).map(section => section.id),
    functions: { original: beforeBodies.length, prepared: afterBodies.length,
      changed: beforeBodies.flatMap((before, index) => {
        const after = afterBodies[index];
        return before.sha256 === after.sha256 ? [] : [{ function: importCount + index, before, after }];
      }),
      appended: afterBodies.slice(beforeBodies.length).map((body, index) => ({
        function: importCount + beforeBodies.length + index, ...body,
      })) },
    tables: { original: tableLimits(originalSections.get(4)), prepared: tableLimits(preparedSections.get(4)) },
    exportsAdded: WebAssembly.Module.exports(preparedModule).filter(entry =>
      !WebAssembly.Module.exports(originalModule).some(before => before.name === entry.name)),
    originalWasmExecuted: false, nativeInitializationExecuted: false,
    gaps: ['Only the real project transformer executes with an explicitly empty catalog policy.',
      'Instantiation is intercepted; original functions, constructors and catalog initialization are not executed.',
      'This demonstrates project artifact mutation, not original behavior or natural browser reachability.'],
  };
}

const occurrences = (source, token) => source.split(token).length - 1;

export async function createStartupAudit() {
  const read = relative => readFile(path.join(root, relative));
  const original = await read(originalJs.path), wasm = await read(originalWasm.path);
  assert.equal(hash(wasm), originalWasm.sha256, 'Original Wasm identity changed');
  const derived = adaptClient({ source: original });
  const recordedBytes = await read('docs/client-adaptations.json'), recorded = JSON.parse(recordedBytes);
  const derivative = verifyClientDerivative({ original, derived: derived.source, audit: recorded });
  verifyClientDerivative({ original, derived: derived.source, audit: derived.audit });
  const sources = [];
  for (const sourcePath of sourcePaths) {
    sources.push(analyzeStartupSource((await read(sourcePath)).toString('utf8'), { sourcePath,
      sourceType: sourcePath.endsWith('.mjs') ? 'module' : 'script' }));
  }
  const byPath = new Map(sources.map(source => [source.source, source]));
  const html = await read('web/index.html');
  assert.equal(occurrences(html.toString(), '<script src="/bootstrap.js">'), 1,
    'Startup shell bootstrap anchor changed');
  const manifestBytes = await read('reference/client-manifest.json'), manifest = JSON.parse(manifestBytes);
  assert.equal(manifest.buildHash, startupBuild, 'Served reference build changed');
  const resources = await createResources(manifest);
  const jsResource = resources.get('/client.js'), wasmResource = resources.get('/client.wasm');
  assert.equal(jsResource.path, originalJs.path, 'Served JS archive changed');
  assert.equal(wasmResource.path, originalWasm.path, 'Served Wasm archive changed');
  assert.deepEqual(await resourceBody('/client.js', jsResource, null), original, 'Static JS is not original');
  assert.deepEqual(await resourceBody('/client.js', jsResource, derived), Buffer.from(derived.source),
    'Project JS route differs from the audited derivative');
  assert.deepEqual(await resourceBody('/client.wasm', wasmResource, derived), wasm,
    'Served Wasm file differs from the archive');
  const projectHtml = renderPage(html, { route: '/', adapted: derived, resources });
  const staticHtml = renderPage(html, { route: '/', adapted: null, resources });
  const scriptOrder = ['/catalog.js', '/local.js', '/bootstrap.js'];
  let previous = -1;
  for (const script of scriptOrder) {
    const marker = `<script src="${script}">`, current = projectHtml.indexOf(marker);
    assert.equal(occurrences(projectHtml.toString(), marker), 1, `Missing or duplicate startup script ${script}`);
    assert(current > previous, 'Project startup injection order changed');
    previous = current;
  }
  assert.equal(occurrences(staticHtml.toString(), '<script src="/catalog.js">'), 0);
  assert.equal(occurrences(staticHtml.toString(), '<script src="/local.js">'), 0);
  const local = byPath.get('web/local.js'), catalog = byPath.get('web/catalog.js');
  const bootstrap = byPath.get('web/bootstrap.js');
  const countCall = (source, callee) => source.calls.filter(call => call.callee === callee).length;
  assert.equal(countCall(local, 'installSocialUiFilter'), 0, 'Social filter became directly active');
  assert.equal(countCall(local, 'installSuperCraftChatToggle'), 1, 'Super craft adapter call changed');
  assert.equal(countCall(local, 'window.__worldInstallCatalog'), 1, 'Catalog installation edge changed');
  assert(bootstrap.calls.some(call => call.callee === 'assetUrl' && call.arguments[0] === "'client.js'"),
    'Bootstrap no longer loads the client script');
  assert(catalog.writes.some(write => write.target === 'runtime.instantiateWasm'),
    'Catalog no longer installs the Wasm hook');
  const catalogPreparation = await observeCatalogPreparation({
    source: (await read('web/catalog.js')).toString('utf8'), wasm,
  });
  return {
    schema: 'florr.project-startup-audit/1', build: startupBuild,
    scope: 'project-integration-audit-not-original-equivalence', derivative,
    identities: [
      { path: originalWasm.path, bytes: wasm.length, sha256: hash(wasm) },
      { path: 'web/index.html', bytes: html.length, sha256: hash(html) },
      { path: 'docs/client-adaptations.json', bytes: recordedBytes.length, sha256: hash(recordedBytes) },
      { path: 'reference/client-manifest.json', bytes: manifestBytes.length, sha256: hash(manifestBytes) },
    ],
    sourceInventories: sources,
    startup: {
      fact: 'static-and-bounded-project-execution',
      projectScripts: scriptOrder, staticScripts: ['/bootstrap.js'],
      shell: { original: hash(html), project: hash(projectHtml), static: hash(staticHtml) },
      edges: [
        { from: 'startWorldHost', to: 'verifyReference/createResources/adaptClient', guard: '!staticOnly for adaptation' },
        { from: 'renderPage', to: 'catalog.js/local.js/bootstrap.js', guard: 'home route and adapted JS' },
        { from: 'bootstrap.start', to: '/world/accounts/policy', guard: 'before client script insertion' },
        { from: 'bootstrap.start', to: 'client.js', guard: 'account policy and optional token verification succeed' },
        { from: 'local.js', to: '__worldInstallCatalog(runtime)', guard: 'optional installed catalog host' },
        { from: 'catalog.instantiateWasm', to: 'instrument(bytes)', guard: 'policy.catalog exists' },
        { from: 'local.runtime.preRun', to: 'patchCorruptionDescriptions', guard: 'heap views and native allocation available' },
        { from: 'local.runtime.preMainLoop', to: 'Skip/passive mimic/chat heap writes', guard: 'per-frame native preconditions' },
      ],
      inactiveDirectCalls: ['installSocialUiFilter'],
    },
    catalogPreparation,
    findings: [
      { fact: 'observed', id: 'text-only-adaptation-record',
        detail: 'The three recorded JS edits match an independently AST-derived script byte-for-byte.' },
      { fact: 'observed', id: 'served-file-not-runtime-identity',
        detail: 'The served Wasm file is original, but catalog preparation changes runtime Wasm sections under the declared neutral policy.' },
      { fact: 'static', id: 'host-has-behavioral-overrides',
        detail: 'Local hooks include canvas drawing, event routing, heap/vtable/data writes and lifecycle callbacks beyond URL mapping.' },
      { fact: 'static', id: 'shell-comment-scope-conflict',
        detail: 'The shell comment calls both separate client files unmodified; project serving derives JS and may prepare changed runtime Wasm.' },
    ],
    driver: { path: 'tools/client/recovery/startup-audit.mjs',
      sha256: hash(await readFile(fileURLToPath(import.meta.url))),
      dependencies: [{ path: 'tools/client/recovery/wasm-inventory.mjs',
        sha256: hash(await read('tools/client/recovery/wasm-inventory.mjs')) }] },
    parser: { name: 'acorn', version: acornVersion,
      sha256: hash(await readFile(fileURLToPath(import.meta.resolve('acorn')))) },
    environment: { node: process.version, v8: process.versions.v8, platform: process.platform,
      architecture: process.arch },
    result: 'bounded-startup-audit-not-client-accepted',
    gaps: ['This is not a natural browser entry, a full host semantic audit, or an A-class acceptance.',
      'Direct source inventories do not prove dynamic aliases, callbacks, transitive imports or all policy states.',
      'CDN rendering/fallback, live account/network behavior, native initialization and full catalog application require separate evidence.',
      'No server implementation, server-generated values or candidate outputs generate original expected behavior.'],
  };
}

export async function verifyStartupAudit(report) {
  assert.equal(report?.schema, 'florr.project-startup-audit/1', 'Wrong startup audit schema');
  assert.deepEqual(report, await createStartupAudit(),
    'Startup audit differs from rederived sources, driver, environment or observations');
  return { matched: true, result: 'bounded-startup-audit-not-client-accepted',
    scope: report.scope, build: report.build };
}

async function main() {
  const args = process.argv.slice(2);
  if (args.length === 1 && args[0] === '--help') {
    console.log('Usage: node tools/client/recovery/startup-audit.mjs --out <new-directory> | --verify <audit.json>');
    return;
  }
  assert.equal(args.length, 2, 'Expected --out <new-directory> or --verify <audit.json>');
  if (args[0] === '--verify') {
    console.log(JSON.stringify(await verifyStartupAudit(JSON.parse(await readFile(path.resolve(args[1]))))));
    return;
  }
  assert.equal(args[0], '--out', 'Expected --out <new-directory> or --verify <audit.json>');
  const out = path.resolve(args[1]);
  await mkdir(path.dirname(out), { recursive: true });
  await mkdir(out, { recursive: false });
  const report = await createStartupAudit();
  await writeFile(path.join(out, 'audit.json'), `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(JSON.stringify({ result: report.result, changes: report.derivative.changes.length,
    sources: report.sourceInventories.length, catalogSections: report.catalogPreparation.changedSections, out }));
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  main().catch(error => { console.error(error.stack); process.exitCode = 1; });
}
