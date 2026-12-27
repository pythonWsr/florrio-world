import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import vm from 'node:vm';
import { before, test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { openCandidate, experienceState } from '../../tools/client/recovery/candidate-runner.mjs';
import { openOriginal } from '../../tools/client/recovery/original-runner.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');
let diagnostic;
let release;
before(async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-client-core-'));
  diagnostic = process.env.CLIENT_DIAGNOSTIC_DIRECTORY ?? path.join(directory, 'diagnostic');
  release = process.env.CLIENT_RELEASE_DIRECTORY ?? path.join(directory, 'release');
  if (!process.env.CLIENT_DIAGNOSTIC_DIRECTORY) await buildCandidate({ config: 'diagnostic', out: diagnostic });
  if (!process.env.CLIENT_RELEASE_DIRECTORY) await buildCandidate({ config: 'release', out: release });
});

test('both configurations produce identical bytes in different output directories', async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-client-reproducible-'));
  try {
    for (const [config, previous] of [['diagnostic', diagnostic], ['release', release]]) {
      const next = path.join(directory, config);
      const manifest = await buildCandidate({ config, out: next });
      assert.deepEqual(await fs.readFile(path.join(next, 'client.wasm')),
        await fs.readFile(path.join(previous, 'client.wasm')), `${config} embeds its build directory`);
      assert(manifest.dependencies.some(entry => entry.path.endsWith('.a')),
        'Linked runtime archives must be included in the build identity');
      assert.equal(manifest.buildDriver.path, 'tools/client/recovery/build.mjs');
      assert.equal(manifest.buildDriver.sha256, createHash('sha256')
        .update(await fs.readFile(path.join(root, manifest.buildDriver.path))).digest('hex'));
    }
  } finally {
    await fs.rm(directory, { recursive: true, force: true });
  }
});

test('the client source and build driver compile without the original or server tree', async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-client-independent-'));
  try {
    await fs.cp(path.join(root, 'client'), path.join(directory, 'client'), { recursive: true });
    const driver = path.join(directory, 'tools/client/recovery/build.mjs');
    await fs.mkdir(path.dirname(driver), { recursive: true });
    await fs.copyFile(path.join(root, 'tools/client/recovery/build.mjs'), driver);
    assert.deepEqual((await fs.readdir(directory)).sort(), ['client', 'tools']);
    for (const [config, previous] of [['diagnostic', diagnostic], ['release', release]]) {
      const out = path.join(directory, 'build', config);
      const child = spawnSync(process.execPath, [driver, '--config', config, '--out', out],
        { cwd: directory, encoding: 'utf8', timeout: 60000 });
      assert.equal(child.status, 0, `${child.stdout}\n${child.stderr}`);
      assert.deepEqual(await fs.readFile(path.join(out, 'client.wasm')),
        await fs.readFile(path.join(previous, 'client.wasm')),
        `${config} depends on files outside the isolated client source`);
      const manifest = JSON.parse(await fs.readFile(path.join(out, 'manifest.json'), 'utf8'));
      assert.equal(manifest.originalWasmRequired, false);
      assert(manifest.inputs.every(input => input.path.startsWith('client/')));
    }
  } finally {
    await fs.rm(directory, { recursive: true, force: true });
  }
});

test('strict ABI exposes a fixed memory/table and omits diagnostic exports from release', async () => {
  const d = await openCandidate(diagnostic);
  const r = await openCandidate(release);
  for (const candidate of [d, r]) {
    assert.equal(candidate.exports.Nf.buffer.byteLength, 268435456);
    assert.equal(candidate.exports.yg.length, 18302);
    assert.throws(() => candidate.exports.Nf.grow(1), RangeError);
    assert.throws(() => candidate.exports.yg.grow(1), RangeError);
    const pointer = candidate.exports.Qf(64);
    assert(pointer > 0 && pointer % 8 === 0);
    const text = Buffer.from('host UTF-8: \u4e2d\u6587\0');
    new Uint8Array(candidate.exports.Nf.buffer).set(text, pointer);
    assert.equal(Buffer.from(candidate.exports.Nf.buffer, pointer, text.length).toString(), text.toString());
    candidate.exports.Pf(pointer);
    candidate.exports.Pf(0);
  }
  assert.equal(typeof d.exports.abi_format_year, 'function');
  assert.equal(r.exports.abi_format_year, undefined);
  assert.deepEqual(WebAssembly.Module.imports(r.module), []);
});

test('the unchanged JS strftime import completes a JS-Wasm-JS UTF-8 roundtrip', async () => {
  const bytes = await fs.readFile(path.join(diagnostic, 'client.wasm'));
  const module = new WebAssembly.Module(bytes);
  const originalJs = await fs.readFile(path.join(root, 'reference/52618cae/client.js'));
  assert.equal(createHash('sha256').update(originalJs).digest('hex'),
    'bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef');
  let candidate;
  const context = {
    console, WebAssembly, TextDecoder, TextEncoder, Uint8Array, Uint16Array, Uint32Array,
    Int8Array, Int16Array, Int32Array, Float32Array, Float64Array, ArrayBuffer, DataView,
    URL, setTimeout, clearTimeout, performance,
    navigator: { languages: ['en-US'] },
    window: { addEventListener() {} },
    document: {
      addEventListener() {},
      currentScript: { src: 'http://fixture.invalid/client.js' },
      createElement: () => {
        const canvas = { width: 1, height: 1 };
        return { getContext: () => ({ canvas }) };
      },
    },
    Module: {
      noInitialRun: true, noFSInit: true,
      instantiateWasm(imports, receive) {
        candidate = new WebAssembly.Instance(module, imports);
        receive(candidate);
        return candidate.exports;
      },
    },
  };
  vm.runInNewContext(originalJs.toString(), context, { filename: 'frozen-client.js', timeout: 3000 });
  assert(candidate, 'The original JS did not instantiate the candidate');
  const pointer = candidate.exports.Qf(32);
  assert.equal(candidate.exports.abi_format_year(pointer, 32, 2026), 4);
  assert.equal(Buffer.from(candidate.exports.Nf.buffer, pointer, 5).toString(), '2026\0');
  assert.equal(candidate.exports.abi_format_year(pointer, 2, 2026), 0);
  candidate.exports.Pf(pointer);
});

test('function-table callbacks retain exact arguments and can be released', async () => {
  const candidate = await openCandidate(diagnostic);
  const table = candidate.exports.yg;
  assert.equal(table.get(18301), null);
  table.set(18301, candidate.exports.abi_identity);
  assert.equal(candidate.exports.abi_callback(18301, -2147483648), -2147483648);
  assert.equal(candidate.exports.abi_callback(18301, 2147483647), 2147483647);
  table.set(18301, null);
  assert.throws(() => candidate.exports.abi_callback(18301, 1), WebAssembly.RuntimeError);
});

test('rounding matches original bit patterns including signed zero and non-finite payloads', async () => {
  const original = await openOriginal({ recovery_round: 379, recovery_power: 481 });
  const candidate = await openCandidate(diagnostic);
  const bits = new DataView(new ArrayBuffer(8));
  const raw = value => { bits.setFloat64(0, value, true); return bits.getBigUint64(0, true); };
  const values = [-Infinity, -(2 ** 52), -3.5, -2.5, -1.5, -0.5000000000000001, -0.5,
    -0.49999999999999994, -Number.MIN_VALUE, -0, 0, Number.MIN_VALUE,
    0.49999999999999994, 0.5, 0.5000000000000001, 1.5, 2.5, 3.5, 2 ** 52, Infinity, NaN];
  for (const payload of [0x7ff8000000000001n, 0xfff8000000001234n]) {
    bits.setBigUint64(0, payload, true);
    values.push(bits.getFloat64(0, true));
  }
  for (const value of values) assert.equal(raw(candidate.exports.numeric_round(value)),
    raw(original.instance.exports.recovery_round(value)), `round(${value})`);
  for (let level = 1; level < 200; ++level) {
    const exponent = level * 2 - 1;
    assert.equal(raw(candidate.exports.numeric_power(1.05, exponent)),
      raw(original.instance.exports.recovery_power(1.05, exponent)), `pow at level ${level}`);
  }
});

test('experience changes only its typed state and never calls a host import', async () => {
  const original = await openOriginal();
  const candidate = await openCandidate(diagnostic);
  const memory = new DataView(original.instance.exports.Nf.buffer);
  memory.setBigInt64(5650808, 15n, true);
  memory.setUint32(5662388, 2, true);
  memory.setBigInt64(5662392, 0n, true);
  const before = new Uint8Array(original.instance.exports.Nf.buffer).slice();
  original.instance.exports.recovery_update_experience(10000n);
  const after = new Uint8Array(original.instance.exports.Nf.buffer);
  const permitted = index => (index >= 5650808 && index < 5650816) || (index >= 5662388 && index < 5662400);
  let changes = 0;
  for (let index = 0; index < before.length; ++index) {
    if (before[index] === after[index]) continue;
    ++changes;
    assert(permitted(index), `Unexpected original state write at ${index}`);
  }
  assert(changes > 0);
  assert.deepEqual(original.hostCalls, []);
  candidate.exports.experience_reset(15n, 2, 0n);
  candidate.exports.experience_update(10000n);
  assert.deepEqual(experienceState(candidate.exports), {
    totalExperience: memory.getBigInt64(5650808, true).toString(),
    displayedLevel: memory.getUint32(5662388, true),
    experienceRemainder: memory.getBigInt64(5662392, true).toString(),
  });
});

test('candidate integrity and unsupported build options fail closed', async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-client-corrupt-'));
  const manifest = JSON.parse(await fs.readFile(path.join(release, 'manifest.json'), 'utf8'));
  await fs.writeFile(path.join(directory, 'manifest.json'), JSON.stringify(manifest));
  await fs.writeFile(path.join(directory, 'client.wasm'), Buffer.from([0]));
  await assert.rejects(openCandidate(directory), /hash mismatch/);
  await assert.rejects(buildCandidate({ config: 'fast', out: path.join(directory, 'invalid') }),
    /Unsupported configuration/);
  await assert.rejects(buildCandidate({ config: 'release', out: release }), /EEXIST/);
});
