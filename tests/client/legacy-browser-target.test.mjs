import assert from 'node:assert/strict';
import { mkdtemp, rm, writeFile } from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import test from 'node:test';

import {
  assertLegacyBrowserTarget,
  legacyBrowserTarget,
} from './legacy-browser-target.mjs';

test('legacy bridges never fall back to the current browser fixture', () => {
  const target = legacyBrowserTarget('diagnostic', {
    CLIENT_BROWSER_DIAGNOSTIC_DIRECTORY: '/current/browser',
  });
  assert.equal(target.directory, undefined);
  assert.match(target.options.skip, /CLIENT_LEGACY_BROWSER_DIAGNOSTIC_DIRECTORY/);
  assert.match(target.options.skip, /Current \/2 browser acceptance does not cover/);
  const explicit = legacyBrowserTarget('release', {
    CLIENT_LEGACY_BROWSER_RELEASE_DIRECTORY: '/retained/legacy',
  });
  assert.equal(explicit.directory, '/retained/legacy');
  assert.equal(explicit.options.skip, false);
});

test('an explicitly supplied clean browser target cannot satisfy a legacy bridge test', async () => {
  const directory = await mkdtemp(path.join(os.tmpdir(), 'florr-legacy-target-test-'));
  try {
    await writeFile(path.join(directory, 'manifest.json'), JSON.stringify({
      schema: 'florr.client-browser-candidate/2', configuration: 'diagnostic',
    }));
    await assert.rejects(assertLegacyBrowserTarget(directory, 'diagnostic'),
      /Legacy bridge tests require an explicit \/1 fixture/);
    await writeFile(path.join(directory, 'manifest.json'), JSON.stringify({
      schema: 'florr.client-browser-candidate/1', configuration: 'diagnostic',
    }));
    assert.equal((await assertLegacyBrowserTarget(directory, 'diagnostic')).configuration,
      'diagnostic');
    await assert.rejects(assertLegacyBrowserTarget(directory, 'release'),
      /diagnostic/);
  } finally {
    await rm(directory, { recursive: true, force: true });
  }
});
