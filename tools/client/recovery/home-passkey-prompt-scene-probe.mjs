import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';

import { decodeCanvasCommands } from './canvas-commands.mjs';
import { BUILD, JS_SHA, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { normalizeHomeReadyCommands } from './home-ready-composite-probe.mjs';
import { openHomePasskeyPromptOriginal } from './home-passkey-prompt-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
export const passkeySceneSources = [
  'client/browser/home_passkey_prompt.cpp',
  'client/ui/button.cpp', 'client/ui/checkbox.cpp', 'client/ui/text_document.cpp',
  'client/ui/login_icon_paths.cpp', 'client/render/canvas_commands.cpp',
  'client/render/text_measurement.cpp', 'client/render/vector_icon_path.cpp',
  'client/render/vector_icon_cache.cpp', 'client/render/vector_icon_renderer.cpp',
  'client/input/registry.cpp', 'client/input/rectangle.cpp',
  'client/core/experience.cpp', 'client/core/localization.cpp',
  'client/core/localization_format.cpp', 'client/core/localization_data.cpp',
  'client/core/content_keys.cpp', 'client/core/numeric_format.cpp',
];

export function executePasskey(command, arguments_, input) {
  const result = spawnSync(command, arguments_, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 16 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function doubleBits(value) {
  const bytes = Buffer.alloc(8);
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString(16);
}

function floatFromBits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(Number(value));
  return bytes.readFloatLE();
}

function normalizePromptIcons(commands) {
  const contexts = new Map();
  const context = id => {
    if (!contexts.has(id))
      contexts.set(id, { transform: [1, 0, 0, 1, 0, 0], stack: [] });
    return contexts.get(id);
  };
  const output = [];
  for (const { opcode, operands } of commands) {
    const [id, ...values] = operands;
    const state = context(id);
    if (opcode === 3) state.stack.push([...state.transform]);
    else if (opcode === 4) state.transform = state.stack.pop();
    else if (opcode === 5) state.transform = [1, 0, 0, 1, 0, 0];
    else if (opcode === 6) state.transform = values;
    else if (opcode === 36 && id === 77) {
      output.push({
        kind: 'canvas_composite', transform: [...state.transform],
        geometry: values.slice(1),
      });
    }
  }
  return output;
}

export async function probeHomePasskeyPromptScene() {
  const original = await openHomePasskeyPromptOriginal();
  const cases = [
    ...[1000, 1999.999, 2000, 10999.999, 11000, 12000, 0,
      NaN, -Infinity, Infinity].map(now => ({ now })),
    ...[0, 1, 2, 4, 8, 15, 31, 47].map(facts => ({ now: 12000, facts })),
    ...[1, 2].map(operation => ({ now: 1000, operation })),
    { now: 12000, clip: [10000, 10000, 1, 1] },
    { now: 12000, clip: [-1000, -1000, 2000, 1100] },
    ...[[0, 0, 10, 10], [100, 0, 500, 50], [640, 200, 1000, 800],
      [1000, 1000, 0, 0]].map(constraints => ({ now: 1000, constraints })),
    { start: NaN, now: 1000 },
    { start: Infinity, now: Infinity },
  ].map(item => ({
    start: 1000, facts: 15, operation: 0,
    constraints: [640, 608, 640, 608],
    clip: [-10000, -10000, 20000, 20000], ...item,
  }));
  const expected = cases.map(item => original.draw({
    timerStarted: true, timerStart: item.start, now: item.now,
    capability: Boolean(item.facts & 1),
    profileFresh: Boolean(item.facts & 2),
    accountPresent: Boolean(item.facts & 4),
    level: item.facts & 8 ? 50 : 49,
    profileSuppressesPasskey: Boolean(item.facts & 16),
    operationInFlight: Boolean(item.facts & 32),
    operationMode: item.operation,
    constraints: item.constraints, clip: item.clip,
  }));
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-passkey-scene-'));
  try {
    const executable = path.join(temporary, 'candidate');
    executePasskey(process.env.CXX ?? 'c++', [
      '-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', 'tests/client/home-passkey-prompt-scene-probe-driver.cpp',
      ...passkeySceneSources, '-o', executable,
    ]);
    const input = `${cases.map(item => [
      doubleBits(item.start), doubleBits(item.now), item.facts, item.operation,
      ...item.constraints, ...item.clip,
    ].join(' ')).join('\n')}\n`;
    const lines = executePasskey(executable, [], input).trimEnd().split('\n');
    assert.equal(lines.length, cases.length);
    const mismatches = [];
    const observations = lines.map((line, index) => {
      const fields = line.split(' ');
      assert.equal(fields.length, 10);
      const measured = fields.slice(0, 6).map(floatFromBits);
      const raw = Buffer.from(fields[9], 'hex');
      const commands = decodeCanvasCommands(raw).map(command => ({
        opcode: command.opcode,
        operands: command.operands.map(operand => operand.value),
      }));
      const drawCommands = normalizeHomeReadyCommands(commands);
      const wanted = expected[index];
      const measurementMatches = isDeepStrictEqual(measured, wanted.measured);
      const drawingMatches = isDeepStrictEqual(drawCommands, wanted.drawCommands);
      const icons = normalizePromptIcons(commands);
      const originalIcons = normalizePromptIcons(wanted.commands);
      const iconMatches = isDeepStrictEqual(icons, originalIcons);
      const timerMatches = Boolean(Number(fields[6])) === wanted.timer.started &&
        fields[7] === doubleBits(wanted.timer.start);
      const record = {
        index, input: {
          ...cases[index], startBits: doubleBits(cases[index].start),
          nowBits: doubleBits(cases[index].now),
        },
        measurementMatches, drawingMatches, iconMatches, timerMatches,
        original: {
          measured: wanted.measured, drawCommands: wanted.drawCommands,
          icons: originalIcons,
        },
        candidate: { measured, drawCommands, icons },
        originalCommandsSha256: wanted.commandsSha256,
        candidateCommandsSha256: sha256(raw),
      };
      if (!measurementMatches || !drawingMatches || !iconMatches || !timerMatches)
        mismatches.push(record);
      return record;
    });
    return {
      schema: 'client.home-passkey-prompt-scene-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: original.transformation,
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all(passkeySceneSources.map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'The original constructor is observed outside natural startup.',
        'The host text width is codepoint count * font size * 0.5, not browser font acceptance.',
        'Normalized outlined text, rounded button fills and the icon composite frame are compared.',
        'Passkey path and cached icon raster pixels have separate extraction tests.',
        'No WebAuthn or authentication request is executed.',
        'This is not complete homepage or account-authorization acceptance.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] &&
    path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const report = await probeHomePasskeyPromptScene();
  const output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output,
    `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${report.observations.length} prompt cases; ${report.mismatches.length} mismatches.`);
  if (report.mismatches.length) process.exitCode = 1;
}
