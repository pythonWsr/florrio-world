import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { addFunctionExports } from './original-runner.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const wasmSha256 = '049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42';
const jsSha256 = 'bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef';
const sha256 = bytes => createHash('sha256').update(bytes).digest('hex');

// Evidence-only locations in the identified frozen artifact.
const original = Object.freeze({
  sceneInitialized: 6243840,
  sceneActive: 6243808,
  sceneOwner: 6241368,
  primaryLatch: 6243800,
  fallbackLatch: 6243801,
  transitionLatch: 6243802,
  warp: 5455692,
  mode: 5650720,
  requestPending: 5650721,
  ownerGeneration: 5650724,
  activeOwner: 5440332,
  operationOwner: 5441732,
  identityInitialized: 5650640,
  oauth2DataPresent: 5650632,
  oauth2LoginPresent: 4655652,
  guestSelected: 4655592,
  loginFlag: 4663825,
  choiceFlag: 6245296,
});

export function fnv1a64(values) {
  let hash = 0xcbf29ce484222325n;
  for (const value of values) {
    hash ^= BigInt(value);
    hash = BigInt.asUintN(64, hash * 0x100000001b3n);
  }
  return hash.toString(16).padStart(16, '0');
}

export async function probeHomeAuthorizationGates() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), wasmSha256);
  assert.equal(sha256(js), jsSha256);
  const patched = addFunctionExports(wasm, {
    observe_home_scene_gate: 891,
    observe_home_category_gate: 664,
    observe_passkey_login_callback: 5333,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const imports = {}, hostCalls = [];
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      hostCalls.push({ module: entry.module, name: entry.name, args });
      throw new Error(`Undeclared authorization-gate import ${entry.module}.${entry.name}(${args})`);
    };
  }
  const exports = (await WebAssembly.instantiate(module, imports)).exports;
  const bytes = new Uint8Array(exports.Nf.buffer);
  const view = new DataView(bytes.buffer);
  const put32 = (at, value) => view.setUint32(at, value >>> 0, true);
  const allocate = size => {
    const pointer = exports.Qf(Math.max(size, 16));
    assert(pointer > 0 && pointer + size <= bytes.length);
    bytes.fill(0, pointer, pointer + size);
    return pointer;
  };
  const owner = allocate(2048);
  const entries = allocate(4);
  const entry = allocate(32);
  const scene = allocate(80);
  const sceneFlags = allocate(16);
  put32(original.sceneOwner, owner);
  put32(owner + 584, entries);
  put32(scene + 64, sceneFlags);
  bytes[original.sceneInitialized] = 1;

  const categories = [0, 1, 2, 3, 255];
  const gateCases = [], gateResults = [];
  for (const sceneActive of [false, true]) {
    bytes[original.sceneActive] = Number(sceneActive);
    for (let mask = 0; mask < 256; ++mask) {
      const flags = bit => Number(Boolean(mask & (1 << bit)));
      const base = sceneActive ? original.primaryLatch : 2432;
      bytes[base] = flags(3);
      bytes[base + 1] = flags(4);
      bytes[base + 2] = flags(0);
      bytes[original.warp] = flags(1);
      bytes[owner + 5] = flags(2);
      put32(owner + 576, flags(5));
      put32(entries, flags(5) ? entry : 0);
      put32(entry + 12, flags(6) ? scene : 0);
      bytes[sceneFlags + 12] = flags(7);
      const sceneGate = exports.observe_home_scene_gate();
      const categoryGates = categories.map(category =>
        exports.observe_home_category_gate(category));
      assert([sceneGate, ...categoryGates].every(value => value === 0 || value === 1));
      const result = [sceneGate, ...categoryGates].reduce(
        (combined, value, bit) => combined | (value << bit), 0);
      gateResults.push(result);
      gateCases.push({ sceneActive, mask, sceneGate, categoryGates });
    }
  }

  const nativeOperationOwner = allocate(24932);
  const physicalOwner = allocate(2048);
  put32(nativeOperationOwner, physicalOwner);
  const callbackOwner = allocate(8);
  const resultOwner = allocate(4);
  const callbackCases = [];
  for (const mode of [0, 1, 2, 3]) {
    for (let mask = 0; mask < 32; ++mask) {
      const result = Boolean(mask & 1);
      const activeOwner = Boolean(mask & 2);
      const current = Boolean(mask & 4);
      const requestPending = Boolean(mask & 8);
      const submitted = Boolean(mask & 16);
      if (mode === 1 && result && activeOwner && current) continue;
      bytes[original.mode] = mode;
      bytes[original.requestPending] = Number(requestPending);
      bytes[original.activeOwner] = Number(activeOwner);
      put32(original.operationOwner, nativeOperationOwner);
      put32(original.ownerGeneration, 7);
      put32(callbackOwner + 4, current ? 7 : 6);
      put32(resultOwner, result ? 1 : 0);
      bytes[nativeOperationOwner + 24900] = Number(submitted);
      bytes[original.identityInitialized] = 1;
      bytes[original.oauth2DataPresent] = 0;
      bytes[original.oauth2LoginPresent] = 0;
      bytes[original.guestSelected] = 1;
      bytes[original.loginFlag] = 1;
      bytes[original.choiceFlag] = 1;
      exports.observe_passkey_login_callback(callbackOwner, resultOwner);
      const observation = {
        mode, result, activeOwner, current, requestPending, submitted,
        nextMode: bytes[original.mode],
        nextRequestPending: bytes[original.requestPending],
        nextSubmitted: bytes[nativeOperationOwner + 24900],
        nextGuest: bytes[original.guestSelected],
        nextLoginFlag: bytes[original.loginFlag],
        nextChoiceFlag: bytes[original.choiceFlag],
      };
      const failedLogin = mode === 1;
      assert.equal(observation.nextMode, failedLogin ? 0 : mode);
      assert.equal(observation.nextRequestPending, 0);
      assert.equal(observation.nextSubmitted, Number(submitted && !(failedLogin && activeOwner)));
      assert.equal(observation.nextGuest, Number(!failedLogin));
      assert.equal(observation.nextLoginFlag, Number(!failedLogin));
      assert.equal(observation.nextChoiceFlag, Number(!failedLogin));
      callbackCases.push(observation);
    }
  }
  assert.equal(hostCalls.length, 0);
  return {
    schema: 'client.home-authorization-gates-probe/1',
    originalSha256: wasmSha256,
    jsSha256,
    transformation: patched.transformation,
    categories,
    gateResultsFnv1a64: fnv1a64(gateResults),
    gateCases,
    callbackCases,
    hostCalls,
    semanticAcceptance: false,
    scope: 'Original f891/f664 snapshot predicates and f5333 ignored/failure/stale transitions only; no credentials, assertion payload, HTTP equivalence, homepage or server acceptance.',
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 || (args.length === 2 && args[0] === '--out' && args[1]),
    'Usage: node tools/client/recovery/home-authorization-gates-probe.mjs [--out report.json]');
  const text = `${JSON.stringify(await probeHomeAuthorizationGates(), null, 2)}\n`;
  if (args.length) {
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, text);
  } else {
    console.log(text);
  }
}
