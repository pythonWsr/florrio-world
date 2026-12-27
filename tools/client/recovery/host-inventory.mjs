import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';
import { parse, version as acornVersion } from 'acorn';
import { ROOT, loadOriginal, parseOptions } from './inventory.mjs';
import { sha256 } from './wasm-inventory.mjs';

const FUNCTION_TYPES = new Set(['FunctionDeclaration', 'FunctionExpression', 'ArrowFunctionExpression']);
const VIEW_TYPES = new Set(['Int8Array', 'Int16Array', 'Int32Array', 'BigInt64Array',
  'Uint8Array', 'Uint8ClampedArray', 'Uint16Array', 'Uint32Array', 'BigUint64Array',
  'Float32Array', 'Float64Array', 'DataView']);
const LOOP_SCOPES = new Set(['ForStatement', 'ForInStatement', 'ForOfStatement', 'SwitchStatement']);

function byteOffsets(source) {
  const offsets = new Uint32Array(source.length + 1);
  let bytes = 0;
  for (let index = 0; index < source.length;) {
    const codepoint = source.codePointAt(index), width = codepoint > 0xffff ? 2 : 1;
    offsets[index] = bytes;
    if (width === 2) offsets[index + 1] = bytes;
    bytes += Buffer.byteLength(String.fromCodePoint(codepoint));
    index += width;
    offsets[index] = bytes;
  }
  return offsets;
}

function propertyName(node) {
  if (node.type === 'Property' || node.type === 'MethodDefinition') {
    if (!node.computed && node.key.type === 'Identifier') return node.key.name;
    return node.key.type === 'Literal' ? String(node.key.value) : null;
  }
  if (node.type !== 'MemberExpression') return null;
  if (!node.computed && node.property.type === 'Identifier') return node.property.name;
  return node.property.type === 'Literal' ? String(node.property.value) : null;
}

function staticPath(node) {
  if (node?.type === 'Identifier') return node.name;
  if (node?.type === 'ThisExpression') return 'this';
  if (node?.type === 'MemberExpression') {
    const object = staticPath(node.object), property = propertyName(node);
    return object !== null && property !== null ? `${object}.${property}` : null;
  }
  return null;
}

function forChildren(node, visit) {
  for (const [key, value] of Object.entries(node)) {
    if (key === 'loc' || key === 'range') continue;
    if (Array.isArray(value)) {
      for (const child of value) if (child && typeof child.type === 'string') visit(child, key);
    } else if (value && typeof value.type === 'string') visit(value, key);
  }
}

export function analyzeHostSource(source, { build, sourcePath = 'client.js', wasmImports = [], wasmExports = [] }) {
  assert(typeof source === 'string' && source.length > 0, 'JavaScript source is empty');
  assert(typeof build === 'string' && build.length > 0, 'Missing original build identity');
  const ast = parse(source, { ecmaVersion: 2022, sourceType: 'script', locations: true });
  assert(ast.body.length > 0, 'JavaScript program is empty');
  const bytes = byteOffsets(source), parents = new Map(), scopesAt = new Map(), owners = new Map();
  const nodes = [], scopes = [], bindings = [], functions = [], declarations = new Set();
  const functionsByNode = new Map(), bindingsByNode = new Map();
  const id = (kind, node) => `${build}/js/offset/${bytes[node.start]}/${kind}`;
  const range = node => ({ source: sourcePath, charOffset: node.start, charLength: node.end - node.start,
    fileOffset: bytes[node.start], bytes: bytes[node.end] - bytes[node.start],
    line: node.loc.start.line, column: node.loc.start.column,
    sha256: sha256(Buffer.from(source.slice(node.start, node.end))) });
  const text = node => source.slice(node.start, node.end);
  const makeScope = (kind, node, parent) => {
    const scope = { id: id(`scope-${kind}`, node), kind, parent, names: new Map(), node };
    scopes.push(scope);
    return scope;
  };
  const variableScope = scope => {
    while (scope.kind !== 'function' && scope.kind !== 'program') scope = scope.parent;
    return scope;
  };
  const declarePattern = (node, scope, kind) => {
    if (!node) return;
    if (node.type === 'Identifier') {
      declarations.add(node);
      let binding = scope.names.get(node.name);
      if (!binding) {
        binding = { id: id('binding', node), name: node.name, scope: scope.id, kind, declarations: [] };
        scope.names.set(node.name, binding); bindings.push(binding);
      }
      binding.declarations.push(range(node));
      bindingsByNode.set(node, binding);
    } else if (node.type === 'AssignmentPattern') declarePattern(node.left, scope, kind);
    else if (node.type === 'RestElement') declarePattern(node.argument, scope, kind);
    else if (node.type === 'ArrayPattern') {
      for (const child of node.elements) declarePattern(child, scope, kind);
    } else if (node.type === 'ObjectPattern') {
      for (const child of node.properties) declarePattern(child.type === 'RestElement'
        ? child.argument : child.value, scope, kind);
    } else assert.fail(`Unsupported declaration pattern ${node.type}`);
  };
  const rootScope = makeScope('program', ast, null);
  function visit(node, parent, inheritedScope, owner) {
    parents.set(node, parent);
    nodes.push(node);
    let scope = inheritedScope;
    if (FUNCTION_TYPES.has(node.type)) {
      if (node.type === 'FunctionDeclaration') declarePattern(node.id, inheritedScope, 'function');
      scope = makeScope('function', node, inheritedScope);
      if (node.type === 'FunctionExpression' && node.id) declarePattern(node.id, scope, 'function-self');
      for (const parameter of node.params) declarePattern(parameter, scope, 'parameter');
      owner = id('function', node);
      const namedBy = node.id?.name ?? (parent?.type === 'VariableDeclarator' ? staticPath(parent.id)
        : parent?.type === 'AssignmentExpression' ? staticPath(parent.left)
          : parent?.type === 'Property' ? propertyName(parent) : null);
      const fn = { id: owner, type: node.type, name: namedBy, range: range(node),
        parentFunction: owners.get(parent) ?? null, scope: scope.id,
        async: node.async, generator: node.generator ?? false,
        parameters: node.params.map(parameter => ({ source: text(parameter), range: range(parameter) })) };
      functions.push(fn); functionsByNode.set(node, fn);
    } else if (node.type === 'BlockStatement' || node.type === 'CatchClause' || LOOP_SCOPES.has(node.type)) {
      scope = makeScope('block', node, inheritedScope);
      if (node.type === 'CatchClause') declarePattern(node.param, scope, 'catch');
    } else if (node.type === 'VariableDeclarator') {
      const kind = parent.kind;
      declarePattern(node.id, kind === 'var' ? variableScope(scope) : scope, kind);
    } else if (node.type === 'ClassDeclaration') declarePattern(node.id, scope, 'class');
    scopesAt.set(node, scope); owners.set(node, owner);
    forChildren(node, child => visit(child, node, scope, owner));
  }
  visit(ast, null, rootScope, null);
  const resolve = node => {
    if (node?.type !== 'Identifier') return null;
    let scope = scopesAt.get(node);
    while (scope) {
      if (scope.names.has(node.name)) return scope.names.get(node.name).id;
      scope = scope.parent;
    }
    return null;
  };
  const describe = node => {
    if (!node) return null;
    const result = { type: node.type, source: text(node), range: range(node) };
    const name = staticPath(node);
    if (name !== null) result.staticPath = name;
    if (node.type === 'Identifier') result.binding = resolve(node);
    if (FUNCTION_TYPES.has(node.type)) result.function = functionsByNode.get(node).id;
    if (node.type === 'Literal') {
      result.literal = node.bigint !== undefined ? { bigint: node.bigint }
        : node.regex ? { regex: node.regex } : node.value;
    }
    return result;
  };
  const functionBindings = new Map();
  for (const node of nodes) {
    let target, fn;
    if (node.type === 'FunctionDeclaration') { target = node.id; fn = node; }
    else if (node.type === 'VariableDeclarator' && FUNCTION_TYPES.has(node.init?.type)) {
      target = node.id; fn = node.init;
    } else if (node.type === 'AssignmentExpression' && FUNCTION_TYPES.has(node.right.type)) {
      target = node.left; fn = node.right;
    }
    if (target?.type === 'Identifier') {
      const binding = bindingsByNode.get(target)?.id ?? resolve(target);
      if (binding) {
        if (!functionBindings.has(binding)) functionBindings.set(binding, []);
        functionBindings.get(binding).push(functionsByNode.get(fn).id);
      }
    }
  }
  const calls = [], assignments = [], objectTables = [], switches = [], selectors = [], eventSites = [];
  const viewConstructions = [], heapAliases = new Map(), wasmReferences = [], stringLiterals = [];
  const exportKinds = new Map(wasmExports.map(item => [item.name, item.kind]));
  for (const node of nodes) {
    const common = { range: range(node), owner: owners.get(node) };
    if (node.type === 'CallExpression' || node.type === 'NewExpression') {
      const call = { id: id('call', node), ...common, construct: node.type === 'NewExpression',
        callee: describe(node.callee), arguments: node.arguments.map(describe),
        directCandidates: node.callee.type === 'Identifier' ? functionBindings.get(resolve(node.callee)) ?? [] : [],
        targetCompleteness: 'syntax-only-aliases-and-feasibility-unresolved' };
      calls.push(call);
      const eventMethod = node.callee.type === 'Identifier' ? node.callee.name : propertyName(node.callee);
      if (['addEventListener', 'removeEventListener'].includes(eventMethod)) {
        eventSites.push({ id: id('event-call', node), ...common, call: call.id,
          operation: eventMethod, target: node.callee.type === 'MemberExpression'
            ? describe(node.callee.object) : null, callee: describe(node.callee),
          event: describe(node.arguments[0]), callback: describe(node.arguments[1]),
          options: describe(node.arguments[2]), dynamicRouteVerified: false });
      }
      if (node.type === 'NewExpression' && VIEW_TYPES.has(node.callee.name)) {
        const targets = [];
        let child = node, parent = parents.get(child);
        while (parent?.type === 'AssignmentExpression' && parent.right === child) {
          targets.push(describe(parent.left));
          child = parent; parent = parents.get(child);
        }
        if (parent?.type === 'VariableDeclarator' && parent.init === child) targets.push(describe(parent.id));
        const view = { id: id('memory-view', node), ...common, constructor: node.callee.name,
          arguments: node.arguments.map(describe), assignmentTargets: targets,
          moduleHeapExposure: targets.some(target => /^HEAP(?:U?\d+|F\d+)$/.test(target.staticPath?.split('.').at(-1) ?? '')) };
        viewConstructions.push(view);
        if (view.moduleHeapExposure) for (const target of targets) {
          if (target.binding) heapAliases.set(target.binding, view.id);
        }
      }
    } else if (node.type === 'AssignmentExpression' || node.type === 'UpdateExpression') {
      const target = node.type === 'UpdateExpression' ? node.argument : node.left;
      const assignment = { id: id('assignment', node), ...common, operator: node.operator,
        target: describe(target), value: node.type === 'AssignmentExpression' ? describe(node.right) : null };
      assignments.push(assignment);
      if (target.type === 'MemberExpression' && /^on[a-z]+$/.test(propertyName(target) ?? '')) {
        eventSites.push({ id: id('event-property', node), ...common,
          assignment: assignment.id, operation: 'property-assignment',
          target: describe(target.object), event: propertyName(target).slice(2),
          callback: node.type === 'AssignmentExpression' ? describe(node.right) : null,
          dynamicRouteVerified: false });
      }
    } else if (node.type === 'ObjectExpression') {
      const parent = parents.get(node);
      const target = parent.type === 'VariableDeclarator' ? parent.id
        : parent.type === 'AssignmentExpression' ? parent.left : null;
      const table = { id: id('object', node), ...common, binding: describe(target),
        properties: node.properties.map(property => ({
          id: id('property', property), range: range(property), key: property.type === 'Property'
            ? propertyName(property) : null, computed: property.computed ?? false,
          value: property.type === 'Property' ? describe(property.value) : describe(property.argument),
        })) };
      objectTables.push(table);
      const numericFunctions = node.properties.filter(property => property.type === 'Property'
        && /^(?:0|[1-9][0-9]*)$/.test(propertyName(property) ?? '')
        && FUNCTION_TYPES.has(property.value.type));
      if (numericFunctions.length) {
        const seen = new Set();
        for (const property of numericFunctions) {
          const selector = Number(propertyName(property));
          assert(Number.isSafeInteger(selector), 'Noninteger numeric dispatch selector');
          assert(!seen.has(selector), `Duplicate numeric dispatch selector ${selector}`);
          seen.add(selector);
          selectors.push({ id: id('selector', property), table: table.id, ...common,
            range: range(property), selector,
            function: functionsByNode.get(property.value).id, fact: 'static',
            semanticStatus: 'listed', reachability: 'unknown' });
        }
      }
    } else if (node.type === 'SwitchStatement') {
      switches.push({ id: id('switch', node), ...common, discriminant: describe(node.discriminant),
        cases: node.cases.map(branch => ({ id: id('switch-case', branch), range: range(branch),
          test: describe(branch.test), default: branch.test === null,
          statements: branch.consequent.map(statement => ({ type: statement.type, range: range(statement) })) })) });
    } else if (node.type === 'Literal' && typeof node.value === 'string') {
      stringLiterals.push({ id: id('string', node), ...common, value: node.value });
    }
    if (node.type === 'MemberExpression' && node.object.type === 'MemberExpression'
        && propertyName(node.object) === 'asm' && propertyName(node) !== null) {
      const name = propertyName(node);
      wasmReferences.push({ id: id('wasm-export-reference', node), ...common,
        export: name, kind: exportKinds.get(name) ?? 'unresolved', expression: describe(node),
        declaredInOriginal: exportKinds.has(name) });
    }
  }
  const memoryAccesses = [], objectLookups = [], identifierReferences = [];
  const tableBindings = new Map(objectTables.filter(table => table.binding?.binding)
    .map(table => [table.binding.binding, table.id]));
  for (const node of nodes) {
    if (node.type === 'Identifier' && !declarations.has(node)) {
      const parent = parents.get(node);
      const propertyKey = parent?.type === 'MemberExpression' && parent.property === node && !parent.computed
        || parent?.type === 'Property' && parent.key === node && !parent.computed;
      const label = (parent?.type === 'BreakStatement' || parent?.type === 'ContinueStatement'
        || parent?.type === 'LabeledStatement') && parent.label === node;
      if (!propertyKey && !label) identifierReferences.push({ id: id('identifier-reference', node),
        range: range(node), owner: owners.get(node), name: node.name, binding: resolve(node) });
    }
    if (node.type !== 'MemberExpression' || node.object.type !== 'Identifier') continue;
    const binding = resolve(node.object), view = heapAliases.get(binding), table = tableBindings.get(binding);
    if (table) objectLookups.push({ id: id('object-lookup', node), range: range(node),
      owner: owners.get(node), table, binding, computed: node.computed, key: describe(node.property),
      parentType: parents.get(node).type, targetCompleteness: 'syntax-only-value-flow-unresolved' });
    if (!view) continue;
    const parent = parents.get(node);
    if (node.computed) {
      const update = parent.type === 'UpdateExpression' && parent.argument === node;
      const assignment = parent.type === 'AssignmentExpression' && parent.left === node;
      memoryAccesses.push({ id: id('heap-access', node), range: range(node), owner: owners.get(node),
        binding, view, access: update || assignment && parent.operator !== '=' ? 'read-write'
          : assignment ? 'write' : 'read', index: describe(node.property),
        aliasCompleteness: false });
    } else if (parent.type === 'CallExpression' && parent.callee === node) {
      memoryAccesses.push({ id: id('heap-method', node), range: range(node), owner: owners.get(node),
        binding, view, access: 'method', method: propertyName(node),
        call: id('call', parent), aliasCompleteness: false });
    }
  }
  const imports = [];
  for (const module of new Set(wasmImports.map(item => item.module))) {
    const required = wasmImports.filter(item => item.module === module), names = new Set(required.map(item => item.name));
    const candidates = objectTables.filter(table => required.every(item =>
      table.properties.some(property => property.key === item.name)));
    for (const table of candidates) imports.push({ module, table: table.id, binding: table.binding,
      exactPropertyNames: table.properties.length === names.size,
      members: required.map(item => {
        const property = table.properties.find(value => value.key === item.name);
        return { originalImport: item.index, name: item.name, property: property.id,
          value: property.value, functionCandidates: property.value.function ? [property.value.function]
            : functionBindings.get(property.value.binding) ?? [] };
      }), targetCompleteness: 'syntax-only-module-instantiation-aliases-unresolved' });
  }
  const counts = { astNodes: nodes.length, scopes: scopes.length, bindings: bindings.length,
    functions: functions.length, calls: calls.length, assignments: assignments.length,
    objectTables: objectTables.length, selectors: selectors.length, switches: switches.length,
    switchCases: switches.reduce((count, value) => count + value.cases.length, 0),
    eventSites: eventSites.length, viewConstructions: viewConstructions.length,
    heapBindings: heapAliases.size, memoryAccesses: memoryAccesses.length,
    wasmReferences: wasmReferences.length, stringLiterals: stringLiterals.length,
    importTables: imports.length, objectLookups: objectLookups.length, identifierReferences: identifierReferences.length };
  return { schema: 'world.client-host-ast/1', build, source: { path: sourcePath,
    bytes: Buffer.byteLength(source), sha256: sha256(Buffer.from(source)) },
    parser: { name: 'acorn', version: acornVersion, ecmaVersion: 2022, sourceType: 'script' },
    counts, scopes: scopes.map(scope => ({ id: scope.id, kind: scope.kind,
      parent: scope.parent?.id ?? null, range: range(scope.node) })),
    bindings, identifierReferences, functions, calls, assignments, objectTables, objectLookups, selectors, switches, eventSites,
    viewConstructions, memoryAccesses, wasmReferences, stringLiterals, imports,
    boundaries: { astSyntaxComplete: true, lexicalDeclarationsIndexed: true, callFeasibilityComplete: false,
      dynamicAliasComplete: false, selectorSemanticsComplete: false, eventRoutesComplete: false,
      memoryAliasComplete: false, semanticAcceptance: false },
    gaps: ['Every syntactic node is parsed, but syntax does not establish host operation semantics or reachability.',
      'Direct candidate function bindings are declaration/assignment references, not time-sensitive reaching definitions.',
      'Lexical names are syntax-scoped; sloppy-script Annex B block-function environment behavior is not a semantic proof.',
      'Dynamic property calls, callback target values, export aliases and module-instantiation aliases remain unresolved.',
      'Heap access records cover direct lexically bound Module.HEAP view aliases; copies, new aliases and host mutation remain open.',
      'Event sites include syntactic event method names and on-property assignments; actual registration, route and order need runtime evidence.',
      'Resources and persistent keys are not inferred from arbitrary strings; literal strings remain source-indexed search inputs.'] };
}

function generatorIdentities() {
  const require = createRequire(import.meta.url);
  const dependencies = [fileURLToPath(import.meta.url), path.join(ROOT, 'tools/client/recovery/inventory.mjs'),
    path.join(ROOT, 'tools/client/recovery/wasm-inventory.mjs'), require.resolve('acorn')];
  return dependencies.map(file => ({ path: path.relative(ROOT, file), sha256: sha256(fs.readFileSync(file)) }));
}

export async function createHostInventory({ build, out }) {
  assert(out, 'An output directory is required');
  const original = loadOriginal(build);
  const inventory = analyzeHostSource(original.js.toString('utf8'), { build: original.build,
    sourcePath: `${original.archive}/client.js`, wasmImports: original.module.imports,
    wasmExports: original.module.exports });
  assert(inventory.counts.functions > 0 && inventory.counts.selectors > 0
    && inventory.counts.importTables > 0 && inventory.counts.heapBindings > 0,
  'Original host inventory lacks required structural families');
  const directory = path.resolve(out);
  fs.mkdirSync(path.dirname(directory), { recursive: true });
  fs.mkdirSync(directory);
  const identity = { schema: 'world.client-host-identity/1', build: original.build,
    originalSha256: original.module.sha256, jsSha256: sha256(original.js),
    manifestSha256: original.manifestSha256, parser: inventory.parser,
    environment: { node: process.version, v8: process.versions.v8, platform: process.platform, architecture: process.arch },
    generators: generatorIdentities(),
    restrictions: { serverRead: false, planRead: false, originalExecution: false, candidateGeneration: false } };
  const files = {};
  for (const [name, document] of [['host.json', inventory], ['identity.json', identity]]) {
    const bytes = Buffer.from(`${JSON.stringify(document, null, 2)}\n`);
    fs.writeFileSync(path.join(directory, name), bytes, { flag: 'wx' });
    files[name] = { bytes: bytes.length, sha256: sha256(bytes) };
  }
  const summary = { schema: 'world.client-host-summary/1', build: original.build,
    originalSha256: original.module.sha256, jsSha256: sha256(original.js),
    counts: inventory.counts, boundaries: inventory.boundaries, files };
  fs.writeFileSync(path.join(directory, 'summary.json'), `${JSON.stringify(summary, null, 2)}\n`, { flag: 'wx' });
  return summary;
}

export function verifyHostInventory(directory, { build = '52618cae' } = {}) {
  directory = path.resolve(directory);
  const summary = JSON.parse(fs.readFileSync(path.join(directory, 'summary.json')));
  assert.equal(summary.schema, 'world.client-host-summary/1', 'Invalid host summary schema');
  assert.deepEqual(Object.keys(summary.files).sort(), ['host.json', 'identity.json'], 'Host artifact denominator mismatch');
  for (const [name, expected] of Object.entries(summary.files)) {
    const bytes = fs.readFileSync(path.join(directory, name));
    assert.equal(bytes.length, expected.bytes, `Host artifact length mismatch: ${name}`);
    assert.equal(sha256(bytes), expected.sha256, `Host artifact digest mismatch: ${name}`);
  }
  const identity = JSON.parse(fs.readFileSync(path.join(directory, 'identity.json')));
  assert.equal(identity.schema, 'world.client-host-identity/1', 'Invalid host identity schema');
  const original = loadOriginal(build);
  assert.equal(summary.build, original.build, 'Host build mismatch');
  assert.equal(summary.originalSha256, original.module.sha256, 'Host Wasm mismatch');
  assert.equal(summary.jsSha256, sha256(original.js), 'Host JS mismatch');
  assert.equal(identity.build, summary.build, 'Host identity build mismatch');
  assert.equal(identity.originalSha256, summary.originalSha256, 'Host identity Wasm mismatch');
  assert.equal(identity.jsSha256, summary.jsSha256, 'Host identity JS mismatch');
  assert.deepEqual(identity.generators, generatorIdentities(), 'Host generator identity drift');
  assert.equal(identity.manifestSha256, original.manifestSha256, 'Host archive manifest drift');
  const actual = analyzeHostSource(original.js.toString('utf8'), { build: original.build,
    sourcePath: `${original.archive}/client.js`, wasmImports: original.module.imports,
    wasmExports: original.module.exports });
  const expected = Buffer.from(`${JSON.stringify(actual, null, 2)}\n`);
  assert.equal(sha256(expected), summary.files['host.json'].sha256, 'Host inventory differs from independently rederived original');
  assert.deepEqual(summary.counts, actual.counts, 'Host summary count drift');
  assert.deepEqual(summary.boundaries, actual.boundaries, 'Host semantic boundary drift');
  return summary;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const options = parseOptions(process.argv.slice(2), ['build', 'out', 'verify'], ['build']);
  if (options.help) console.log('Usage: host-inventory.mjs --build <archived-build> --out <new-directory> | --verify <directory>');
  else {
    assert(Boolean(options.out) !== Boolean(options.verify), 'Exactly one --out or --verify directory is required');
    console.log(JSON.stringify(options.verify ? verifyHostInventory(options.verify, options)
      : await createHostInventory(options), null, 2));
  }
}
