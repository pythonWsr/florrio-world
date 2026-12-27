import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';
import { analyzeHostSource } from './host-inventory.mjs';
import { loadBrowserSample } from './browser-stability.mjs';
import { decodeBrowserMessages, verifySettingsChain } from './browser-settings.mjs';
import { CACHE_NATIVE_DRAINED, ORIGINAL_HOST_HTML, installBrowserFixture } from './browser-original.mjs';
import { BUILD, JS_SHA, ORIGINAL_SHA, canonical, sha256 } from './fixture.mjs';
import { newOutput, options, writeJson, fail } from './replay-cli.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const archive = 'reference/52618cae';
const schema = 'florr.client-settings-natural-entry-preflight/1';
const dependencies = [
  'tools/client/recovery/settings-natural-entry.mjs',
  'tools/client/recovery/host-inventory.mjs',
  'tools/client/recovery/browser-stability.mjs',
  'tools/client/recovery/browser-settings.mjs',
  'tools/client/recovery/browser-original.mjs',
  'tools/client/recovery/fixture.mjs',
  'tools/client/recovery/replay-cli.mjs',
  'tools/client/recovery/decode-browser-messages.py',
  'tools/recording/commands.py',
  'tools/recording/entities.py',
  'tools/recording/profile.py',
  'tools/recording/protocol.py',
  'tools/recording/specification.py',
  'tools/recording/versions.py',
  'data/client.json',
];

function exactKeys(value, required, optional = []) {
  assert(value && typeof value === 'object' && !Array.isArray(value), 'Expected options object');
  for (const key of required) assert(Object.hasOwn(value, key), `Missing ${key}`);
  for (const key of Object.keys(value)) {
    assert([...required, ...optional].includes(key), `Unsupported option ${key}`);
  }
}

async function driverIdentities() {
  const acorn = createRequire(import.meta.url).resolve('acorn');
  const builds = (await fs.readdir(path.join(root, 'protocol/builds')))
    .filter(file => file.endsWith('.json')).sort().map(file => `protocol/builds/${file}`);
  return Promise.all([...dependencies, ...builds].map(file => path.join(root, file)).concat(acorn).map(async file => {
    const bytes = await fs.readFile(file);
    return { path: path.relative(root, file), bytes: bytes.length, sha256: sha256(bytes) };
  }));
}

export async function deriveSettingsHostContract(inputs = {}) {
  exactKeys(inputs, [], ['wasm', 'js']);
  const wasm = inputs.wasm ?? await fs.readFile(path.join(root, archive, 'client.wasm'));
  const js = inputs.js ?? await fs.readFile(path.join(root, archive, 'client.js'));
  assert.equal(sha256(wasm), ORIGINAL_SHA, 'Frozen original Wasm identity mismatch');
  assert.equal(sha256(js), JS_SHA, 'Frozen original JS identity mismatch');
  const module = await WebAssembly.compile(wasm);
  const exports = WebAssembly.Module.exports(module);
  const host = analyzeHostSource(js.toString('utf8'), {
    build: BUILD, sourcePath: `${archive}/client.js`,
    wasmImports: WebAssembly.Module.imports(module), wasmExports: exports,
  });
  const owners = new Map(host.functions.map(fn => [fn.id, fn]));
  assert.equal(host.wasmReferences.length, 50, 'Frozen host reference denominator changed');
  assert(host.wasmReferences.every(row => row.declaredInOriginal));
  const referenced = exports.map(entry => ({
    ...entry,
    references: host.wasmReferences.filter(row => row.export === entry.name)
      .map(row => ({ range: row.range, owner: owners.get(row.owner)?.name ?? null })),
  })).filter(entry => entry.references.length > 0);
  assert.equal(referenced.length, 49, 'Frozen host export denominator changed');
  const main = referenced.find(entry => entry.name === 'ug');
  const stackAlloc = referenced.find(entry => entry.name === 'Bg');
  assert.equal(main.references[0].owner, 'k._main');
  assert.equal(stackAlloc.references[0].owner, 'k.stackAlloc');
  const mainInvocation = host.functions.find(fn => fn.name === 'ji' && fn.range.fileOffset === 34195);
  const startup = host.functions.find(fn => fn.name === 'jd' && fn.range.fileOffset === 34416);
  assert.equal(mainInvocation?.range.sha256,
    'd66a93838fd39533ca5b342d473cb8ec302c37303a25767db91937e8835e818d');
  assert.equal(startup?.range.sha256,
    '8481f0bd45c138fa981a671a7ac274a520d28b84e21baa6294b76330296ace56');
  return {
    build: BUILD, wasm: { path: `${archive}/client.wasm`, bytes: wasm.length, sha256: ORIGINAL_SHA },
    js: { path: `${archive}/client.js`, bytes: js.length, sha256: JS_SHA },
    parser: host.parser, referenceCount: host.wasmReferences.length, referencedExports: referenced,
    startup: {
      mainExport: main.name, stackAllocationExport: stackAlloc.name,
      invokeMain: { name: mainInvocation.name, range: mainInvocation.range },
      run: { name: startup.name, range: startup.range },
      fact: 'Frozen jd conditionally calls ji; ji takes k._main, prepares arguments with Ga (k.stackAlloc), then invokes main. The unchanged wrappers bind those functions to ug and Bg.',
      boundary: 'Static source and export observations, not a candidate browser execution or complete call-feasibility proof.',
    },
  };
}

async function candidateContract(directory, host) {
  const source = await fs.realpath(path.resolve(directory));
  const manifestBytes = await fs.readFile(path.join(source, 'manifest.json'));
  const manifest = JSON.parse(manifestBytes);
  assert.equal(manifest.schema, 'florr.client-candidate/1', 'Invalid candidate schema');
  assert.equal(manifest.build, BUILD, 'Candidate build mismatch');
  assert(['diagnostic', 'release'].includes(manifest.configuration), 'Unsupported candidate configuration');
  assert.equal(manifest.maturity, 'subsystem-only', 'Unsupported candidate maturity claim');
  assert.equal(manifest.originalWasmRequired, false, 'Candidate must be independently compiled');
  assert.equal(manifest.wasm.path, 'client.wasm', 'Unsupported candidate Wasm path');
  const wasmPath = await fs.realpath(path.join(source, manifest.wasm.path));
  assert(wasmPath.startsWith(`${source}${path.sep}`), 'Candidate Wasm symlink escapes build');
  const wasm = await fs.readFile(wasmPath);
  assert.equal(wasm.length, manifest.wasm.bytes, 'Candidate Wasm length mismatch');
  assert.equal(sha256(wasm), manifest.wasm.sha256, 'Candidate Wasm hash mismatch');
  const module = await WebAssembly.compile(wasm);
  const exports = WebAssembly.Module.exports(module), imports = WebAssembly.Module.imports(module);
  assert.deepEqual(exports, manifest.exports, 'Candidate exports mismatch');
  assert.deepEqual(imports, manifest.imports, 'Candidate imports mismatch');
  assert(Array.isArray(manifest.inputs) && manifest.inputs.length > 0, 'Missing candidate source identities');
  const seen = new Set();
  for (const input of manifest.inputs) {
    assert(typeof input.path === 'string' && input.path.startsWith('client/')
      && !input.path.split('/').includes('..'), 'Unsafe candidate source path');
    assert(!seen.has(input.path), 'Duplicate candidate source identity');
    seen.add(input.path);
    const bytes = await fs.readFile(path.join(root, input.path));
    assert.equal(bytes.length, input.bytes, `Candidate source length mismatch: ${input.path}`);
    assert.equal(sha256(bytes), input.sha256, `Candidate source hash mismatch: ${input.path}`);
  }
  for (const file of ['client/host/abi.cpp', 'client/ui/settings.cpp', 'client/ui/settings.hpp',
    'client/input/settings_input.cpp', 'client/input/settings_input.hpp']) {
    assert(seen.has(file), `Missing candidate Settings source identity: ${file}`);
  }
  assert.equal(manifest.buildDriver.path, 'tools/client/recovery/build.mjs');
  assert.equal(sha256(await fs.readFile(path.join(root, manifest.buildDriver.path))),
    manifest.buildDriver.sha256, 'Candidate build driver drift');
  const byName = new Map(exports.map(entry => [entry.name, entry.kind]));
  const missing = host.referencedExports.filter(entry => !byName.has(entry.name));
  const mismatched = host.referencedExports.filter(entry =>
    byName.has(entry.name) && byName.get(entry.name) !== entry.kind);
  return {
    source, manifestSha256: sha256(manifestBytes), configuration: manifest.configuration,
    maturity: manifest.maturity, wasm: manifest.wasm, imports, exports,
    inputs: manifest.inputs, buildDriver: manifest.buildDriver,
    matchingHostExports: host.referencedExports.filter(entry =>
      byName.get(entry.name) === entry.kind).map(entry => entry.name),
    missingHostExports: missing.map(entry => entry.name),
    mismatchedHostExports: mismatched.map(entry => ({
      name: entry.name, original: entry.kind, candidate: byName.get(entry.name),
    })),
    fixtureExports: exports.filter(entry => entry.name.startsWith('settings_')).map(entry => entry.name),
  };
}

async function originalSettingsEvidence(sample) {
  if (!sample) return null;
  const run = await loadBrowserSample(sample, { allowDeclaredSockets: true });
  assert.equal(run.report.driverSha256,
    sha256(await fs.readFile(path.join(root, 'tools/client/recovery/browser-original.mjs'))),
    'Original browser driver drift');
  assert.equal(run.report.hostSha256, sha256(ORIGINAL_HOST_HTML), 'Original browser host drift');
  assert.equal(run.report.instrumentationSha256, sha256(installBrowserFixture.toString()),
    'Original browser instrumentation drift');
  assert.deepEqual(run.report.cacheFixture, CACHE_NATIVE_DRAINED, 'Unsupported original cache domain');
  const decoded = decodeBrowserMessages(run.report, run.observation.state);
  const chain = verifySettingsChain(run.report, run.observation, decoded);
  return {
    source: run.source, reportSha256: run.reportSha256,
    observationFileSha256: run.observationFileSha256,
    observationSha256: run.report.observationSha256, fixtureSha256: run.report.fixtureSha256,
    rgbaSha256: run.report.canvas.rgbaSha256,
    captures: run.report.captures.map(row => ({
      tag: row.tag, pixels: row.pixels, rgbaSha256: row.rgbaSha256,
    })),
    decodedSha256: sha256(canonical(decoded)), chainSha256: sha256(canonical(chain)),
    chain, cache: run.report.cacheFixture, browserVersion: run.report.browserVersion,
    browserExecutableSha256: run.report.browserExecutableSha256,
    hostSha256: run.report.hostSha256, instrumentationSha256: run.report.instrumentationSha256,
    driverSha256: run.report.driverSha256,
    boundary: 'One validated natural original Settings sample with declared synthetic parser-domain responses; no same-scenario O/O stability or candidate comparison is asserted.',
  };
}

export async function auditSettingsNaturalEntry(args) {
  exactKeys(args, ['candidate'], ['sample']);
  assert(typeof args.candidate === 'string' && args.candidate.length > 0, 'Missing candidate directory');
  assert(args.sample === undefined || typeof args.sample === 'string', 'Invalid original sample directory');
  const host = await deriveSettingsHostContract();
  const candidate = await candidateContract(args.candidate, host);
  const original = await originalSettingsEvidence(args.sample);
  const startupMissing = [host.startup.mainExport, host.startup.stackAllocationExport]
    .filter(name => candidate.missingHostExports.includes(name));
  const blockers = [
    ...(startupMissing.length ? [{
      code: 'missing-natural-startup-exports', exports: startupMissing,
      evidence: 'Frozen JS startup/main wrapper chain and actual candidate binary export section.',
    }] : []),
    ...(candidate.missingHostExports.length || candidate.mismatchedHostExports.length ? [{
      code: 'incomplete-unchanged-js-export-surface',
      missing: candidate.missingHostExports, mismatched: candidate.mismatchedHostExports,
      boundary: 'Other syntactic references can be lazy or environment-dependent; absence alone does not establish when each is executed.',
    }] : []),
    { code: 'subsystem-only-build', maturity: candidate.maturity },
    { code: 'candidate-natural-settings-route-unobserved',
      evidence: 'This preflight does not supply a candidate browser startup/frame/input/render/storage runner.' },
    ...(!original ? [{ code: 'original-natural-settings-sample-not-supplied' }] : []),
  ];
  return {
    schema, scope: 'natural-entry-preflight-not-execution', status: 'blocked',
    build: BUILD, naturalCandidateEntry: false, comparisonPerformed: false,
    semanticAcceptance: false, originalHost: host, original, candidate, blockers,
    driverDependencies: await driverIdentities(),
    restrictions: {
      originalMutation: false, candidateInvocation: false, fixtureSettersCalled: false,
      browserLaunch: false, projectServerOracle: false, historicalPlanRead: false,
    },
    refusedSubstitution: {
      availableFixtureExports: candidate.fixtureExports,
      reason: 'Direct settings_* setters, pointer fixtures or flush calls cannot be substituted for unchanged-JS startup and trusted native browser event delivery.',
    },
    remaining: [
      'Restore independently compiled natural startup, native frame/input registration, Settings renderer and storage/network consumers before attempting an O/R browser comparison.',
      'Observe original f426 registration and f1925 generation/reverse traversal during trusted Settings interactions, retaining row transforms and callback ownership without writes or direct callback calls.',
      'Replay the same declared Settings scenario in both clients, first establish same-scenario original O/O stability, then compare native state, commands, effects and pixels.',
    ],
  };
}

export async function writeSettingsNaturalEntry(args) {
  exactKeys(args, ['candidate', 'out'], ['sample']);
  const report = await auditSettingsNaturalEntry({
    candidate: args.candidate, ...(args.sample ? { sample: args.sample } : {}),
  });
  const output = await newOutput(args.out);
  await writeJson(path.join(output, 'report.json'), report);
  return { output, report };
}

export async function verifySettingsNaturalEntry(directory) {
  const bytes = await fs.readFile(path.join(path.resolve(directory), 'report.json'));
  const stored = JSON.parse(bytes);
  assert.equal(stored.schema, schema, 'Invalid Settings natural-entry preflight schema');
  const actual = await auditSettingsNaturalEntry({
    candidate: stored.candidate.source,
    ...(stored.original ? { sample: stored.original.source } : {}),
  });
  assert.equal(canonical(stored), canonical(actual), 'Settings natural-entry preflight drift');
  return actual;
}

if (process.argv[1] &&
    await fs.realpath(path.resolve(process.argv[1])).catch(() => undefined) === fileURLToPath(import.meta.url)) {
  try {
    const args = options({
      candidate: { type: 'string', default: '' }, sample: { type: 'string', default: '' },
      out: { type: 'string', default: '' }, verify: { type: 'string', default: '' },
      'require-natural-entry': { type: 'boolean', default: false },
    }, 'Usage: settings-natural-entry.mjs --candidate <build> [--sample <original-settings-run>] --out <new-dir>\n       settings-natural-entry.mjs --verify <preflight-dir> [--require-natural-entry]\nThis is a fail-closed preflight, not a candidate browser comparison.');
    if (args) {
      assert(args.verify ? !(args.candidate || args.sample || args.out) : args.candidate && args.out,
        'Choose --verify or --candidate/--out, with an optional original --sample');
      const report = args.verify ? await verifySettingsNaturalEntry(args.verify)
        : (await writeSettingsNaturalEntry({
          candidate: args.candidate, out: args.out, ...(args.sample ? { sample: args.sample } : {}),
        })).report;
      console.log(JSON.stringify({
        status: report.status, naturalCandidateEntry: report.naturalCandidateEntry,
        missingHostExports: report.candidate.missingHostExports.length,
        originalSettingsChanges: report.original?.chain.changes.length ?? 0,
      }));
      if (args['require-natural-entry']) {
        assert.fail('Settings natural-entry comparison rejected: the candidate browser route is not established');
      }
    }
  } catch (error) { fail(error); }
}
