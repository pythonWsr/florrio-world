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
export const settingsCreditsSources = [
  'client/ui/settings_credits.cpp', 'client/ui/checkbox.cpp',
  'client/render/canvas_commands.cpp', 'client/render/text_measurement.cpp',
  'client/input/registry.cpp', 'client/input/rectangle.cpp',
];

function execute(command, arguments_, input) {
  const result = spawnSync(command, arguments_, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 16 * 1024 * 1024,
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

const fixed = extent => [...extent, ...extent, ...extent];
const nonnegative = value => Math.fround(Math.max(value, 0));
const subtractHeight = (limits, size) => [
  limits[0], nonnegative(Math.fround(limits[1] - size[1])),
  limits[2], nonnegative(Math.fround(limits[3] - size[5])),
];

const contentKinds = [
  [0, 0], [2, 0], [0, 1], [2, 0], [0, 2], [2, 0],
  [0, 3], [2, 0], [3, 0], [4, 0], [6, 0],
];
const thanksKinds = [
  [0, 4], [2, 0], ...Array.from({ length: 12 }, (_, index) => [1, index]),
];
const translatorKinds = [[2, 0], [0, 5], [2, 0], [5, 0]];
const linkKinds = [[2, 0], [7, 0], [2, 0], [7, 1]];

function readOriginalStack(original, at, kinds, fallbackConstraints) {
  const { e, view } = original.state;
  const floats = (address, count) => Array.from({ length: count }, (_, index) =>
    view().getFloat32(address + index * 4, true));
  const cells = kinds.map(([kind, index], row) => ({
    kind, index, constraints: floats(at + 24 + row * 40, 4),
    size: floats(at + 40 + row * 40, 6),
  }));
  const size = kinds.length ? floats(at, 6) : fixed([0, 0]);
  const remaining = cells.length
    ? subtractHeight(cells.at(-1).constraints, cells.at(-1).size)
    : fallbackConstraints;
  assert(e.Nf.buffer.byteLength > at);
  return { size, remaining, cells };
}

function originalCase(original, limits, translatorsPresent) {
  const { e, alloc, get, view } = original.state;
  const node = original.contentRoots[3], inner = node + 24;
  const constraints = alloc(16), output = alloc(24);
  // The English document is empty. Force only the original cached visibility
  // predicate to cover both branches without claiming a translated fixture.
  new Uint8Array(e.Nf.buffer)[6475150] = 1;
  new Uint8Array(e.Nf.buffer)[6475149] = Number(translatorsPresent);
  limits.forEach((value, index) =>
    view().setFloat32(constraints + index * 4, value, true));
  e.yg.get(get(get(node) + 16))(node);
  const before = original.measurements.length;
  e.observe_creditsContentMeasure(output, inner, constraints);
  const content = readOriginalStack(original, inner + 3272, contentKinds, limits);
  const thanks = readOriginalStack(original, inner + 764, thanksKinds,
    content.cells[8].constraints);
  const translators = readOriginalStack(original, inner + 1420,
    translatorsPresent ? translatorKinds : [], content.cells[9].constraints);
  const linkContent = readOriginalStack(original, inner + 1624 + 1448, linkKinds);
  const names = Array.from({ length: 12 }, (_, index) => {
    const descriptor = inner + 180 + index * 48;
    return [e.observe_textWidth(descriptor),
      view().getFloat32(descriptor + 44, true),
      view().getFloat32(descriptor + 40, true)];
  });
  const wrapped = [0, 2, 4, 6].map(index => content.cells[index].size.slice(0, 2));
  wrapped.push(thanks.cells[0].size.slice(0, 2),
    translatorsPresent ? translators.cells[1].size.slice(0, 2) : [0, 0]);
  const translatorNames = translatorsPresent
    ? translators.cells[3].size.slice(0, 2) : [0, 0];
  return {
    limits, translatorsPresent, wrapped, names, translatorNames,
    measurements: original.measurements.slice(before),
    expected: {
      content, thanks, translators,
      links: {
        size: content.cells[10].size,
        contentConstraints: linkContent.cells[0].constraints,
        content: linkContent,
      },
      measuredWidths: [limits[0], limits[0], limits[0], limits[0], limits[0],
        translatorsPresent ? limits[0] : 0],
    },
  };
}

function parseCandidate(line) {
  const fields = line.trim().split(' ');
  let cursor = 0;
  const number = () => Number(fields[cursor++]);
  const floats = count => Array.from({ length: count }, () =>
    floatFromBits(fields[cursor++]));
  const stack = () => {
    const size = floats(6), remaining = floats(4), count = number();
    const cells = Array.from({ length: count }, () => ({
      kind: number(), index: number(), constraints: floats(4), size: floats(6),
    }));
    return { size, remaining, cells };
  };
  const content = stack(), thanks = stack(), translators = stack();
  const links = { size: floats(6), contentConstraints: floats(4), content: stack() };
  const measuredWidths = floats(6);
  assert.equal(cursor, fields.length);
  return { content, thanks, translators, links, measuredWidths };
}

export async function probeSettingsCredits() {
  const transformations = [], records = [];
  for (const textWidthFactor of [0.35, 0.5, 0.9]) {
    const original = await openSettingsContentOriginal({ textWidthFactor });
    transformations.push({ textWidthFactor, ...original.transformation });
    for (const translatorsPresent of [false, true]) {
      for (const limits of [
        [0, 0, 640, 608], [640, 608, 640, 608], [0, 0, 844, 390],
        [0, 0, 100, 20], [100, 20, 100, 20], [200, 130, 320, 160],
        [0, 0, 0, 0], [-10, -50, 100, 100], [1000, 2000, 1200, 3000],
      ]) records.push({ textWidthFactor,
        ...originalCase(original, limits, translatorsPresent) });
    }
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-credits-'));
  try {
    const executable = path.join(temporary, 'candidate');
    execute(process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', 'tests/client/settings-credits-probe-driver.cpp',
      ...settingsCreditsSources, '-o', executable,
    ]);
    const input = records.map(item => [
      Number(item.translatorsPresent), ...item.limits.map(bits),
      ...item.wrapped.flat().map(bits), ...item.names.flat().map(bits),
      ...item.translatorNames.map(bits),
    ].join(' ')).join('\n');
    const lines = execute(executable, [], `${input}\n`).trimEnd().split('\n');
    assert.equal(lines.length, records.length);
    const mismatches = [];
    const observations = lines.map((line, index) => {
      const item = records[index], candidate = parseCandidate(line);
      const matches = isDeepStrictEqual(candidate, item.expected);
      const record = { index, ...item, candidate, matches };
      if (!matches) mismatches.push(record);
      return record;
    });
    return {
      schema: 'client.settings-credits-stack-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformations,
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all(settingsCreditsSources.map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Wrapped text dimensions are independently observed original dependencies.',
        'Translator visibility is controlled; the retained English translator document is empty.',
        'The UTF-8 wrapping and markup parser are not implemented by this component.',
        'This verifies Credits stack measurement, not rendering, links activation or scrolling.',
        'The original constructor runs outside the natural Settings frame.',
        'Text width is a declared per-codepoint fixture, not browser font acceptance.',
        'No Ready action, gameplay entry or live server operation is invoked.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const report = await probeSettingsCredits(), output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${report.observations.length} Credits stack cases; ${report.mismatches.length} mismatches.`);
}
