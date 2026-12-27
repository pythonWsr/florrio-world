import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { openCandidate } from './candidate-runner.mjs';
import { webStateInputs, webStateHash } from './web-state-inputs.mjs';

const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const directory = path.dirname(fileURLToPath(import.meta.url));

export async function observeCandidateWebState(candidateDirectory) {
  const fixture = webStateInputs();
  const { manifest, exports: e } = await openCandidate(candidateDirectory);
  assert.equal(manifest.build, fixture.build);
  assert.equal(manifest.maturity, 'subsystem-only');
  const state = e.Qf(20), view = new DataView(e.Nf.buffer), observations = [];
  assert(state > 0);
  try {
    for (const scenario of fixture.scenarios) {
      e.web_render_reset();
      new Uint8Array(e.Nf.buffer).fill(0, state, state + 20);
      view.setUint32(state, scenario.progressBits, true);
      view.setUint32(state + 4, scenario.phaseBits, true);
      const frames = [];
      for (const [frame, input] of scenario.frames.entries()) {
        const result = e.web_render_frame(state, input.dt, scenario.radius, scenario.parentAlpha,
          input.value, Number(scenario.styleVisible), Number(scenario.arriving), ...scenario.rootTranslation);
        assert(result > 0);
        const commandBytes = view.getUint32(result, true), pointer = view.getUint32(result + 4, true);
        assert(pointer + commandBytes <= e.Nf.buffer.byteLength);
        const commands = Buffer.from(new Uint8Array(e.Nf.buffer, pointer, commandBytes));
        frames.push({ frame, input, progressBits: view.getUint32(state, true),
          phaseBits: view.getUint32(state + 4, true), commandBytes,
          commandSha256: hash(commands), commandsHex: commands.toString('hex') });
      }
      observations.push({ id: scenario.id, frames });
    }
  } finally {
    e.web_render_reset();
    e.Pf(state);
  }
  return { schema: 'florr.web-state-candidate/1', role: 'candidate', build: fixture.build,
    candidate: { configuration: manifest.configuration, wasmSha256: manifest.wasm.sha256,
      manifestSha256: hash(await readFile(path.join(candidateDirectory, 'manifest.json'))),
      buildDriver: manifest.buildDriver, inputs: manifest.inputs },
    driverSha256: hash(await readFile(fileURLToPath(import.meta.url))),
    driverDependencies: await Promise.all(['candidate-runner.mjs', 'web-state-inputs.mjs'].map(async name => ({
      path: `tools/client/recovery/${name}`, sha256: hash(await readFile(path.join(directory, name))),
    }))),
    environment: { node: process.version, v8: process.versions.v8, platform: process.platform,
      architecture: process.arch, osRelease: os.release(), endianness: os.endianness() },
    inputFixture: fixture, inputFixtureSha256: webStateHash(fixture), observations, hostCalls: [],
    result: 'captured-not-compared',
    gaps: ['This run receives only external fixture inputs, never original outputs or state.',
      'Prior progress, phase and context are explicit subsystem preconditions.',
      'Reset starts a replay epoch; it does not implement original deletion or native cache destruction.'] };
}

async function main() {
  if (process.argv.length === 3 && process.argv[2] === '--help') {
    console.log('Usage: node tools/client/recovery/web-state-candidate.mjs --candidate <dir> --out <new-dir>');
    return;
  }
  const options = new Map();
  for (let index = 2; index < process.argv.length; ++index) {
    const key = process.argv[index];
    assert(['--candidate', '--out'].includes(key), `Unknown option ${key}`);
    assert(!options.has(key), `Duplicate option ${key}`);
    const value = process.argv[++index];
    assert(value && !value.startsWith('--'), `Missing option value ${key}`);
    options.set(key, value);
  }
  assert(options.has('--candidate') && options.has('--out'), 'Candidate and new output directory are required');
  const out = path.resolve(options.get('--out'));
  await mkdir(path.dirname(out), { recursive: true });
  await mkdir(out);
  const report = await observeCandidateWebState(path.resolve(options.get('--candidate')));
  await writeFile(path.join(out, 'observations.json'), `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Candidate Web states: ${report.observations.length} scenarios; ${out}`);
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try { await main(); }
  catch (error) { console.error(error.stack); process.exitCode = 1; }
}
