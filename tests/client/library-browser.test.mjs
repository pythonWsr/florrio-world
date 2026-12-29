import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { test } from 'node:test';

import { buildLibraryBrowserProbe, probeLibraryBrowser } from '../../tools/client/recovery/library-browser-probe.mjs';

test('official SDL2 browser backend keeps DOM input, DPR, one frame loop, and cleanup bounded', async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-library-browser-'));
  try {
    await buildLibraryBrowserProbe({ out: path.join(directory, 'fixture') });
    const report = await probeLibraryBrowser({ candidate: path.join(directory, 'fixture'),
      out: path.join(directory, 'report') });
    assert.equal(report.reports.length, 3);
    assert.equal(report.homepageAcceptance, false);
    assert.equal(report.productionIntegration, false);
    assert.equal(report.originalApplicationExecuted, false);
    assert.equal(report.status, 'passed');
    for (const item of report.reports) {
      assert.equal(item.disposed.native.wasInit, 0);
      assert(item.focusLost && item.focusGained);
      assert.equal(item.beforeDispose.metrics.maxPending, 1);
      assert.equal(item.cleanupHandlers['sdl-html5'].length, 0);
      assert.equal(item.cleanupHandlers['emscripten-browser'].length, 1);
      assert.equal(item.cleanupHandlers.playwright.length, 6);
      assert.equal(item.cleanupHandlers.unknown.length, 0);
      assert.notEqual(item.pixel.checksum, item.nextPixel.checksum);
    }
  } finally {
    await fs.rm(directory, { recursive: true, force: true });
  }
});
