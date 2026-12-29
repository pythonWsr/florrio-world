import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import { test } from 'node:test';
import { fileURLToPath } from 'node:url';

import { sha256 } from '../../tools/client/recovery/fixture.mjs';
import {
  prepareStartupClockProbe,
  startupClockHostHtml,
  validateStartupClockObservation,
} from '../../tools/client/recovery/startup-clock-probe.mjs';

const report = name => new URL(`../../reports/client/${name}`, import.meta.url);
const controlledReport = 'startup-clock-original-glue-20261229-v4.json';
const nativeReport = 'startup-clock-native-glue-20261229-v3.json';

test('constructor clock probe only adds an export to unchanged original bodies', async () => {
  const prepared = await prepareStartupClockProbe();
  assert.equal(prepared.transformation.kind, 'append-function-exports-only');
  assert.equal(prepared.transformation.codeAndDataUnchanged, true);
  assert.equal(prepared.transformation.originalFunctionBodiesUnchanged, true);
  assert.equal(prepared.transformation.originalBodyCount, 7572);
  assert.deepEqual(prepared.transformation.exports, { observe_clock_now: 375 });
  assert.equal(prepared.transformation.originalBodyIdentitiesSha256,
    '62c6e924a57bbefe38813b6c9aed9fbc8b11383742b67035b3564600bdee23ef');
  const source = prepared.js.toString();
  assert(source.includes('4614215:()=>"undefined"!=typeof performance&&performance.now'));
  assert(source.includes('c:Sc,a:Sc'));
  assert(source.includes('function Sc(a,b,c){b=Rc(b,c);return Tc[a].apply(null,b)}'));
  assert(source.includes('kd.unshift(k.asm.Of)'));
});

for (const [name, controlled] of [[controlledReport, true], [nativeReport, false]]) {
  test(`retained original-glue constructor observation passes: ${name}`, async () => {
    const observed = JSON.parse(await fs.readFile(report(name)));
    const prepared = await prepareStartupClockProbe();
    assert.equal(observed.status, 'passed');
    assert.deepEqual(observed.transformation, prepared.transformation);
    assert.equal(observed.hostSha256, sha256(startupClockHostHtml({ controlled })));
    assert.equal(observed.driverSha256, sha256(await fs.readFile(
      fileURLToPath(new URL('../../tools/client/recovery/startup-clock-probe.mjs',
        import.meta.url)))));
    assert.equal(observed.observation.controlledClock, controlled);
    assert.deepEqual(validateStartupClockObservation(observed.observation), observed.assertions);
    assert.equal(observed.assertions.selectedHostClock, 'Date.now');
    assert.deepEqual(observed.assertions.constructorClockSampleOrdinals, [19, 20, 21]);
    assert.deepEqual(observed.requests, [
      { method: 'GET', url: '/' },
      { method: 'GET', url: '/client.js' },
      { method: 'GET', url: '/client.wasm' },
      { method: 'POST', url: '/observation' },
    ]);
    if (controlled) {
      assert.equal(observed.assertions.initialSample, 1310.625);
      assert.equal(observed.assertions.firstConstructorReturnedSample, 1327.875);
      assert.equal(observed.assertions.constructorPreviousFrameSample, 1345.125);
      assert.equal(observed.assertions.explicitClockReturnedSample, 1362.375);
    }
  });
}

test('clock observation rejects conflated origin, return and previous samples', async () => {
  const observed = JSON.parse(await fs.readFile(report(controlledReport))).observation;
  for (const property of ['initialSample', 'constructorReturnedSample', 'previousFrameSample']) {
    const changed = structuredClone(observed);
    changed.events.find(item => item.kind === 'runtime-initialized').state[property] = -1;
    assert.throws(() => validateStartupClockObservation(changed));
  }
  const changedRandom = structuredClone(observed);
  changedRandom.events.find(item => item.kind === 'runtime-initialized').state.randomState = 1;
  assert.throws(() => validateStartupClockObservation(changedRandom));
  const changedSource = structuredClone(observed);
  changedSource.nativePerformanceProbeI32 = 1;
  assert.throws(() => validateStartupClockObservation(changedSource));
});
