import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { openSettingsDropdownOriginal } from './settings-dropdown-probe.mjs';
import { settingsDropdownSources } from './settings-dropdown-candidate-probe.mjs';
import { sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/settings-dropdown-control-driver.cpp';
const focuses = ['none', 'control', 'scroll', 'scrollFirst', 'scrollSecond', 'external'];
const keys = ['realm', 'quality', 'language'];

function execute(command, args, input) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
    maxBuffer: 32 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function probeSettingsDropdownControl({ emscripten = false, sanitize = false } = {}) {
  assert(!(emscripten && sanitize));
  const original = await openSettingsDropdownOriginal();
  const observations = [], input = [];
  for (const [kind, key] of keys.entries())
    for (const focus of focuses)
      for (const hoverInitialized of [false, true])
        for (const expanded of [false, true])
          for (const [primaryPressed, keyboardPressed, newTouch] of [
            [false, false, false], [true, false, false],
            [false, true, false], [false, false, true],
          ])
            for (const current of [false, true])
              for (const order of [
                [], ['control'], ['control', 'external'],
                ['external', 'control', 'scroll', 'scrollSecond'],
                ['scrollSecond', 'control', 'control', 'external'],
              ]) {
                const fixture = { hover: 1, hoverInitialized, expanded,
                  primaryPressed, keyboardPressed, newTouch, current, order };
                const observed = original.drawClosed({
                  key, selected: 0, focus, controlFixture: fixture,
                }).controlAfter;
                const expected = [observed.selected, observed.hover,
                  Number(observed.hoverInitialized), Number(observed.expanded),
                  focuses.indexOf(observed.focus)];
                input.push([kind, 0, fixture.hover, Number(hoverInitialized),
                  Number(expanded), Number(primaryPressed), Number(keyboardPressed),
                  Number(current), Number(newTouch), focuses.indexOf(focus),
                  order.length, ...order.map(item => focuses.indexOf(item))].join(' '));
                observations.push({ key, focus, fixture, expected });
              }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-dropdown-control-'));
  try {
    const compiler = emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++';
    const version = execute(compiler, ['--version']);
    const sdk = emscripten ? await verifyProbeSdk(compiler, version, {
      ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache'),
    }) : null;
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(compiler, ['-std=c++20', sanitize ? '-O1' : '-O2',
      '-Wall', '-Wextra', '-Werror', '-fno-fast-math', '-ffp-contract=off',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-Iclient', driver, ...settingsDropdownSources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable]);
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], input.join('\n') + '\n')
      .trim().split('\n').map(line => line.trim().split(' ').map(Number));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, observation] of observations.entries()) {
      observation.candidate = output[index];
      if (!isDeepStrictEqual(observation.expected, output[index])) mismatches.push(observation);
    }
    return {
      schema: 'client.settings-dropdown-control-differential/1',
      transformation: original.transformation,
      runtime: emscripten ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      compiler: { command: compiler, version: version.trim(), sdk },
      candidateSources: await Promise.all([
        driver, ...settingsDropdownSources, 'client/ui/settings_dropdown.hpp',
        'client/input/registry.hpp', fileURLToPath(import.meta.url),
      ].map(async file => ({ path: path.relative(root, path.resolve(root, file)),
        sha256: sha256(await fs.readFile(path.resolve(root, file))) }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Only the non-text dropdown control consumer is compared, not complete homepage traversal.',
        'Frame flags, contacts, generations and previous-registration order are explicit fixtures.',
        'The original whole closed-control renderer executes; drawing has a separate retained differential.',
        'Dynamic capability callbacks that mutate focus remain outside the typed static-capability boundary.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeSettingsDropdownControl({
    emscripten: process.argv.includes('--emscripten'),
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`${report.observations.length} controls; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
