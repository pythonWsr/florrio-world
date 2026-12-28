import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const hash = bytes => createHash('sha256').update(bytes).digest('hex');

export async function openCandidate(candidateDirectory, imports = {}) {
  const directory = path.resolve(candidateDirectory);
  const manifest = JSON.parse(await fs.readFile(path.join(directory, 'manifest.json'), 'utf8'));
  assert.equal(manifest.schema, 'florr.client-candidate/1');
  const bytes = await fs.readFile(path.join(directory, manifest.wasm.path));
  assert.equal(hash(bytes), manifest.wasm.sha256, 'Candidate Wasm hash mismatch');
  const module = await WebAssembly.compile(bytes);
  const requiredImports = WebAssembly.Module.imports(module);
  let wasi;
  if (requiredImports.some(entry => entry.module === 'wasi_snapshot_preview1')) {
    const { WASI } = await import('node:wasi');
    wasi = new WASI({
      version: 'preview1', args: [], env: {}, preopens: {}, returnOnExit: true,
    });
  }
  const runtimeImports = wasi?.getImportObject() ?? {};
  const bindings = {};
  for (const entry of requiredImports) {
    assert.equal(entry.kind, 'function', 'Unsupported candidate import kind');
    bindings[entry.module] ??= {};
    bindings[entry.module][entry.name] = imports[entry.module]?.[entry.name] ??
      runtimeImports[entry.module]?.[entry.name] ?? (() => {
      throw new Error(`Unexpected candidate host call ${entry.module}.${entry.name}`);
    });
  }
  const instance = await WebAssembly.instantiate(module, bindings);
  if (wasi) {
    // The ABI names memory Nf, and Of owns the one-time reactor initialization.
    wasi.initialize({ exports: {
      memory: instance.exports.Nf, _initialize: instance.exports.Of,
    } });
  } else {
    instance.exports.Of();
  }
  assert.equal(instance.exports.Nf.buffer.byteLength, 4096 * 65536);
  assert.equal(instance.exports.yg.length, 18302);
  return { manifest, module, instance, exports: instance.exports };
}

export function experienceState(exports) {
  const pointer = exports.experience_state();
  const view = new DataView(exports.Nf.buffer, pointer, 24);
  return { totalExperience: view.getBigInt64(0, true).toString(),
    displayedLevel: view.getUint32(8, true), experienceRemainder: view.getBigInt64(16, true).toString() };
}

export async function runCandidateSuite({ fixture, candidateDirectory }) {
  const candidate = await openCandidate(candidateDirectory);
  assert.equal(candidate.manifest.build, fixture.manifest?.build ?? fixture.build, 'Candidate build mismatch');
  const events = fixture.events;
  assert(Array.isArray(events) && events.length > 0, 'Empty candidate suite');
  const observations = [];
  const exports = candidate.exports;
  for (const event of events) {
    assert.equal(event.target, 'experience', `Unsupported candidate target: ${event.target}`);
    assert(['reset', 'update'].includes(event.kind), `Unsupported candidate event: ${event.kind}`);
    const args = event.args;
    assert(args && typeof args.totalExperience === 'string', 'Missing decimal totalExperience');
    if (event.kind === 'reset') {
      assert(Number.isInteger(args.displayedLevel) && args.displayedLevel >= 0 &&
        args.displayedLevel <= 0xffffffff, 'Invalid displayed level');
      assert.equal(typeof args.experienceRemainder, 'string');
      const view = new DataView(exports.Nf.buffer, exports.experience_state(), 24);
      view.setBigInt64(0, BigInt(args.totalExperience), true);
      view.setUint32(8, args.displayedLevel, true);
      view.setBigInt64(16, BigInt(args.experienceRemainder), true);
    } else exports.experience_update(BigInt(args.totalExperience));
    observations.push({ ordinal: event.seq, seq: event.seq, timeUs: event.timeUs, frame: event.frame, phase: event.phase,
      layer: 'state', obligation: `${candidate.manifest.build}/func/2544`,
      kind: 'experience', value: experienceState(exports) });
  }
  return { schema: 'florr.client-execution/1', role: 'candidate', build: candidate.manifest.build,
    candidateSha256: candidate.manifest.wasm.sha256, eventsConsumed: events.length,
    identity: { build: candidate.manifest.build, candidateSha256: candidate.manifest.wasm.sha256,
      configuration: candidate.manifest.configuration, maturity: candidate.manifest.maturity },
    hostCalls: [], observations };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    assert.equal(process.argv.length, 4, 'Usage: candidate-runner.mjs --candidate <directory>');
    assert.equal(process.argv[2], '--candidate');
    let input = '';
    for await (const chunk of process.stdin) input += chunk;
    process.stdout.write(`${JSON.stringify(await runCandidateSuite({
      fixture: JSON.parse(input), candidateDirectory: process.argv[3],
    }))}\n`);
  } catch (error) {
    console.error(error.stack);
    process.exitCode = 1;
  }
}
