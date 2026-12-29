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
export const settingsOuterSources = ['client/ui/settings_outer.cpp'];

function execute(command, arguments_, input) {
  const result = spawnSync(command, arguments_, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 16 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message ||
    `Child exited ${result.status}: ${result.stdout.slice(-200)}`);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function floatFromBits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(Number(value));
  return bytes.readFloatLE();
}

const nonnegative = value => Math.fround(Math.max(value, 0));
const innerConstraints = (limits, headerHeight) => [
  nonnegative(Math.fround(limits[0] + -6)),
  nonnegative(Math.fround(nonnegative(Math.fround(limits[1] - headerHeight)) + -6)),
  nonnegative(Math.fround(limits[2] + -6)),
  nonnegative(Math.fround(nonnegative(Math.fround(limits[3] - headerHeight)) + -6)),
];

export async function probeSettingsOuter() {
  const records = [], transformations = [];
  for (const initialTouch of [false, true]) {
    const original = await openSettingsContentOriginal({ initialTouch });
    transformations.push({ initialTouch, ...original.transformation });
    const first = original.measure();
    const { reservedHeader, contentFloor } = first.outerMetrics;
    for (const facts of [
      { touch: false, observedTouch: false, storedDesktop: true, touchDevices: 0 },
      { touch: false, observedTouch: true, storedDesktop: false, touchDevices: 0 },
      { touch: false, observedTouch: false, storedDesktop: false, touchDevices: 1 },
      { touch: true, observedTouch: false, storedDesktop: true, touchDevices: 0 },
    ]) {
      for (const limits of [
        [0, 0, 640, 608], [640, 608, 640, 608], [0, 0, 844, 390],
        [0, 0, 100, 20], [20, 50, 640, 655], [200, 130, 320, 160],
        [0, 0, 0, 0], [-10, -50, 100, 100], [1000, 2000, 1200, 3000],
      ]) {
        for (const selected of [0, 1, 2, 3]) {
          const inner = innerConstraints(limits, reservedHeader[1]);
          const content = original.measure({ ...facts, limits: inner, selected,
            target: 'content' }).measured;
          const expected = original.measure({ ...facts, limits, selected }).outerMetrics;
          const touchLayout = facts.touch ||
            ((facts.observedTouch || facts.touchDevices > 0) && !facts.storedDesktop);
          records.push({
            initialTouch, ...facts, touchLayout, limits, selected,
            reservedHeader, contentFloor, content, expected, inner,
          });
        }
      }
    }
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-outer-'));
  try {
    const executable = path.join(temporary, 'candidate');
    execute(process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', 'tests/client/settings-outer-probe-driver.cpp',
      ...settingsOuterSources, '-o', executable,
    ]);
    const input = `${records.map(item => [
      ...item.limits, ...item.reservedHeader, ...item.contentFloor,
      Number(item.touchLayout), ...item.content,
    ].join(' ')).join('\n')}\n`;
    const lines = execute(executable, [], input).trimEnd().split('\n');
    assert.equal(lines.length, records.length);
    const mismatches = [];
    const observations = lines.map((line, index) => {
      const fields = line.trim().split(' ').map(floatFromBits);
      assert.equal(fields.length, 32);
      const candidate = {
        size: fields.slice(0, 6), remainingConstraints: fields.slice(6, 10),
        contentConstraints: fields.slice(10, 14), adaptedContent: fields.slice(14, 20),
        selectedContent: fields.slice(20, 26), paddedContent: fields.slice(26, 32),
      };
      const item = records[index], expected = item.expected;
      const matches = isDeepStrictEqual(candidate, {
        size: expected.size, remainingConstraints: expected.remainingConstraints,
        contentConstraints: item.inner, adaptedContent: expected.adaptedContent,
        selectedContent: expected.selectedContent, paddedContent: expected.paddedContent,
      });
      const record = { index, ...item, candidate, matches };
      if (!matches) mismatches.push(record);
      return record;
    });
    return {
      schema: 'client.settings-outer-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformations,
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all(settingsOuterSources.map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Candidate receives independently observed original content measurement results.',
        'This verifies only outer layout composition and mode adaptation, not tab implementation.',
        'No scroll, focus, clipping, dropdown interaction or complete browser Settings claim.',
        'Retained constructor regions run outside the natural Settings frame.',
        'Text widths use the declared half-font-size-per-codepoint fixture.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const report = await probeSettingsOuter(), output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${report.observations.length} Settings outer cases; ${report.mismatches.length} mismatches.`);
}
