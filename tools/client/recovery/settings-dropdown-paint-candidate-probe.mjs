import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';
import { openSettingsDropdownOriginal } from './settings-dropdown-probe.mjs';
import { settingsDropdownSources } from './settings-dropdown-candidate-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/settings-dropdown-paint-driver.cpp';
const keys = ['realm', 'quality', 'language'];
const focusKeys = ['none', 'control', 'scroll', 'scrollFirst', 'scrollSecond'];

function execute(command, arguments_, input) {
  const result = spawnSync(command, arguments_, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 64 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function bits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
}

function firstCommandDifference(expected, candidate) {
  const left = decodeCanvasCommands(Buffer.from(expected, 'hex'));
  const right = decodeCanvasCommands(Buffer.from(candidate, 'hex'));
  const count = Math.max(left.length, right.length);
  for (let index = 0; index < count; ++index) {
    const source = left[index], actual = right[index];
    if (JSON.stringify(source) !== JSON.stringify(actual))
      return { index, expected: source ?? null, candidate: actual ?? null };
  }
  return null;
}

export async function probeSettingsDropdownPaintCandidate() {
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-dropdown-paint-'));
  try {
    const executable = path.join(temporary, 'candidate');
    execute(process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', driver, ...settingsDropdownSources, '-o', executable,
    ]);
    const observations = [], transformations = [];
    for (const textWidthFactor of [0.35, 0.5, 0.9]) {
      const original = await openSettingsDropdownOriginal({ textWidthFactor });
      transformations.push({ textWidthFactor, ...original.transformation });
      const constructed = original.snapshot(), inputs = [], records = [];
      for (const [kind, key] of keys.entries()) {
        const count = constructed[key].options.length;
        for (const selected of [0, 1, count - 1, count, 0xffffffff]) {
          for (const [width, height] of [
            [150, 20], [17, 11.7], [0, 0], [-10, -20], [150, -0],
          ]) {
            for (const transform of [
              [1, 0, 0, 1, 0, 0],
              [0.75, -0.25, 0.4, 1.5, 12.3, -7.7],
              [-1, 0, 0, 2, -10, 5],
            ]) {
              for (const focus of focusKeys) {
                for (const style of [
                  { backgroundVisible: true, fill: [221, 221, 221],
                    stroke: [51, 51, 51], arrow: [0, 0, 0], lineWidth: 3 },
                  { backgroundVisible: false, fill: [45, 122, 211],
                    stroke: [4, 11, 33], arrow: [250, 95, 10], lineWidth: 1.25 },
                ]) {
                  const input = { key, selected, width, height, transform, focus, style };
                  const result = original.drawClosed(input);
                  records.push({ kind: 'closed', input,
                    expected: { commandsHex: result.commandsHex,
                      selected: result.after.selected } });
                  inputs.push([0, kind, selected, focusKeys.indexOf(focus),
                    bits(width), bits(height), ...transform.map(bits),
                    Number(style.backgroundVisible), ...style.fill, ...style.stroke,
                    ...style.arrow, bits(style.lineWidth)].join(' '));
                }
              }
            }
          }
        }
      }
      for (const [kind, key] of keys.entries()) {
        const count = constructed[key].options.length;
        for (const selected of [0, count - 1, count]) {
          for (const limits of [
            [150, 30, 150, 30], [20, 0, 20, 20], [0, 0, 400, 600],
          ]) {
            for (const alignment of [0, 1, 2]) {
              for (const [fillWidth, fitOptions] of [
                [true, false], [false, false], [false, true],
              ]) {
                for (const [clip, clipOrigin] of [
                  [[-10000, -10000, 20000, 20000], [0, 0]],
                  [[50, 0, 25, 25], [0, 0]],
                  [[150, 30, 0, 0], [2.5, -3]],
                ]) {
                  for (const transform of [
                    [1, 0, 0, 1, 0, 0],
                    [0.75, -0.25, 0.4, 1.5, 12.3, -7.7],
                  ]) {
                    for (const focus of ['none', 'control']) {
                      const input = { key, selected, limits, alignment, fillWidth,
                        fitOptions, clip, clipOrigin, transform, focus, height: 20 };
                      const result = original.drawRow(input);
                      records.push({ kind: 'row', input,
                        expected: { commandsHex: result.commandsHex,
                          selected: result.after.selected, anchor: result.anchor } });
                      inputs.push([1, kind, selected, focusKeys.indexOf(focus),
                        Number(fillWidth), Number(fitOptions), alignment, bits(20),
                        ...limits.map(bits), ...clip.map(bits), ...clipOrigin.map(bits),
                        ...transform.map(bits)].join(' '));
                    }
                  }
                }
              }
            }
          }
        }
      }
      const lines = execute(executable, [], `${textWidthFactor}\n${inputs.join('\n')}\n`)
        .trimEnd().split('\n');
      assert.equal(lines.length, records.length);
      for (const [index, line] of lines.entries()) {
        const record = records[index], candidate = JSON.parse(line);
        const matches = isDeepStrictEqual(candidate, record.expected);
        observations.push({ textWidthFactor, ...record, candidate, matches,
          ...(matches ? {} : { firstCommandDifference: firstCommandDifference(
            record.expected.commandsHex, candidate.commandsHex) }) });
      }
    }
    const mismatches = observations.filter(item => !item.matches);
    return {
      schema: 'client.settings-dropdown-paint-candidate-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformations,
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all([
        driver, 'client/ui/settings_dropdown.hpp', 'client/ui/checkbox.hpp',
        ...settingsDropdownSources,
      ].map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      counts: Object.fromEntries(['closed', 'row'].map(kind =>
        [kind, observations.filter(item => item.kind === kind).length])),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Closed paint and row composition only; focus/capture lifetime and popup remain separate owners.',
        'Focus is a typed fact supplied after the unrecovered input-routing prefix.',
        'Full byte streams include declared measurement-surface font commands and cached text widths.',
        'Fixture font widths do not establish browser pixel parity or translated font coverage.',
        'No natural Settings browser path, storage callback, reconnect or server acceptance is claimed.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const report = await probeSettingsDropdownPaintCandidate();
  const output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${report.observations.length} dropdown paint cases; ${report.mismatches.length} mismatches.`);
  if (report.mismatches.length) process.exitCode = 1;
}
