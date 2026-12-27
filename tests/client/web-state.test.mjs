import assert from 'node:assert/strict';
import { execFile } from 'node:child_process';
import { createHash } from 'node:crypto';
import { copyFile, mkdir, mkdtemp, readFile, rm, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { promisify } from 'node:util';
import { test } from 'node:test';
import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { observeWebState } from '../../tools/client/recovery/web-state-original.mjs';
import { observeCandidateWebState } from '../../tools/client/recovery/web-state-candidate.mjs';
import { compareWebStates, validateWebState } from '../../tools/client/recovery/web-state-compare.mjs';
import {
  expectedWebStatePacket, rederiveOriginalWebStateIdentity,
} from '../../tools/client/recovery/web-state-provenance.mjs';
import { webStateInputs } from '../../tools/client/recovery/web-state-inputs.mjs';

const execute = promisify(execFile);
const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const plain = value => JSON.parse(JSON.stringify(value));

test('Web hidden/prior/special states, byte changes and cache reuse match both independent builds', async () => {
  const directory = await mkdtemp(path.join(tmpdir(), 'client-web-state-'));
  try {
    const original = plain(await observeWebState());
    validateWebState(original, 'original');
    const rederived = rederiveOriginalWebStateIdentity();
    for (const field of ['instrumentation', 'instrumentedSha256', 'unchangedSections', 'originFunctions']) {
      assert.deepEqual(original[field], rederived[field]);
    }
    for (const [index, scenario] of webStateInputs().scenarios.entries()) {
      assert.deepEqual(original.observations[index].frames.map(frame => frame.packetHex),
        scenario.frames.map((_, frame) => expectedWebStatePacket(scenario, frame)));
    }
    for (const mutate of [
      report => { report.instrumentedSha256 = '0'.repeat(64); },
      report => { report.instrumentation.extra = true; },
      report => { report.unchangedSections.forEach(section => { section.sha256 = '0'.repeat(64); }); },
      report => { report.unchangedSections.pop(); },
      report => { report.unchangedSections.push(report.unchangedSections[0]); },
      report => { report.originFunctions.forEach(fn => { fn.fileOffset = 0; fn.bytes = 1; fn.sha256 = '0'.repeat(64); }); },
      report => { report.originFunctions.pop(); },
      report => { report.originFunctions.push(report.originFunctions[0]); },
      report => { report.observations.forEach(scenario => scenario.frames.forEach(frame => { frame.packetHex = '00'; })); },
      report => { report.observations[0].frames[0].packetHex = report.observations[0].frames[1].packetHex; },
      report => { report.driverDependencies = report.driverDependencies.filter(dependency =>
        dependency.path.endsWith('/world-probe.mjs') || dependency.path.endsWith('/web-state-inputs.mjs')); },
      report => { report.driverDependencies.push(report.driverDependencies[0]); },
      report => { report.driverDependencies[0].sha256 = '0'.repeat(64); },
      report => { report.observations[0].imports = []; },
      report => { report.observations[0].imports[0].name = 'a.undeclared'; },
      report => { report.observations[0].imports[0].args.pop(); },
      report => { report.observations[0].imports[0].args[0] = 99; },
      report => { report.observations[0].imports[0].args[1] = null; },
      report => { report.observations[0].imports[0].args[1] = 0xffffffff; },
      report => { report.observations[0].imports[0].extra = true; },
      report => { delete report.result; },
      report => { report.environment.node = 'invented-node'; },
    ]) {
      const changed = structuredClone(original);
      mutate(changed);
      assert.throws(() => validateWebState(changed, 'original'), 'Original provenance mutation must fail');
    }
    for (let run = 0; run < 2; ++run) {
      const out = path.join(directory, `original-${run}`);
      await execute(process.execPath, ['tools/client/recovery/web-state-original.mjs', '--out', out]);
      const repeated = JSON.parse(await readFile(path.join(out, 'observations.json')));
      assert.deepEqual(repeated, original, 'Independent original process changed observations or provenance');
    }
    const allBytes = original.observations.filter(item => item.id.startsWith('all-bytes-'));
    assert.equal(allBytes.length, 4);
    for (const scenario of allBytes) {
      assert.deepEqual(scenario.frames.map(frame => frame.input.value), Array.from({ length: 256 }, (_, i) => i));
    }
    for (const config of ['diagnostic', 'release']) {
      const out = path.join(directory, config);
      await buildCandidate({ config, out });
      const candidate = plain(await observeCandidateWebState(out));
      const binding = { candidateDirectory: out };
      const result = compareWebStates(original, candidate, binding);
      assert.equal(result.equal, true, JSON.stringify(result.firstDifference));
      assert.equal(result.comparedCount, 1235);
      const stateMutation = structuredClone(candidate);
      stateMutation.observations[0].frames[0].phaseBits ^= 1;
      assert.equal(compareWebStates(original, stateMutation, binding).firstDifference.field, 'phaseBits');
      const commandMutation = structuredClone(candidate);
      const frame = commandMutation.observations[0].frames[0];
      const bytes = Buffer.from(frame.commandsHex, 'hex');
      bytes[9] ^= 1;
      frame.commandsHex = bytes.toString('hex');
      frame.commandSha256 = hash(bytes);
      assert.equal(compareWebStates(original, commandMutation, binding).firstDifference.field, 'commands');
      for (const mutate of [
        report => { delete report.environment; },
        report => { delete report.driverSha256; },
        report => { delete report.driverDependencies; },
        report => { delete report.gaps; },
        report => { delete report.result; },
        report => { report.environment.node = 'same-invented-node'; },
        report => { report.observations.pop(); },
        report => { report.observations[0].frames.pop(); },
        report => { delete report.observations[0].frames[0].phaseBits; },
        report => { delete report.observations[0].frames[0].commandSha256; },
      ]) {
        const left = structuredClone(original), right = structuredClone(candidate);
        mutate(left);
        mutate(right);
        assert.throws(() => compareWebStates(left, right, binding), 'The same missing field on both sides must fail');
      }
      for (const mutate of [
        report => { report.candidate.wasmSha256 = '0'.repeat(64); },
        report => { report.candidate.manifestSha256 = '0'.repeat(64); },
        report => { report.candidate.inputs.forEach(input => { input.sha256 = '0'.repeat(64); }); },
        report => { report.candidate.inputs.pop(); },
        report => { report.candidate.buildDriver = { path: 'server/example.cpp', sha256: '0'.repeat(64) }; },
        report => { report.driverDependencies.pop(); },
      ]) {
        const changed = structuredClone(candidate);
        mutate(changed);
        assert.throws(() => validateWebState(changed, 'candidate', binding), 'Candidate provenance mutation must fail');
      }
      assert.throws(() => validateWebState(candidate, 'candidate'), /artifact directory is required/);
      const artifactCopy = path.join(directory, `${config}-artifact-copy`);
      await mkdir(artifactCopy);
      await copyFile(path.join(out, 'client.wasm'), path.join(artifactCopy, 'client.wasm'));
      const manifestBytes = await readFile(path.join(out, 'manifest.json'));
      await writeFile(path.join(artifactCopy, 'manifest.json'), manifestBytes);
      const copiedBinding = { candidateDirectory: artifactCopy };
      validateWebState(candidate, 'candidate', copiedBinding);
      const wasm = await readFile(path.join(artifactCopy, 'client.wasm'));
      wasm[0] ^= 1;
      await writeFile(path.join(artifactCopy, 'client.wasm'), wasm);
      assert.throws(() => validateWebState(candidate, 'candidate', copiedBinding), /Wasm drifted/);
      await copyFile(path.join(out, 'client.wasm'), path.join(artifactCopy, 'client.wasm'));
      const forgedManifest = JSON.parse(manifestBytes);
      forgedManifest.buildDriver.sha256 = '0'.repeat(64);
      await writeFile(path.join(artifactCopy, 'manifest.json'), JSON.stringify(forgedManifest));
      assert.throws(() => validateWebState(candidate, 'candidate', copiedBinding), /build driver drifted/);
      assert.throws(() => validateWebState(candidate, 'unknown'), /role/);
      await assert.rejects(execute(process.execPath,
        ['tools/client/recovery/web-state-candidate.mjs', '--unknown', out]), /Unknown option/);
      await assert.rejects(execute(process.execPath,
        ['tools/client/recovery/web-state-compare.mjs', '--original', 'unused', '--candidate', 'unused',
          '--out', path.join(directory, 'unused')]), /candidate artifacts/);
    }
  } finally {
    await rm(directory, { recursive: true, force: true });
  }
});
