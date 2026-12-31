import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { openSettingsDropdownOriginal } from './settings-dropdown-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
export const settingsDropdownSources = [
  'client/ui/settings_dropdown.cpp', 'client/render/text_measurement.cpp',
  'client/ui/checkbox.cpp', 'client/render/canvas_commands.cpp',
  'client/input/registry.cpp', 'client/input/rectangle.cpp',
  'client/ui/settings_scroll.cpp', 'client/ui/settings_scrollbars.cpp',
  'client/ui/settings_scroll_input.cpp',
  'client/ui/viewport.cpp',
];
const driver = 'tests/client/settings-dropdown-candidate-driver.cpp';
const keys = ['realm', 'quality', 'language'];
const focusKeys = ['none', 'control', 'scroll', 'scrollFirst', 'scrollSecond'];

function execute(command, arguments_, input) {
  const result = spawnSync(command, arguments_, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 32 * 1024 * 1024,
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

function floatFromBits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(Number(value));
  return bytes.readFloatLE();
}

function safeNumbers(value) {
  if (typeof value === 'number' && !Number.isFinite(value))
    return Number.isNaN(value) ? 'NaN' : value > 0 ? 'Infinity' : '-Infinity';
  if (Object.is(value, -0)) return '-0';
  if (Array.isArray(value)) return value.map(safeNumbers);
  if (value && typeof value === 'object')
    return Object.fromEntries(Object.entries(value).map(
      ([key, item]) => [key, safeNumbers(item)]));
  return value;
}

function parseMeasurement(line) {
  const fields = line.trim().split(' ').map(floatFromBits);
  assert.equal(fields.length, 40);
  return {
    size: fields.slice(0, 6), remaining: fields.slice(6, 10),
    cells: Array.from({ length: 3 }, (_, index) => ({
      constraints: fields.slice(10 + index * 10, 14 + index * 10),
      size: fields.slice(14 + index * 10, 20 + index * 10),
    })),
  };
}

export async function probeSettingsDropdownCandidate() {
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-dropdown-'));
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
      const constructed = original.snapshot();
      const records = [], input = [];
      for (const [kind, key] of keys.entries()) {
        input.push(`0 ${kind}`);
        records.push({ kind: 'construction', key, expected: constructed[key] });
      }
      for (const [kind, key] of keys.entries()) {
        const count = constructed[key].options.length;
        for (const limits of [
          [0, 0, 400, 600], [400, 0, 400, 600], [20, 0, 20, 20],
          [-10, -0, 5, -1], [10.5, 1, 700.25, 12],
          [Infinity, 0, Infinity, 600], [NaN, 0, 400, 600],
        ]) {
          for (const mode of ['fill', 'selected', 'all']) {
            for (const height of [0, -0, -20, 11.7, 20, 40, NaN, Infinity]) {
              for (const selected of [0, 1, count - 1, count, 0xffffffff]) {
                const item = { key, selected, fillWidth: mode === 'fill',
                  fitOptions: mode === 'all', limits, height };
                const expected = original.measure(item);
                input.push([1, kind, selected, Number(item.fillWidth),
                  Number(item.fitOptions), bits(height), ...limits.map(bits)].join(' '));
                records.push({ kind: 'measure', key, input: item,
                  expected: { size: expected.size, remaining: expected.remaining,
                    cells: expected.cells } });
              }
            }
          }
        }
        for (const focus of focusKeys) {
          const expected = original.releaseFocus({ key, focus });
          input.push(`3 ${kind} ${focusKeys.indexOf(focus)}`);
          records.push({ kind: 'focus-release', key, input: { focus },
            expected: expected.after === 0 ? 0 : focusKeys.indexOf(focus) });
          for (const selected of [0, count - 1, count, 0xffffffff]) {
            for (const hover of [0, count - 1, count, 0xffffffff]) {
              for (const hoverInitialized of [false, true]) {
                for (const [up, down] of [
                  [false, false], [true, false], [false, true], [true, true],
                ]) {
                  const item = { key, selected, hover, focus, hoverInitialized, up, down };
                  const expected = original.drawPopup(item);
                  input.push([2, kind, selected, hover, Number(hoverInitialized),
                    focusKeys.indexOf(focus), Number(up), Number(down)].join(' '));
                  records.push({ kind: 'keyboard', key, input: item,
                    expected: { selected: expected.after.selected,
                      hover: expected.after.hover,
                      hoverInitialized: expected.after.hoverInitialized,
                      active: expected.after.focus !== 0 } });
                }
              }
            }
          }
        }
      }
      const lines = execute(executable, [], `${textWidthFactor}\n${input.join('\n')}\n`)
        .trimEnd().split('\n');
      assert.equal(lines.length, records.length);
      for (const [index, line] of lines.entries()) {
        const record = records[index];
        let candidate;
        if (record.kind === 'construction') candidate = JSON.parse(line);
        else if (record.kind === 'measure') candidate = parseMeasurement(line);
        else if (record.kind === 'focus-release') candidate = Number(line.trim());
        else {
          const fields = line.trim().split(' ').map(Number);
          assert.equal(fields.length, 4);
          candidate = { selected: fields[0], hover: fields[1],
            hoverInitialized: Boolean(fields[2]), active: Boolean(fields[3]) };
        }
        observations.push({ textWidthFactor, ...record, candidate,
          matches: isDeepStrictEqual(candidate, record.expected) });
      }
    }
    const mismatches = observations.filter(item => !item.matches);
    return safeNumbers({
      schema: 'client.settings-dropdown-candidate-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformations,
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all([
        driver, 'client/ui/settings_dropdown.hpp', ...settingsDropdownSources,
      ].map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      counts: Object.fromEntries(['construction', 'measure', 'focus-release', 'keyboard']
        .map(kind => [kind, observations.filter(item => item.kind === kind).length])),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Only construction, row measurement, keyboard-hover state and focus membership are compared.',
        'Popup draw is the original state oracle; candidate popup/closed drawing is not implemented here.',
        'Original constructor regions run outside the natural Settings frame.',
        'Quality index 2 and absent stored realm/language are explicit fixtures, not universal defaults.',
        'Text widths use declared per-codepoint fixtures, not browser font or pixel acceptance.',
        'No selection callback, storage, translation-reload, reconnect, natural browser or server acceptance.',
        'NaN payloads are not accepted as deterministic; NaN values compare by classification.',
      ],
    });
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const report = await probeSettingsDropdownCandidate(), output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${report.observations.length} dropdown cases; ${report.mismatches.length} mismatches.`);
  if (report.mismatches.length) process.exitCode = 1;
}
