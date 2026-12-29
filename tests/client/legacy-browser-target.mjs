import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import path from 'node:path';

export function legacyBrowserTarget(configuration, env = process.env) {
  const variable = `CLIENT_LEGACY_BROWSER_${configuration.toUpperCase()}_DIRECTORY`;
  const directory = env[variable];
  return {
    directory,
    options: {
      skip: directory ? false :
        `Isolated legacy /1 heap bridge: set ${variable} to an independently retained legacy fixture. Current /2 browser acceptance does not cover this contract.`,
    },
  };
}

export async function assertLegacyBrowserTarget(directory, configuration) {
  const manifest = JSON.parse(
    await readFile(path.join(directory, 'manifest.json'), 'utf8'));
  assert.equal(manifest.schema, 'florr.client-browser-candidate/1',
    'Legacy bridge tests require an explicit /1 fixture, not the clean /2 browser target');
  assert.equal(manifest.configuration, configuration);
  return manifest;
}
