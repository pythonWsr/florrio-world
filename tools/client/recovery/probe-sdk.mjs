import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { sha256 } from './fixture.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));

export async function verifyProbeSdk(compiler, compilerVersion, environment) {
  const lockBytes = await fs.readFile(path.join(root, 'client/toolchain-lock.json'));
  const lock = JSON.parse(lockBytes);
  assert(compilerVersion.split('\n')[0].includes(lock.emccVersion),
    `Toolchain drift: expected emcc ${lock.emccVersion}`);
  let compilerPath = compiler;
  if (!path.isAbsolute(compilerPath)) {
    const located = spawnSync('which', [compiler], { encoding: 'utf8' });
    assert.equal(located.status, 0, located.stderr);
    compilerPath = located.stdout.trim();
  }
  const resolvedCompiler = await fs.realpath(compilerPath);
  let sdkRoot = path.resolve(path.dirname(resolvedCompiler), '../libexec');
  try { await fs.access(path.join(sdkRoot, 'em++.py')); }
  catch { sdkRoot = path.dirname(resolvedCompiler); }
  const cacheRoot = path.resolve(environment.EM_CACHE);
  assert(cacheRoot.startsWith(`${sdkRoot}${path.sep}`) ||
    cacheRoot.startsWith(`${root}build${path.sep}`),
  `Emscripten cache must be under the SDK or workspace build tree: ${cacheRoot}`);
  const executables = [];
  for (const [relative, expected] of Object.entries(lock.executables)) {
    const digest = sha256(await fs.readFile(path.join(sdkRoot, relative)));
    assert.equal(digest, expected, `Pinned executable changed: ${relative}`);
    executables.push({ path: relative, sha256: digest });
  }
  return {
    compiler: resolvedCompiler, lockSha256: sha256(lockBytes),
    cache: cacheRoot, frozenCache: environment.EM_FROZEN_CACHE, executables,
  };
}
