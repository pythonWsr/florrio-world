import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { openSettingsContentOriginal } from './settings-content-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
export const settingsContentSources = [
  'client/ui/settings_content.cpp', 'client/ui/settings_panel.cpp',
  'client/ui/checkbox.cpp', 'client/render/canvas_commands.cpp',
  'client/render/text_measurement.cpp',
  'client/input/registry.cpp', 'client/input/rectangle.cpp',
];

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

const metrics = value =>
  [value.measuredWidth, value.fontSize, value.outlineRatio];
const zeros = [0, 0, 0, 0, 0, 0];

function parsePlain(line) {
  const fields = line.trim().split(' ').map(floatFromBits);
  assert.equal(fields.length, 16);
  return {
    size: fields.slice(0, 6), label: fields.slice(6, 8),
    labelConstraints: fields.slice(8, 12), remaining: fields.slice(12, 16),
  };
}

function parseContent(line) {
  const fields = line.trim().split(' '), number = index => Number(fields[index]);
  const floats = (start, length) =>
    fields.slice(start, start + length).map(floatFromBits);
  const count = number(10);
  assert.equal(fields.length, 11 + count * 18);
  return {
    size: floats(0, 6), remaining: floats(6, 4),
    cells: Array.from({ length: count }, (_, index) => {
      const at = 11 + index * 18;
      return {
        kind: number(at), field: number(at + 1), dropdown: number(at + 2),
        constraints: floats(at + 3, 4), size: floats(at + 7, 6),
        label: floats(at + 13, 2), hasHelp: Boolean(number(at + 15)),
        help: floats(at + 16, 2),
      };
    }),
  };
}

function candidateGroups(selected, candidate) {
  if (selected !== 2) return candidate.cells.map(cell => cell.size);
  const fields = new Map(candidate.cells.filter(cell => cell.field)
    .map(cell => [cell.field, cell.size]));
  const gap = [0, 10, 0, 10, 0, 10];
  const withGap = field => {
    const size = fields.get(field);
    if (!size) return zeros;
    return size.map((value, at) =>
      at % 2 ? Math.fround(Math.fround(value + 0) + 10) : Math.max(value, 0));
  };
  const movement = fields.has(12) ? withGap(12)
    : withGap(21).map((value, at) => at % 2
      ? Math.fround(withGap(20)[at] + value)
      : Math.max(value, withGap(20)[at]));
  return [
    withGap(23), withGap(22), movement, fields.get(16), gap,
    fields.get(17), gap, fields.get(18), gap,
  ];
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

export async function probeSettingsContentStack() {
  const records = [], input = [], transformations = [];
  const plainOriginal = await openSettingsContentOriginal();
  transformations.push({ role: 'plain', ...plainOriginal.transformation });
  for (const limits of [
    [0, 0, 400, 600], [100, 50, 500, 80], [-10, -0, 5, -1],
  ]) {
    for (const measuredWidth of [0, -0, 128, 423.25, NaN, Infinity]) {
      for (const fontSize of [0, 11.7, 16, 40, NaN, Infinity]) {
        for (const outlineRatio of [0, 0.12, -0.12]) {
          const item = { limits, measuredWidth, fontSize, outlineRatio };
          const expected = plainOriginal.measurePlainCheckbox(item);
          records.push({ kind: 'plain', input: item, expected });
          input.push(`0 ${[...limits, measuredWidth, fontSize, outlineRatio]
            .map(bits).join(' ')}`);
        }
      }
    }
  }
  for (const initialTouch of [false, true]) {
    for (const textWidthFactor of [0.35, 0.5, 0.9]) {
      const original = await openSettingsContentOriginal({ initialTouch, textWidthFactor });
      transformations.push({ role: 'content', initialTouch, textWidthFactor,
        ...original.transformation });
      const dependencies = original.contentDependencies();
      for (const touch of [false, true]) {
        for (const observedTouch of [false, true]) {
          for (const touchDevices of [-1, 0, 1]) {
            for (const storedDesktop of [false, true]) {
              const facts = { touch, observedTouch, touchDevices, storedDesktop };
              for (const limits of [
                [0, 0, 640, 608], [640, 608, 640, 608],
                [0, 0, 100, 20], [200, 130, 320, 160],
              ]) {
                for (const selected of [0, 1, 2]) {
                  const expected = original.measure({
                    ...facts, limits, selected, target: 'content',
                  });
                  const { cells } = expected.contentMetrics;
                  const dropdowns = [
                    selected === 0 ? cells[0].size : zeros,
                    selected === 0 ? cells[3].size : zeros,
                    selected === 1 ? cells[0].size : zeros,
                  ];
                  const warning = selected === 0 ? cells[1].size.slice(0, 2) : [0, 0];
                  const stackConstraints = cells[0].constraints;
                  records.push({
                    kind: 'content', input: { initialTouch, textWidthFactor,
                      ...facts, selected, limits, stackConstraints },
                    dependencies, dropdowns, warning,
                    expected: expected.contentMetrics,
                  });
                  input.push([
                    1, selected, Number(touch), Number(observedTouch),
                    touchDevices, Number(storedDesktop),
                    ...stackConstraints.map(bits), ...dropdowns.flat().map(bits),
                    ...warning.map(bits),
                    ...dependencies.checkboxText.flatMap(item =>
                      [item.field, ...metrics(item).map(bits)]),
                    ...metrics(dependencies.autoSaveHelp).map(bits),
                  ].join(' '));
                }
              }
            }
          }
        }
      }
    }
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-content-'));
  try {
    const executable = path.join(temporary, 'candidate');
    execute(process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', 'tests/client/settings-content-probe-driver.cpp',
      ...settingsContentSources, '-o', executable,
    ]);
    const lines = execute(executable, [], `${input.join('\n')}\n`).trimEnd().split('\n');
    assert.equal(lines.length, records.length);
    const mismatches = [];
    const observations = lines.map((line, index) => {
      const item = records[index];
      const candidate = item.kind === 'plain' ? parsePlain(line) : parseContent(line);
      const sizeMatches = isDeepStrictEqual(candidate.size,
        item.kind === 'plain' ? item.expected.size : item.expected.rawSize);
      const labelMatches = item.kind !== 'plain' ||
        isDeepStrictEqual(candidate.label, item.expected.label);
      const constraintsMatch = item.kind === 'plain'
        ? isDeepStrictEqual(candidate.labelConstraints, item.expected.labelConstraints)
        : item.input.selected === 2 ||
          isDeepStrictEqual(candidate.cells.map(cell => cell.constraints),
            item.expected.cells.map(cell => cell.constraints));
      const cellsMatch = item.kind !== 'content' ||
        isDeepStrictEqual(candidateGroups(item.input.selected, candidate),
          item.expected.cells.map(cell => cell.size));
      const matches = sizeMatches && labelMatches && constraintsMatch && cellsMatch;
      const record = { ...item, candidate,
        sizeMatches, labelMatches, constraintsMatch, cellsMatch, matches };
      if (!matches) mismatches.push({ index, ...record });
      return record;
    });
    return safeNumbers({
      schema: 'client.settings-content-stack-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformations,
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all(settingsContentSources.map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Original dropdown and warning measurements are explicit candidate dependencies.',
        'Language and quality option construction is outside the retained regions; no dropdown dimensions are claimed.',
        'Plain-checkbox and auto-save text metrics are recovered from real original constructors.',
        'Controls conditional groups are compared to original group caches; plain rows also have independent cases.',
        'Content-stack constraints are the original natural scroll-child constraints; plain rows include finite constraint boundaries.',
        'No scroll dynamics, clipping input, dropdown interaction or browser Settings acceptance.',
        'Text widths use declared per-codepoint fixtures, not browser font/pixel acceptance.',
        'All original function bodies remain unchanged; constructors run outside natural entry.',
      ],
    });
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const report = await probeSettingsContentStack(), output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${report.observations.length} Settings content cases; ${report.mismatches.length} mismatches.`);
  if (report.mismatches.length) process.exitCode = 1;
}
