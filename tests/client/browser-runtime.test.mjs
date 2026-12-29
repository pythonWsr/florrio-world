import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import test from 'node:test';
import { pathToFileURL } from 'node:url';

import { buildCandidate } from '../../tools/client/recovery/build.mjs';

for (const configuration of ['diagnostic', 'release']) {
  await test(`${configuration} clean Emscripten runtime uses owned embind applications and typed text callbacks`, async () => {
    let directory = process.env[`CLIENT_BROWSER_${configuration.toUpperCase()}_DIRECTORY`];
    let temporary;
    if (!directory) {
      temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-browser-runtime-'));
      directory = path.join(temporary, configuration);
      await buildCandidate({ config: configuration, runtime: 'browser', out: directory });
    }
    try {
      const manifest = JSON.parse(
        await fs.readFile(path.join(directory, 'manifest.json'), 'utf8'));
      assert.equal(manifest.schema, 'florr.client-browser-candidate/2');
      const createRuntime = (await import(
        pathToFileURL(path.join(directory, 'client.mjs')).href)).default;
      let initialized = 0;
      const runtime = await createRuntime({
        wasmBinary: await fs.readFile(path.join(directory, 'client.wasm')),
        onRuntimeInitialized() { ++initialized; },
      });
      assert.equal(initialized, 1);
      for (const legacy of ['_malloc', '_free', '_client_text_set',
        '_client_runtime_reset', '_client_keyboard_dispatch']) {
        assert.equal(runtime[legacy], undefined, legacy);
      }
      assert.deepEqual(manifest.runtime.memoryViews, []);
      const firstFrames = [];
      const secondFrames = [];
      const first = runtime.createHomeApplication(bytes => {
        assert(bytes instanceof Uint8Array);
        firstFrames.push(bytes.slice());
      });
      const second = runtime.createHomeApplication(bytes => {
        assert(bytes instanceof Uint8Array);
        secondFrames.push(bytes.slice());
      });
      const clocked = runtime.createHomeApplication(() => {});
      const widths = [];
      const bounds = [];
      try {
        assert.equal(first.start(0, 0), false);
        assert.equal(first.setTextHost(undefined, () => undefined), false);
        assert.equal(first.setTextHost(() => 1, undefined), false);
        assert.equal(first.setTextHost((text, size) => {
          assert.equal(typeof text, 'string');
          assert.equal(size, Math.fround(size));
          widths.push({ text, size });
          return text.length * size + 0.123456789;
        }, size => {
          bounds.push(size);
          return { top: -size - 0.25, bottom: size * 0.2 + 0.125 };
        }), true);
        first.configureBrowser('en-US', false, false, true);
        first.resize(1280, 720, runtime.UiDevice.desktop);
        const firstSample = 100.123456789;
        assert.equal(first.start(firstSample - 16, firstSample), true);
        const initial = first.snapshot();
        assert.equal(initial.sampleMs, firstSample);
        assert.equal(initial.titleFontSize, 80);
        assert.equal(initial.loginButtons, 4);
        assert(initial.loginWidth > 150);
        assert.equal(firstFrames.length, 1);
        assert(firstFrames[0].byteLength > 0);
        assert(widths.some(({ text, size }) => text === 'florr.io' && size === 80));
        assert(widths.some(({ text }) => text === 'Sign in with Passkey'));
        assert(bounds.includes(80));
        const measuredTitles = widths.filter(({ text }) => text === 'florr.io').length;
        const retainedFrame = firstFrames[0].slice();
        assert.equal(first.frame(firstSample + 16), true);
        assert.equal(firstFrames.length, 2);
        assert.deepEqual(firstFrames[0], retainedFrame);
        assert(widths.filter(({ text }) => text === 'florr.io').length > measuredTitles);
        assert.equal(first.setTextHost(() => 0, () => undefined), false);

        assert.equal(second.snapshot().initialized, false);
        assert.equal(second.setTextHost((text, size) => text.length * size * 0.5,
          () => undefined), true);
        second.configureBrowser('en-US', true, true, false);
        second.resize(2532, 1170, runtime.UiDevice.phone);
        assert.equal(second.start(0, 16), true);
        assert.equal(second.snapshot().titleFontSize, 60);
        assert.equal(second.snapshot().loginButtons, 3);
        assert.equal(secondFrames.length, 1);
        assert.equal(first.snapshot().pixelWidth, 1280);
        assert.equal(first.snapshot().titleFontSize, 80);
        second.dispose();
        assert.equal(second.frame(32), false);
        assert.equal(first.frame(firstSample + 32), true);

        assert.equal(clocked.setTextHost((text, size) => text.length * size * 0.5,
          () => undefined), true);
        assert.equal(clocked.setClockHost(undefined, false), false);
        let renderNow = 2000.125;
        let clockReads = 0;
        assert.equal(clocked.setClockHost(() => {
          ++clockReads;
          return renderNow;
        }, false), true);
        assert.equal(clockReads, 2);
        assert.equal(clocked.snapshot().clockOriginMs, renderNow);
        assert.equal(clocked.snapshot().clockSourcePreferred, false);
        clocked.resize(1280, 720, runtime.UiDevice.desktop);
        assert.equal(clocked.start(20, 36), true);
        assert.equal(clocked.snapshot().sampleMs, 36);
        assert.equal(clocked.snapshot().renderSampleMs, renderNow);
        assert.equal(clockReads, 3);
        assert.equal(clocked.setClockHost(() => 0, false), false);
        renderNow = 2016.375;
        assert.equal(clocked.frame(52), true);
        assert.equal(clocked.snapshot().sampleMs, 52);
        assert.equal(clocked.snapshot().renderSampleMs, renderNow);
        assert.equal(clockReads, 4);
        clocked.dispose();
        assert.equal(clocked.frame(68), false);
        assert.equal(clockReads, 4);
      } finally {
        first.dispose();
        second.dispose();
        clocked.dispose();
        first.delete();
        second.delete();
        clocked.delete();
      }
    } finally {
      if (temporary) await fs.rm(temporary, { recursive: true, force: true });
    }
  });
}
