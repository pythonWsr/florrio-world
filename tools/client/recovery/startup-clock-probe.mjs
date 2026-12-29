import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import http from 'node:http';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, JS_SHA, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports, sections } from './original-runner.mjs';
import { Reader } from './wasm-inventory.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const hostInputs = Object.freeze({ firstMs: 1000.125, stepMs: 17.25 });

function bodyHashes(bytes) {
  const section = sections(bytes).find(item => item.id === 10);
  const reader = new Reader(bytes, section.payload, section.end);
  const count = reader.unsigned();
  const hashes = Array.from({ length: count }, () =>
    sha256(reader.take(reader.unsigned())));
  reader.done();
  return hashes;
}

export async function prepareStartupClockProbe() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, { observe_clock_now: 375 });
  const originals = bodyHashes(wasm);
  assert.deepEqual(bodyHashes(patched.bytes), originals);
  return { wasm: patched.bytes, js, transformation: {
    ...patched.transformation,
    originalFunctionBodiesUnchanged: true,
    originalBodyCount: originals.length,
    originalBodyIdentitiesSha256: sha256(Buffer.from(originals.join('\n'))),
  } };
}

export function startupClockHostHtml({ controlled = true } = {}) {
  return `<!doctype html>
<html><head><meta charset="utf-8"><title>Constructor clock observation</title>
<link rel="icon" href="data:,"></head><body><script>
(() => {
  const clockReads = [];
  const events = [];
  const initialMathRandom = Math.random;
  const initialCryptoRandom = crypto.getRandomValues;
  const nativePerformanceNow = performance.now;
  const nativeDateNow = Date.now;
  const nativePerformanceProbeI32 = Number(nativePerformanceNow) | 0;
  let importedRandom;
  let instance;
  let phase = 'host-startup';
  const snapshot = () => {
    const view = new DataView(instance.exports.Nf.buffer);
    return {
      sourceAvailable: view.getUint8(4648912),
      sourceInitialized: view.getUint8(4648913),
      initialSampleInitialized: view.getUint8(4648928),
      initialSample: view.getFloat64(4648920, true),
      constructorReturnedSample: view.getFloat64(5440160, true),
      previousFrameSample: view.getFloat64(5716216, true),
      cachedSampleEnabled: view.getUint8(6236056),
      randomState: view.getUint32(5221884, true),
      randomInitialized: view.getUint8(5221888),
      randomDeviceFlag: view.getUint8(5221881),
    };
  };
  const sample = clock => {
    const value = ${controlled ? `${hostInputs.firstMs} + clockReads.length * ${hostInputs.stepMs}`
      : `(clock === 'Date.now' ? nativeDateNow() : nativePerformanceNow.call(performance))`};
    clockReads.push({ ordinal: clockReads.length + 1, phase, clock, value,
      stack: new Error('clock host sample').stack });
    return value;
  };
  Object.defineProperty(performance, 'now', { configurable: true,
    value() { return sample('performance.now'); } });
  Date.now = () => sample('Date.now');
  const controlledPerformanceProbeI32 = Number(performance.now) | 0;
  const finish = async observation => {
    window.__startupClockObservation = observation;
    await fetch('/observation', { method: 'POST',
      headers: { 'content-type': 'application/json' },
      body: JSON.stringify(observation) });
  };
  window.Module = {
    noInitialRun: true,
    instantiateWasm(imports, receiveInstance) {
      importedRandom = imports.a.Ga;
      WebAssembly.instantiateStreaming(fetch('/client.wasm'), imports).then(result => {
        instance = result.instance;
        events.push({ kind: 'instantiated', state: snapshot(),
          randomImportUnchanged: imports.a.Ga === importedRandom });
        phase = 'original-glue-initialization';
        receiveInstance(instance);
        events.push({ kind: 'receive-instance-returned',
          randomImportUnchanged: imports.a.Ga === importedRandom });
      }).catch(error => finish({ error: String(error.stack || error),
        clockReads, events }));
      return {};
    },
    onRuntimeInitialized() {
      events.push({ kind: 'runtime-initialized', state: snapshot() });
      phase = 'explicit-clock-observer';
      const returned = instance.exports.observe_clock_now();
      events.push({ kind: 'explicit-clock-return', returned, state: snapshot() });
      queueMicrotask(() => finish({
        noInitialRun: Module.noInitialRun,
        calledRun: Module.calledRun,
        clockReads, events,
        controlledClock: ${controlled},
        nativePerformanceProbeI32, controlledPerformanceProbeI32,
        randomSourcesUnchanged: Math.random === initialMathRandom &&
          crypto.getRandomValues === initialCryptoRandom,
        userAgent: navigator.userAgent,
        hardwareConcurrency: navigator.hardwareConcurrency,
      }));
    },
    onAbort(message) { finish({ error: String(message), clockReads, events }); },
  };
  window.addEventListener('error', event =>
    finish({ error: event.message, clockReads, events }), { once: true });
  const script = document.createElement('script');
  script.src = '/client.js';
  document.body.appendChild(script);
})();
</script></body></html>`;
}

export function validateStartupClockObservation(observation) {
  assert.equal(observation.error, undefined, observation.error);
  assert.equal(observation.noInitialRun, true);
  assert.equal(observation.calledRun, true);
  assert.equal(observation.randomSourcesUnchanged, true);
  const before = observation.events.find(item => item.kind === 'instantiated');
  const after = observation.events.find(item => item.kind === 'runtime-initialized');
  const explicit = observation.events.find(item => item.kind === 'explicit-clock-return');
  const received = observation.events.find(item => item.kind === 'receive-instance-returned');
  assert(before && after && explicit && received);
  assert.equal(before.randomImportUnchanged, true);
  assert.equal(received.randomImportUnchanged, true);
  assert.equal(before.state.initialSampleInitialized, 0);
  assert.equal(after.state.initialSampleInitialized, 1);
  assert.equal(after.state.sourceInitialized, 1);
  assert.equal(observation.nativePerformanceProbeI32, 0);
  assert.equal(observation.controlledPerformanceProbeI32, 0);
  assert.equal(after.state.sourceAvailable, 0);
  assert.equal(after.state.cachedSampleEnabled, 0);
  const constructorReads = observation.clockReads.filter(item =>
    item.phase === 'original-glue-initialization' &&
    item.stack.includes('wasm-function[375]'));
  assert.equal(constructorReads.length, 3);
  assert(constructorReads[0].stack.includes('wasm-function[375]'));
  assert(constructorReads[0].stack.includes('wasm-function[1633]'));
  assert(constructorReads[1].stack.includes('wasm-function[375]'));
  assert(constructorReads[1].stack.includes('wasm-function[1633]'));
  assert(constructorReads[2].stack.includes('wasm-function[1633]'));
  assert(constructorReads.every(item => item.clock === 'Date.now'));
  assert.equal(observation.clockReads.filter(item =>
    item.clock === 'performance.now').length, 0);
  assert.equal(after.state.initialSample, constructorReads[0].value);
  assert.equal(after.state.constructorReturnedSample, constructorReads[1].value);
  assert.equal(after.state.previousFrameSample, constructorReads[2].value);
  if (observation.controlledClock) {
    assert.notEqual(after.state.initialSample, after.state.constructorReturnedSample);
    for (const [index, read] of observation.clockReads.entries()) {
      assert.equal(read.ordinal, index + 1);
      assert.equal(read.value, hostInputs.firstMs + index * hostInputs.stepMs);
    }
  }
  assert.equal(explicit.returned, observation.clockReads.at(-1).value);
  assert.equal(explicit.state.initialSample, after.state.initialSample);
  assert.equal(explicit.state.constructorReturnedSample, after.state.constructorReturnedSample);
  assert.equal(explicit.state.previousFrameSample, after.state.previousFrameSample);
  assert.deepEqual(
    [explicit.state.randomState, explicit.state.randomInitialized, explicit.state.randomDeviceFlag],
    [after.state.randomState, after.state.randomInitialized, after.state.randomDeviceFlag]);
  assert.deepEqual(
    [after.state.randomState, after.state.randomInitialized, after.state.randomDeviceFlag],
    [before.state.randomState, before.state.randomInitialized, before.state.randomDeviceFlag]);
  assert.equal(observation.clockReads.filter(item =>
    item.phase === 'explicit-clock-observer').length, 1);
  return { constructorHostSamples: constructorReads.length,
    precedingGlueHostSamples: constructorReads[0].ordinal - 1,
    constructorClockSampleOrdinals: constructorReads.map(item => item.ordinal),
    initialSample: after.state.initialSample,
    firstConstructorReturnedSample: after.state.constructorReturnedSample,
    constructorPreviousFrameSample: after.state.previousFrameSample,
    explicitClockReturnedSample: explicit.returned,
    performanceProbeI32: observation.controlledPerformanceProbeI32,
    selectedHostClock: 'Date.now',
    explicitClockPreservedInitialSample: true,
    randomSourcesAndImportUnchanged: true };
}

export async function serveStartupClockProbe(output, { controlled = true } = {}) {
  const prepared = await prepareStartupClockProbe();
  const html = startupClockHostHtml({ controlled });
  const requests = [];
  let settle;
  const done = new Promise((resolve, reject) => { settle = { resolve, reject }; });
  const server = http.createServer(async (request, response) => {
    requests.push({ method: request.method, url: request.url });
    if (request.method === 'GET' && request.url === '/') {
      response.writeHead(200, { 'content-type': 'text/html' });
      response.end(html);
    } else if (request.method === 'GET' && request.url === '/client.js') {
      response.writeHead(200, { 'content-type': 'text/javascript' });
      response.end(prepared.js);
    } else if (request.method === 'GET' && request.url === '/client.wasm') {
      response.writeHead(200, { 'content-type': 'application/wasm' });
      response.end(prepared.wasm);
    } else if (request.method === 'POST' && request.url === '/observation') {
      try {
        const chunks = [];
        let length = 0;
        for await (const chunk of request) {
          length += chunk.length;
          assert(length <= 1024 * 1024, 'Oversized clock observation');
          chunks.push(chunk);
        }
        const observation = JSON.parse(Buffer.concat(chunks).toString());
        let assertions;
        let validationError;
        try {
          assertions = validateStartupClockObservation(observation);
        } catch (error) {
          validationError = String(error.stack || error);
        }
        const report = {
          schema: 'client.startup-clock-original-glue/1', build: BUILD,
          originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
          transformation: prepared.transformation,
          hostSha256: sha256(html),
          hostInputs: controlled ? hostInputs : { mode: 'native-pass-through' },
          driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
          environment: { node: process.version, platform: process.platform,
            architecture: process.arch, osRelease: os.release(),
            transport: 'owned-unique-loopback-http',
            origin: `http://127.0.0.1:${server.address().port}` },
          mode: 'original-Emscripten-glue-noInitialRun',
          status: validationError ? 'failed' : 'passed',
          assertions, validationError, observation, requests,
          limitations: [
            'The original global constructor executes through unchanged original JS glue with noInitialRun; main and homepage frames do not execute.',
            controlled
              ? 'Only performance.now and Date.now are controlled; the native and controlled performance.now function objects both convert to i32 zero. Math.random, crypto.getRandomValues, all Wasm imports, original function bodies and original data are not replaced or written by the probe.'
              : 'The two clock APIs are pass-through observation wrappers calling their saved native methods without substituting returned time. Both native and wrapped performance.now function objects convert to i32 zero. Math.random, crypto.getRandomValues, all Wasm imports, original function bodies and original data are not replaced or written by the probe.',
            'State addresses are read only in this analysis host, not modeled in recovered runtime source.',
            'No whole-home random-engine ordering, natural wall-clock startup delay, browser pixels, account authorization or complete homepage acceptance is established.',
            'The original glue initializes its filesystem/cache in the unique loopback origin; no production origin or account state is accessed.',
            'This is a local original-artifact runtime observation, not an REA Evidence record.',
          ],
        };
        await fs.mkdir(path.dirname(output), { recursive: true });
        await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
        if (validationError) throw new Error(validationError);
        response.writeHead(200, { 'content-type': 'application/json' });
        response.end('{"stored":true}');
        settle.resolve(report);
      } catch (error) {
        response.writeHead(400, { 'content-type': 'application/json' });
        response.end(JSON.stringify({ error: String(error.stack || error) }));
        settle.reject(error);
      }
    } else {
      response.writeHead(404);
      response.end();
    }
  });
  await new Promise((resolve, reject) => {
    server.once('error', reject);
    server.listen(0, '127.0.0.1', resolve);
  });
  const timeout = setTimeout(() => settle.reject(
    new Error('Clock observation timed out')), 180000);
  console.log(JSON.stringify({ url: `http://127.0.0.1:${server.address().port}/`,
    output, mode: 'original-Emscripten-glue-noInitialRun' }));
  try {
    const report = await done;
    console.log(JSON.stringify({ output, ...report.assertions }));
    return report;
  } finally {
    clearTimeout(timeout);
    await new Promise(resolve => server.close(resolve));
  }
}

if (process.argv[1] &&
    path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  const controlled = args[0] !== '--native';
  if (!controlled) args.shift();
  assert.equal(args.length, 2, 'Expected [--native] --out <new-file>');
  assert.equal(args[0], '--out');
  await serveStartupClockProbe(path.resolve(args[1]), { controlled });
}
