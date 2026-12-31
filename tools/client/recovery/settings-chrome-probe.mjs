import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';
import { normalizeHomeReadyCommands } from './home-ready-composite-probe.mjs';
import { openSettingsWrapperOriginal } from './settings-wrapper-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
export const settingsChromeSources = [
  'client/ui/settings_chrome.cpp', 'client/ui/button.cpp',
  'client/ui/checkbox.cpp', 'client/render/canvas_commands.cpp',
  'client/render/close_icon.cpp',
  'client/render/text_measurement.cpp', 'client/render/vector_icon_path.cpp',
  'client/input/registry.cpp', 'client/input/rectangle.cpp',
];

export function executeSettingsChrome(command, arguments_, input) {
  const result = spawnSync(command, arguments_, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 32 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function floatFromBits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(Number(value));
  return bytes.readFloatLE();
}

export function normalizeSettingsChromeResources(
  commands, surface = 77, paths = new Map(),
) {
  const contexts = new Map(), output = [];
  const context = id => {
    if (!contexts.has(id)) contexts.set(id, {
      transform: [1, 0, 0, 1, 0, 0], fill: [0, 0, 0], alpha: 1, saved: [],
    });
    return contexts.get(id);
  };
  for (const { opcode, operands } of commands) {
    const [id, ...values] = operands, state = context(id);
    if (opcode === 3) state.saved.push({
      transform: [...state.transform], fill: [...state.fill], alpha: state.alpha,
    });
    else if (opcode === 4) Object.assign(state, state.saved.pop());
    else if (opcode === 5) state.transform = [1, 0, 0, 1, 0, 0];
    else if (opcode === 6) state.transform = values;
    else if (opcode === 21) state.fill = values;
    else if (opcode === 25) state.alpha = values[0];
    else if (opcode === 61) paths.set(id, []);
    else if ([63, 64, 68, 70].includes(opcode))
      paths.get(id).push({ opcode, values });
    else if (opcode === 10 && id === surface) {
      assert(paths.has(values[0]));
      output.push({ kind: 'path_fill', transform: [...state.transform],
        fill: [...state.fill], alpha: state.alpha, rule: values[1],
        geometry: paths.get(values[0]) });
    } else if (opcode === 19 && id === surface)
      output.push({ kind: 'rect_fill', transform: [...state.transform],
        fill: [...state.fill], alpha: state.alpha, rect: values });
  }
  return output;
}

export async function probeSettingsChrome() {
  const cases = [];
  const full = [-10000, -10000, 20000, 20000];
  for (const touch of [false, true]) {
    for (const limits of [
      [640, 608, 640, 608], [1280, 655, 1280, 655], [844, 390, 844, 390],
      [100, 20, 100, 20], [0, 0, 0, 0], [10, 0, 1000, 1000],
      [100, 0, 500, 50], [1000, 1000, 0, 0], [8, 20, 20, 40],
    ]) for (const selected of [0, 1, 2, 3])
      cases.push({ touch, limits, selected, clip: full });
    for (const clip of [
      [10000, 10000, 1, 1], [-1000, -1000, 2000, 1020],
      [-1000, 54, 2000, 20], [200, 0, 1, 55], [0, 103.6, 1000, 0],
    ]) cases.push({ touch, limits: [640, 608, 640, 608], selected: 2, clip });
  }
  const labels = ['Settings', 'Game', 'Graphics', 'Controls', 'Credits'];
  const original = await openSettingsWrapperOriginal();
  const expected = cases.map(item =>
    original.draw({ ...item, headerOnly: true }));
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-chrome-'));
  try {
    const executable = path.join(temporary, 'candidate');
    executeSettingsChrome(process.env.CXX ?? 'c++', [
      '-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', 'tests/client/settings-chrome-probe-driver.cpp',
      ...settingsChromeSources, '-o', executable,
    ]);
    const input = `${cases.map(item => [
      ...item.limits, Number(item.touch), item.selected, ...item.clip,
      ...labels.map(label => JSON.stringify(label)),
    ].join(' ')).join('\n')}\n`;
    const lines = executeSettingsChrome(executable, [], input).trimEnd().split('\n');
    assert.equal(lines.length, cases.length);
    const mismatches = [];
    const originalPaths = new Map();
    const observations = lines.map((line, index) => {
      const fields = line.split(' ');
      assert.equal(fields.length, 7);
      const measured = fields.slice(0, 6).map(floatFromBits);
      const raw = Buffer.from(fields[6], 'hex');
      const commands = decodeCanvasCommands(raw).map(command => ({
        opcode: command.opcode,
        operands: command.operands.map(operand => operand.value),
      }));
      const originalDraw = normalizeHomeReadyCommands(expected[index].commands);
      const candidateDraw = normalizeHomeReadyCommands(commands);
      const originalResources =
        normalizeSettingsChromeResources(expected[index].commands, 77, originalPaths);
      const candidateResources = normalizeSettingsChromeResources(commands);
      const measurementMatches = isDeepStrictEqual(measured, expected[index].measured);
      const drawingMatches = isDeepStrictEqual(originalDraw, candidateDraw);
      const resourcesMatch = isDeepStrictEqual(originalResources, candidateResources);
      const record = {
        input: cases[index], measurementMatches, drawingMatches, resourcesMatch,
        original: {
          measured: expected[index].measured, drawCommands: originalDraw,
          resources: originalResources,
        },
        candidate: {
          measured, drawCommands: candidateDraw, resources: candidateResources,
        },
        originalCommandsSha256: expected[index].commandsSha256,
        candidateCommandsSha256: sha256(raw),
      };
      if (!measurementMatches || !drawingMatches || !resourcesMatch)
        mismatches.push({ index, ...record });
      return record;
    });
    return {
      schema: 'client.settings-chrome-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: original.transformation,
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all(settingsChromeSources.map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Shared title/close/tabs only; selected page content and outer wrapper excluded.',
        'Explicit original descriptor construction, not natural Settings entry.',
        'Half-font-size-per-codepoint text widths, not browser font/pixel acceptance.',
        'No scrolling, expanded dropdown, full focus or Settings persistence acceptance.',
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
  const report = await probeSettingsChrome();
  const output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${report.observations.length} Settings chrome cases; ${report.mismatches.length} mismatches.`);
  if (report.mismatches.length) process.exitCode = 1;
}
