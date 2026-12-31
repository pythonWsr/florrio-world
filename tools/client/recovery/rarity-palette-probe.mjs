import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';

import { addFunctionExports } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = ['client/ui/rarity_palette.cpp'];

function execute(command, args, environment, input) {
  const result = spawnSync(command, args, {
    cwd: root, env: environment, input, encoding: 'utf8',
    maxBuffer: 8 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

export async function probeRarityPalette({
  emscripten = false, sanitize = false,
} = {}) {
  assert(!(emscripten && sanitize));
  const original = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(original), ORIGINAL_SHA);
  const patched = addFunctionExports(original, {
    observe_rarity: 5351, observe_common: 5350,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const imports = {};
  for (const item of WebAssembly.Module.imports(module)) {
    imports[item.module] ??= {};
    imports[item.module][item.name] = () => {
      throw new Error(`Undeclared original import ${item.module}.${item.name}`);
    };
  }
  const { exports: originalRuntime } = await WebAssembly.instantiate(module, imports);
  const descriptor = originalRuntime.Qf(2);
  const output = originalRuntime.Qf(5);
  assert(descriptor > 0 && output > 0);
  const bytes = new Uint8Array(originalRuntime.Nf.buffer);
  const observations = [];
  for (let type = 0; type < 256; ++type) {
    for (let rarity = 0; rarity < 10; ++rarity) {
      bytes[descriptor] = type;
      bytes[descriptor + 1] = rarity;
      bytes.fill(0x7a, output, output + 5);
      originalRuntime.observe_rarity(output + 1, 0, descriptor);
      assert.equal(bytes[output], 0x7a);
      assert.equal(bytes[output + 4], 0x7a);
      observations.push({
        input: { type, rarity },
        expected: Array.from(bytes.subarray(output + 1, output + 4)),
      });
    }
  }
  for (const [first, second] of [[0, 0], [17, 9], [255, 255]]) {
    originalRuntime.observe_common(output + 1, first, second);
    observations.push({
      input: { common: true, ignoredArguments: [first, second] },
      expected: Array.from(bytes.subarray(output + 1, output + 4)),
    });
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-rarity-palette-'));
  try {
    const environment = {
      ...process.env,
      EM_CACHE: process.env.EM_CACHE ?? path.join(root, 'build/client/emscripten-cache'),
      EM_FROZEN_CACHE: '1',
    };
    const compiler = emscripten
      ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++';
    const compilerVersion = execute(compiler, ['--version'], environment);
    const sdk = emscripten
      ? await verifyProbeSdk(compiler, compilerVersion, environment) : undefined;
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(compiler, [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-exceptions', '-fno-rtti', '-Iclient',
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      'tests/client/rarity-palette-probe-driver.cpp', ...sources,
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ], environment);
    const candidates = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], environment,
      observations.map(row => row.input.common ? 256 : row.input.rarity).join('\n') + '\n')
      .trimEnd().split('\n').map(line => JSON.parse(line));
    assert.equal(candidates.length, observations.length);
    const mismatches = [];
    observations.forEach((row, index) => {
      row.candidate = candidates[index];
      row.matches = isDeepStrictEqual(row.expected, row.candidate);
      if (!row.matches) mismatches.push(row);
    });
    return {
      schema: 'client.rarity-palette-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : sanitize ? 'native-sanitized' : 'native',
      compilerVersion, sdk,
      candidateSources: await Promise.all(sources.map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Only the ten declared rarities are compared with the unchanged original providers.',
        'The typed invalid-rarity rejection is a candidate precondition, not an assertion about original out-of-domain reads.',
        'The descriptor type and default-provider arguments are deliberately varied to verify their lack of influence.',
        'No card renderer, page, browser pixels, authorization or server behavior is accepted by this probe.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeRarityPalette({
    emscripten: process.argv.includes('--emscripten'),
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
