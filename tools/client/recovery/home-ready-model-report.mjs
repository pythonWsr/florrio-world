import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { sha256 } from './fixture.mjs';
import {
  homeReadyToggleCases, homeReadyToggleInputLine, probeHomeReadyToggle,
} from './home-ready-toggle-probe.mjs';
import { probeHomeReadyWidget } from './home-ready-widget-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));

function execute(command, arguments_, input = undefined) {
  const result = spawnSync(command, arguments_, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 8 * 1024 * 1024,
  });
  assert.equal(result.status, 0,
    result.stderr || result.error?.message || `${command} exited ${result.status}`);
  assert.equal(result.signal, null);
  assert.equal(result.stderr, '', `${command} emitted diagnostics`);
  return result.stdout;
}

export async function reportHomeReadyModel(nativeBinary, emscriptenScript) {
  const toggles = await probeHomeReadyToggle();
  const gates = await probeHomeReadyWidget();
  const cases = homeReadyToggleCases();
  const toggleInput = `${cases.map(homeReadyToggleInputLine).join('\n')}\n`;
  const gateInput = `${gates.allowed.map(item =>
    `${item.mask} ${['absent', 'before', 'equal', 'after'].indexOf(item.deadline)}`
  ).join('\n')}\n`;
  const runtimes = [];
  for (const runtime of [
    { name: 'native-asan-ubsan', command: nativeBinary, prefix: [] },
    { name: 'emscripten-node', command: process.execPath, prefix: [emscriptenScript] },
  ]) {
    execute(runtime.command, runtime.prefix);
    const observedToggles = execute(runtime.command,
      [...runtime.prefix, 'observe-toggle'], toggleInput).trimEnd().split('\n');
    assert.equal(observedToggles.length, cases.length);
    toggles.observations.forEach((item, index) => {
      assert.equal(item.name, cases[index].name);
      assert.equal(observedToggles[index].trimEnd(), item.value.trimEnd(),
        `${runtime.name}: ${item.name}`);
    });
    const observedGates = execute(runtime.command,
      [...runtime.prefix, 'observe-gates'], gateInput).trimEnd().split('\n');
    assert.equal(observedGates.length, gates.allowed.length);
    gates.allowed.forEach((item, index) => {
      assert.equal(observedGates[index],
        `${item.values.map(Number).join('')} ${Number(gates.visibility[index].visible)}`,
        `${runtime.name}: mask=${item.mask} deadline=${item.deadline}`);
    });
    runtimes.push({
      name: runtime.name,
      coreAssertions: 'passed',
      toggleCases: observedToggles.length,
      toggleResultsSha256: sha256(Buffer.from(observedToggles.join('\n'))),
      gateCases: observedGates.length,
      gateResultsSha256: sha256(Buffer.from(observedGates.join('\n'))),
      diagnostics: [],
    });
  }
  const candidateSources = [];
  for (const source of [
    'client/ui/home_ready.hpp', 'client/ui/home_ready.cpp',
    'client/net/packet_writer.hpp', 'client/net/packet_writer.cpp',
    'tests/client/home-ready-core.test.cpp',
  ]) {
    candidateSources.push({
      path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
    });
  }
  return {
    schema: 'client.home-ready-model-validation/1',
    build: toggles.build,
    originalSha256: toggles.originalSha256,
    jsSha256: toggles.jsSha256,
    transformation: toggles.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    candidateSources,
    compilers: {
      native: execute('c++', ['--version']).trim(),
      emscripten: execute('em++', ['--version']).trim(),
    },
    buildCommands: [
      'c++ -std=c++20 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Wall -Wextra -Werror -Iclient tests/client/home-ready-core.test.cpp client/ui/home_ready.cpp client/net/packet_writer.cpp -o <native-binary>',
      'em++ -std=c++20 -O1 -g -sASSERTIONS=2 -sENVIRONMENT=node -sEXIT_RUNTIME=1 -sALLOW_MEMORY_GROWTH=1 -Wall -Wextra -Werror -Iclient tests/client/home-ready-core.test.cpp client/ui/home_ready.cpp client/net/packet_writer.cpp -o <emscripten-script.js>',
    ],
    runtimes,
    observations: toggles.observations,
    originalHostCalls: toggles.hostCalls,
    result: 'model-differential-passed-not-homepage-accepted',
    limitations: [
      'Original owner, first-view and clock values are isolated fixture inputs.',
      'The native sanitizer result covers this focused model test, not the complete browser runtime.',
      'The Emscripten build runs under Node, not a browser or real service connection.',
      'Rendering, natural pointer or keyboard events, and gameplay entry are outside this report.',
    ],
  };
}

async function main() {
  assert.equal(process.argv.length, 8,
    'Expected --native <binary> --emscripten <script.js> --out <new-file>');
  assert.equal(process.argv[2], '--native');
  assert.equal(process.argv[4], '--emscripten');
  assert.equal(process.argv[6], '--out');
  const result = await reportHomeReadyModel(
    path.resolve(process.argv[3]), path.resolve(process.argv[5]));
  const destination = path.resolve(process.argv[7]);
  await fs.mkdir(path.dirname(destination), { recursive: true });
  await fs.writeFile(destination, `${JSON.stringify(result, null, 2)}\n`, {
    flag: 'wx',
  });
  console.log(`Compared ${result.observations.length} Ready toggle scenarios in both runtimes.`);
}

if (process.argv[1] &&
    await fs.realpath(path.resolve(process.argv[1])).catch(() => undefined) === fileURLToPath(import.meta.url)) {
  await main();
}
