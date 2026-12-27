import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { addFunctionExports, sections } from './original-runner.mjs';
import { openCandidate } from './candidate-runner.mjs';
import { runtimeLayout as layout } from '../runtime-layout.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../../..');
const sha256 = bytes => createHash('sha256').update(bytes).digest('hex');
const originalJsSha = 'bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef';
const environment = { node: process.version, v8: process.versions.v8,
  platform: process.platform, architecture: process.arch, osRelease: os.release(),
  endianness: os.endianness() };
const observedFunctions = [368, 374, 376, 391, 404, 452, 517, 870, 994, 1253, 2548];
const failureModes = ['descriptor', 'holder', 'context', 'scale', 'transform', 'rgb']
  .flatMap(kind => [`${kind}-oob`, `${kind}-overflow`]);
const f32 = value => { const bytes = Buffer.alloc(4); bytes.writeFloatLE(value); return bytes.toString('hex'); };
const f64 = value => { const bytes = Buffer.alloc(8); bytes.writeDoubleLE(value); return bytes.toString('hex'); };
const identityMatrix = [1, 0, 0, 1, 0, 0].map(f32);
const scalar = (value, previous = value, started = 0, active = false) =>
  ({ previous: f64(previous), current: f64(value), started: f64(started), active });

function position({ ready = true, x = 12.25, y = -78.5, angle = 0.25, parent,
  localX = scalar(x), localY = scalar(y), localAngle = scalar(angle), noInheritedAngle = false } = {}) {
  return { ready, world: [x, y, angle].map(f64), localX, localY, localAngle,
    noInheritedAngle, ...(parent ? { parent } : {}) };
}

export function drawCase(name, options = {}) {
  return { name, value: options.value ?? 0, scale: options.scale ?? f32(1),
    repeat: options.repeat ?? 1,
    rgb: options.rgb ?? [23, 127, 251], clock: options.clock ?? f64(1000),
    position: options.position ?? position(),
    context: { id: 0x89abcdef, dirty: false, matrix: identityMatrix,
      cachedMatrix: identityMatrix, compose: false, parentMatrix: identityMatrix,
      grayscale: false, tint: [0, 0, 0], tintStrength: 0, ...options.context },
    ...(options.failure ? { failure: options.failure } : {}) };
}

export function playerRenderCases() {
  const result = [];
  for (const ready of [false, true]) {
    for (const scale of [0.125, 1, Math.PI]) {
      for (const composed of [false, true]) {
        for (let value = 0; value < 256; ++value) {
          result.push(drawCase(`u8-${value}/ready-${ready}/scale-${scale}/composed-${composed}`, {
            value, scale: f32(scale), rgb: [(value * 3) & 255, (value * 5 + 1) & 255, 255 - value],
            position: position({ ready }),
            context: composed ? { dirty: true, compose: true,
              matrix: [1.25, 0.125, -0.5, 0.75, 12, -7].map(f32),
              cachedMatrix: Array(6).fill(f32(0)),
              parentMatrix: [0.5, -0.25, 0.75, 2, -8, 19].map(f32),
              tint: [33, 55, 77], tintStrength: 91 } : {},
          }));
        }
      }
    }
  }
  for (const value of [0, 9, 10, 255]) {
    for (const grayscale of [false, true]) {
      for (const tintStrength of [0, 1, 127, 255]) {
        result.push(drawCase(`color-${value}/${grayscale}/${tintStrength}`, {
          value, rgb: [255, 1, 255], context: { grayscale, tint: [255, 127, 1], tintStrength },
        }));
      }
    }
  }
  for (const [name, scale] of Object.entries({
    'positive-zero': f32(0), 'negative-zero': f32(-0), negative: f32(-2),
    'minimum-subnormal': '01000000', 'negative-subnormal': '01000080',
    'minimum-normal': '00008000', maximum: 'ffff7f7f',
    infinity: f32(Infinity), 'negative-infinity': f32(-Infinity),
    'quiet-nan': '4523c17f',
  })) {
    for (const value of [9, 10]) result.push(drawCase(`scale-boundary/${name}/${value}`, { value, scale }));
  }
  for (const [name, x, y] of [
    ['signed-zero', -0, -0], ['large', 1e300, -1e300],
    ['f32-rounding', 16777217, -16777219], ['infinity', Infinity, -Infinity],
    ['nan', NaN, 13.5],
  ]) {
    result.push(drawCase(`coordinate-boundary/${name}`, { value: 9, position: position({ x, y }) }));
  }
  for (const started of [-1000, 880, 940, 1000, 1001]) {
    for (const angle of [0, Math.PI / 2, -0.123456789]) {
      for (const parentReady of [false, true]) {
        result.push(drawCase(`interpolated/${started}/${angle}/${parentReady}`, {
          value: 10, position: position({ ready: false,
            localX: scalar(13.25, -4.5, started, true),
            localY: scalar(-17.75, 8.5, started, true),
            localAngle: scalar(-3.12, 3.13, started, true),
            parent: position({ ready: parentReady, x: -91.25, y: 123.75, angle }),
          }),
        }));
      }
    }
  }
  result.push(drawCase('dirty-identical-matrix', { context: { dirty: true } }));
  result.push(drawCase('dirty-local-matrix', { context: { dirty: true,
    matrix: [1, -0, 0, 1, 50, -25].map(f32), cachedMatrix: Array(6).fill(f32(0)) } }));
  result.push(drawCase('unready-without-inherited-angle', { position: position({ ready: false,
    noInheritedAngle: true, parent: position({ x: 0.125, y: -0.25, angle: -0.75 }) }) }));
  result.push(drawCase('repeated-unready', { repeat: 2, position: position({ ready: false }) }));
  result.push(drawCase('repeated-dirty-matrix', { repeat: 3, position: position({ ready: false }),
    context: { dirty: true, matrix: [1, 0.25, -0.5, 2, 3, -4].map(f32) } }));
  result.push(drawCase('repeated-filtered-color', { repeat: 4, rgb: [255, 255, 255],
    context: { grayscale: true, tint: [1, 255, 127], tintStrength: 127 } }));
  for (const value of [0x109, 0x10a, -247, -246, 0xffffffff]) {
    result.push(drawCase(`masked-i32/${value}`, { value }));
  }
  for (const failure of failureModes) {
    result.push(drawCase(`failure/${failure}`, { failure, value: 9 }));
  }
  return result;
}

function validateCase(row) {
  assert(row && typeof row.name === 'string' && row.name.length > 0, 'Missing case name');
  assert(Number.isInteger(row.value) && row.value >= -0x80000000 && row.value <= 0xffffffff,
    'Invalid native i32 byte argument');
  assert(Number.isInteger(row.repeat) && row.repeat >= 1 && row.repeat <= 4, 'Invalid repeat count');
  const hex = (value, length) => assert(typeof value === 'string' &&
    new RegExp(`^[0-9a-f]{${length}}$`).test(value), 'Malformed raw numeric input');
  const bytes = value => assert(Array.isArray(value) && value.length === 3 &&
    value.every(byte => Number.isInteger(byte) && byte >= 0 && byte <= 255), 'Invalid RGB bytes');
  const matrix = value => {
    assert(Array.isArray(value) && value.length === 6, 'Invalid affine matrix');
    value.forEach(entry => hex(entry, 8));
  };
  const checkPosition = (value, depth = 0) => {
    assert(depth <= 8 && value && typeof value.ready === 'boolean', 'Invalid transform hierarchy');
    assert(Array.isArray(value.world) && value.world.length === 3, 'Invalid world coordinate');
    value.world.forEach(entry => hex(entry, 16));
    for (const key of ['localX', 'localY', 'localAngle']) {
      const number = value[key];
      assert(number && typeof number.active === 'boolean', 'Invalid interpolation state');
      for (const field of ['previous', 'current', 'started']) hex(number[field], 16);
    }
    assert(typeof value.noInheritedAngle === 'boolean');
    if (value.parent) checkPosition(value.parent, depth + 1);
  };
  hex(row.scale, 8); hex(row.clock, 16); bytes(row.rgb); checkPosition(row.position);
  const context = row.context;
  assert(context && Number.isInteger(context.id) && context.id >= 0 && context.id <= 0xffffffff);
  for (const flag of ['dirty', 'compose', 'grayscale']) assert.equal(typeof context[flag], 'boolean');
  for (const key of ['matrix', 'cachedMatrix', 'parentMatrix']) matrix(context[key]);
  bytes(context.tint);
  assert(Number.isInteger(context.tintStrength) && context.tintStrength >= 0 && context.tintStrength <= 255);
  if (row.failure) assert(failureModes.includes(row.failure), 'Unknown failure mode');
}

function readLeb(bytes, cursor) {
  let value = 0;
  for (let shift = 0; shift < 35; shift += 7) {
    assert(cursor.at < bytes.length);
    const byte = bytes[cursor.at++];
    value += (byte & 127) * 2 ** shift;
    if (!(byte & 128)) return value;
  }
  throw new Error('Oversized Wasm integer');
}

async function originalModule() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, layout.source)),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), layout.wasmSha256, 'Frozen original Wasm identity');
  assert.equal(sha256(js), originalJsSha, 'Frozen original JS identity');
  const patched = addFunctionExports(wasm, { observe_player_byte_render: 870 });
  const module = await WebAssembly.compile(patched.bytes);
  const count = WebAssembly.Module.imports(module).filter(entry => entry.kind === 'function').length;
  const code = sections(wasm).find(section => section.id === 10), cursor = { at: code.payload };
  const bodies = readLeb(wasm, cursor), originFunctions = [];
  for (let index = count; index < count + bodies; ++index) {
    const length = readLeb(wasm, cursor);
    if (observedFunctions.includes(index)) originFunctions.push({ function: index,
      fileOffset: cursor.at, bytes: length, sha256: sha256(wasm.subarray(cursor.at, cursor.at + length)) });
    cursor.at += length;
  }
  assert.equal(cursor.at, code.end);
  assert.equal(originFunctions.length, observedFunctions.length);
  assert.deepEqual(originFunctions.find(entry => entry.function === 870), {
    function: 870, fileOffset: 630400, bytes: 468,
    sha256: '3ba4e3208cc019c87c894ab4b6a0942490e7d69825c764cf5f8388d7dce6fc2f',
  });
  return { module, transformation: patched.transformation, originFunctions };
}

export function memoryDriver(exports, original) {
  const view = new DataView(exports.Nf.buffer);
  const heap = new Uint8Array(exports.Nf.buffer);
  const alloc = size => {
    const address = exports.Qf(size);
    assert(address > 0 && address + size <= heap.length, 'Allocation failed');
    heap.fill(0, address, address + size);
    return address;
  };
  const descriptor = alloc(8), holder = alloc(4), context = alloc(256), scale = alloc(4);
  const rootState = alloc(65536), rgb = alloc(4) + 1;
  const transforms = Array.from({ length: 9 }, () => ({ entity: alloc(408), transform: alloc(408) }));
  const commandBuffer = original ? alloc(1 << 20) : 0;
  const put = (at, value) => view.setUint32(at, value >>> 0, true);
  const raw = (at, hex) => heap.set(Buffer.from(hex, 'hex'), at);
  const hex = (at, count) => Buffer.from(heap.subarray(at, at + count)).toString('hex');
  const setPosition = (value, depth = 0) => {
    const item = transforms[depth];
    heap.fill(0, item.entity, item.entity + 408);
    heap.fill(0, item.transform, item.transform + 408);
    put(item.entity, rootState);
    put(item.entity + 84, item.transform);
    put(item.transform, item.entity);
    view.setUint8(item.transform + 352, Number(value.ready));
    for (let index = 0; index < 3; ++index) raw(item.transform + 360 + index * 8, value.world[index]);
    for (const [key, offset] of [['localX', 64], ['localY', 96], ['localAngle', 128]]) {
      const number = value[key];
      raw(item.transform + offset, number.previous);
      raw(item.transform + offset + 8, number.current);
      raw(item.transform + offset + 16, number.started);
      view.setUint8(item.transform + offset + 24, Number(number.active));
    }
    put(item.transform + 384, Number(value.noInheritedAngle));
    if (value.parent) {
      const parent = setPosition(value.parent, depth + 1);
      view.setUint8(item.entity + 60, 4);
      put(item.entity + 136, parent.entity);
    }
    return item;
  };
  return {
    execute(row, { reset = true } = {}) {
      validateCase(row);
      heap.fill(0, context, context + 256);
      const state = row.context;
      for (const [key, offset] of [['matrix', 0], ['cachedMatrix', 24], ['parentMatrix', 104]]) {
        state[key].forEach((value, index) => raw(context + offset + index * 4, value));
      }
      view.setUint8(context + 48, Number(state.dirty));
      view.setUint8(context + 144, Number(state.compose));
      view.setUint8(context + 192, Number(state.grayscale));
      heap.set(state.tint, context + 216);
      view.setUint8(context + 219, state.tintStrength);
      view.setUint8(context + 76, 93);
      put(context + 228, state.id);
      put(descriptor, holder); put(holder, context); put(descriptor + 4, scale);
      raw(scale, row.scale); heap.set(row.rgb, rgb);
      const child = setPosition(row.position);
      const clock = Buffer.from(row.clock, 'hex').readDoubleLE();
      if (original) {
        if (reset) put(layout.globals.canvasCommandBytes, 0);
        put(4648940, 0); put(4648948, 1 << 20);
        put(layout.globals.canvasCommands, commandBuffer);
        view.setUint8(4648928, 1); view.setFloat64(4648920, clock, true);
        view.setUint8(6236056, 1); view.setFloat64(6236048, clock, true);
      } else {
        if (reset) exports.player_render_reset();
        exports.player_render_set_clock(clock);
      }
      let descriptorArgument = descriptor, transformArgument = child.transform, rgbArgument = rgb;
      if (row.failure === 'descriptor-oob') descriptorArgument = heap.length - 3;
      if (row.failure === 'holder-oob') put(descriptor, heap.length - 3);
      if (row.failure === 'context-oob') put(holder, heap.length - 230);
      if (row.failure === 'scale-oob') put(descriptor + 4, heap.length - 3);
      if (row.failure === 'transform-oob') transformArgument = heap.length - 352;
      if (row.failure === 'rgb-oob') rgbArgument = heap.length - 2;
      if (row.failure === 'descriptor-overflow') descriptorArgument = 0xfffffffe;
      if (row.failure === 'holder-overflow') put(descriptor, 0xfffffffe);
      if (row.failure === 'context-overflow') put(holder, 0xfffffffe);
      if (row.failure === 'scale-overflow') put(descriptor + 4, 0xfffffffe);
      if (row.failure === 'transform-overflow') transformArgument = 0xfffffffe;
      if (row.failure === 'rgb-overflow') rgbArgument = 0xfffffffe;
      let trap = false;
      try {
        const render = original ? exports.observe_player_byte_render : exports.player_byte_render;
        for (let repeat = 0; repeat < row.repeat; ++repeat) {
          render(descriptorArgument, transformArgument, row.value, rgbArgument);
        }
      } catch (error) {
        if (!(error instanceof WebAssembly.RuntimeError)) throw error;
        trap = true;
      }
      const bytes = original ? view.getUint32(layout.globals.canvasCommandBytes, true)
        : exports.player_render_command_bytes();
      const commandsAt = original ? commandBuffer : exports.player_render_commands();
      assert(bytes <= 1 << 20, 'Command buffer exceeded the declared subsystem bound');
      const commands = Buffer.from(heap.subarray(commandsAt, commandsAt + bytes));
      return { name: row.name, input: row, trap, commandBytes: bytes,
        commandsHex: commands.toString('hex'), commandSha256: sha256(commands),
        state: { ready: view.getUint8(child.transform + 352), world: hex(child.transform + 360, 24),
          matrixDirty: view.getUint8(context + 48), cachedMatrix: hex(context + 24, 24),
          fillColor: hex(context + 64, 3), fillDirty: view.getUint8(context + 76),
          parent: row.position.parent ? { ready: view.getUint8(transforms[1].transform + 352),
            world: hex(transforms[1].transform + 360, 24) } : null } };
    },
  };
}

async function provenance() {
  const dependencies = ['tools/client/recovery/original-runner.mjs',
    'tools/client/recovery/candidate-runner.mjs', 'tools/client/recovery/fixture.mjs',
    'tools/client/runtime-layout.mjs'];
  return { environment, driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    driverDependencies: await Promise.all(dependencies.map(async source => ({ path: source,
      sha256: sha256(await fs.readFile(path.join(root, source))) }))) };
}

export async function probePlayerRender({ cases = playerRenderCases() } = {}) {
  assert(Array.isArray(cases) && cases.length > 0, 'No render cases');
  const original = await originalModule();
  const imports = {}, hostCalls = [];
  for (const entry of WebAssembly.Module.imports(original.module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      hostCalls.push({ name: `${entry.module}.${entry.name}`, args });
      throw new Error(`Undeclared original host import ${entry.module}.${entry.name}`);
    };
  }
  const instance = await WebAssembly.instantiate(original.module, imports);
  const driver = memoryDriver(instance.exports, true);
  const observations = cases.map(row => driver.execute(row));
  assert.equal(hostCalls.length, 0);
  return { schema: 'client.player-render-observation/1', role: 'original',
    build: layout.buildHash, originalSha256: layout.wasmSha256, originalJsSha256: originalJsSha,
    source: layout.source, mode: 'original-isolated-function', function: 870,
    ...await provenance(), transformation: original.transformation,
    originFunctions: original.originFunctions, observations, hostCalls,
    result: 'observed-not-accepted',
    preconditions: ['Descriptor, context and transform objects are externally prepared native layouts.',
      'Unready transforms have no root/view interpolation offset or dynamic list binding.',
      'An initialized fixed external millisecond clock and preallocated native command buffer are supplied.'],
    gaps: ['The natural f1568 -> f2242 -> f870 frame routes, viewpoint and lifecycle remain unverified.',
      'The wider f452/f2548 root, view and list-binding mechanisms are not implemented.',
      'Original JS interpretation, rendered pixels and complete P2 acceptance are not claimed.'] };
}

export async function comparePlayerRender({ candidateDirectory, original } = {}) {
  assert(candidateDirectory, 'A candidate directory is required');
  original ??= await probePlayerRender();
  assert.equal(original.role, 'original');
  assert.equal(original.build, layout.buildHash);
  assert.equal(original.originalSha256, layout.wasmSha256);
  assert.equal(original.originalJsSha256, originalJsSha);
  assert.equal(original.function, 870);
  assert(original.transformation.codeAndDataUnchanged);
  const candidate = await openCandidate(candidateDirectory);
  assert.equal(candidate.manifest.build, layout.buildHash);
  for (const name of ['player_byte_render', 'player_render_reset', 'player_render_commands',
    'player_render_command_bytes', 'player_render_set_clock']) {
    assert.equal(typeof candidate.exports[name], 'function', `Missing renderer API ${name}`);
  }
  const driver = memoryDriver(candidate.exports, false);
  const observations = original.observations.map(row => driver.execute(row.input));
  const mismatches = [];
  for (let index = 0; index < observations.length; ++index) {
    const left = original.observations[index], right = observations[index];
    for (const field of ['trap', 'commandBytes', 'commandsHex', 'state']) {
      if (JSON.stringify(left[field]) !== JSON.stringify(right[field])) {
        mismatches.push({ index, name: left.name, field, original: left[field], candidate: right[field] });
      }
    }
  }
  return { schema: 'client.player-render-comparison/1', build: layout.buildHash,
    mode: 'isolated-function-native-command-bytes', configuration: candidate.manifest.configuration,
    candidateSha256: candidate.manifest.wasm.sha256,
    candidateManifestSha256: sha256(await fs.readFile(path.join(candidateDirectory, 'manifest.json'))),
    ...await provenance(), compared: observations.length, mismatches, observations,
    result: mismatches.length === 0 ? 'compared-not-accepted' : 'different',
    gaps: original.gaps };
}

async function main() {
  const args = process.argv.slice(2), options = {};
  if (args.length === 1 && args[0] === '--help') {
    console.log('Usage: player-render-probe.mjs --out <new-directory> [--candidate <directory>]');
    return;
  }
  for (let index = 0; index < args.length; index += 2) {
    assert(['--out', '--candidate'].includes(args[index]), `Unsupported option ${args[index]}`);
    assert(args[index + 1] && !args[index + 1].startsWith('--'), 'Missing option value');
    const key = args[index].slice(2);
    assert(!Object.hasOwn(options, key), `Duplicate option ${args[index]}`);
    options[key] = args[index + 1];
  }
  assert(options.out, 'An output directory is required');
  const out = path.resolve(options.out);
  await fs.mkdir(path.dirname(out), { recursive: true });
  await fs.mkdir(out, { recursive: false });
  const original = await probePlayerRender();
  await fs.writeFile(path.join(out, 'original.json'), `${JSON.stringify(original, null, 2)}\n`, { flag: 'wx' });
  let comparison;
  if (options.candidate) {
    comparison = await comparePlayerRender({ candidateDirectory: path.resolve(options.candidate), original });
    await fs.writeFile(path.join(out, 'comparison.json'), `${JSON.stringify(comparison, null, 2)}\n`, { flag: 'wx' });
    if (comparison.mismatches.length) process.exitCode = 1;
  }
  console.log(`Observed ${original.observations.length} original f870 cases${comparison ?
    `; ${comparison.mismatches.length} candidate differences` : ''}.`);
}

if (process.argv[1] &&
    await fs.realpath(path.resolve(process.argv[1])).catch(() => undefined) === fileURLToPath(import.meta.url)) {
  main().catch(error => { console.error(error.stack); process.exitCode = 1; });
}
