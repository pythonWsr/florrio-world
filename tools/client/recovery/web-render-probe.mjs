import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { openCandidate } from './candidate-runner.mjs';
import { parseRootTranslation, webRenderInputs, webInputHash } from './web-render-inputs.mjs';

const hash = bytes => createHash('sha256').update(bytes).digest('hex');
const root = fileURLToPath(new URL('../../../', import.meta.url));

export async function probeCandidateWeb({ candidateDirectory, rootTranslation = [0, 0] }) {
  const fixture = webRenderInputs(rootTranslation);
  const { manifest, exports: e } = await openCandidate(candidateDirectory);
  assert.equal(manifest.build, fixture.build, 'Wrong candidate build');
  assert.equal(manifest.maturity, 'subsystem-only', 'Unrecognised candidate boundary');
  const state = e.Qf(20), view = new DataView(e.Nf.buffer), observations = [];
  assert(state > 0, 'Candidate animation allocation failed');
  try {
    for (const { id, ...scenario } of fixture.scenarios) {
      new Uint8Array(e.Nf.buffer).fill(0, state, state + 20);
      e.web_render_reset();
      const frames = [];
      for (const [frame, dt] of scenario.schedule.entries()) {
        const result = e.web_render_frame(state, dt, fixture.radius, fixture.parentAlpha,
          scenario.value, Number(fixture.styleVisible), Number(scenario.arriving), ...fixture.rootTranslation);
        assert(result > 0, 'Candidate command result is null');
        const length = view.getUint32(result, true), pointer = view.getUint32(result + 4, true);
        assert(pointer + length <= e.Nf.buffer.byteLength, 'Candidate command buffer outside memory');
        const commands = Buffer.from(new Uint8Array(e.Nf.buffer, pointer, length));
        frames.push({ frame, dt, progressBits: view.getUint32(state, true),
          progress: view.getFloat32(state, true), commandBytes: commands.length,
          commandSha256: hash(commands), commandsHex: commands.toString('hex') });
      }
      observations.push({ ...scenario, preconditions: { styleVisible: fixture.styleVisible,
        clockMilliseconds: 1000, rootTranslation: fixture.rootTranslation }, frames });
    }
  } finally {
    e.web_render_reset();
    e.Pf(state);
  }
  return {
    schema: 'florr.web-render-candidate/1', mode: 'candidate-subsystem', build: fixture.build,
    candidate: { configuration: manifest.configuration, wasmSha256: manifest.wasm.sha256,
      manifestSha256: hash(await readFile(path.join(candidateDirectory, 'manifest.json'))),
      buildDriver: manifest.buildDriver, inputs: manifest.inputs },
    inputFixture: fixture, inputFixtureSha256: webInputHash(fixture),
    driverSha256: hash(await readFile(fileURLToPath(import.meta.url))),
    driverDependencies: await Promise.all(['candidate-runner.mjs', 'web-render-inputs.mjs'].map(async file => ({
      path: `tools/client/recovery/${file}`, sha256: hash(await readFile(path.join(root,
        'tools/client/recovery', file))),
    }))),
    environment: { node: process.version, v8: process.versions.v8, platform: process.platform,
      architecture: process.arch, osRelease: os.release(), endianness: os.endianness() },
    observations, hostCalls: [], result: 'captured-not-compared',
    gaps: ['The unit-axis context is supplied, not produced by natural world entry.',
      'Only the declared Web variant, initial state and cache lifetime are exercised.',
      'No original output, original Wasm or original observer is an input to this candidate run.'],
  };
}

async function main() {
  const args = process.argv.slice(2);
  if (args.length === 1 && args[0] === '--help') {
    console.log('Usage: node tools/client/recovery/web-render-probe.mjs --candidate <dir> --out <new-dir> [--root-translation X,Y]');
    return;
  }
  const options = new Map();
  for (let index = 0; index < args.length; ++index) {
    const key = args[index];
    assert(['--candidate', '--out', '--root-translation'].includes(key), `Unknown option ${key}`);
    assert(!options.has(key), `Duplicate option ${key}`);
    const value = args[++index];
    assert(value && !value.startsWith('--'), `Missing option value ${key}`);
    options.set(key, value);
  }
  assert(options.has('--candidate') && options.has('--out'), 'Candidate and new output directory are required');
  const rootTranslation = options.has('--root-translation')
    ? parseRootTranslation(options.get('--root-translation')) : [0, 0];
  const out = path.resolve(options.get('--out'));
  await mkdir(path.dirname(out), { recursive: true });
  await mkdir(out, { recursive: false });
  const report = await probeCandidateWeb({ candidateDirectory: path.resolve(options.get('--candidate')),
    rootTranslation });
  await writeFile(path.join(out, 'observations.json'), `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Candidate Web: ${report.observations.length} scenarios; ${report.candidate.configuration}; ${out}`);
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try { await main(); }
  catch (error) { console.error(error.stack); process.exitCode = 1; }
}
