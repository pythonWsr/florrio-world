import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { openSettingsContentOriginal } from './settings-content-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
export const settingsScrollLayoutSources = [
  'client/ui/settings_scroll_layout.cpp', 'client/ui/settings_panel.cpp',
];

function execute(command, args, input) {
  const result = spawnSync(command, args, {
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

function equivalent(left, right) {
  if (left === right) return true;
  const nan = value => (value & 0x7f800000) === 0x7f800000 &&
    (value & 0x007fffff) !== 0;
  return nan(left) && nan(right);
}

function inputLine(item) {
  return [item.tab, ...[...item.limits, ...item.style, ...item.content].map(bits)]
    .join(' ');
}

export async function probeSettingsScrollLayout({ sdk, candidate } = {}) {
  const original = await openSettingsContentOriginal();
  const { e, view, get, put, alloc } = original.state;
  const bytes = new Uint8Array(e.Nf.buffer);
  const constraints = alloc(64), output = alloc(24);
  const specs = [
    { inner: 24, raw: 4032, rawValid: 4576, envelope: 4584, valid: 4632, config: 4636 },
    { inner: 24, raw: 2896, rawValid: 3240, envelope: 3248, valid: 3296, config: 3300 },
    { inner: 24, raw: 7864, rawValid: 8248, envelope: 8256, valid: 8304, config: 8308 },
    { inner: 16, raw: 3280, rawValid: 3744, envelope: 3752, valid: 3800, config: 3804 },
  ];
  const floats = (at, count) => Array.from({ length: count }, (_, index) =>
    view().getFloat32(at + index * 4, true));
  const write = (at, values) => values.forEach((value, index) =>
    view().setFloat32(at + index * 4, value, true));
  const measure = (tab, limits, style, content) => {
    const spec = specs[tab], owner = original.contentRoots[tab];
    const inner = owner + spec.inner;
    write(constraints, limits);
    view().setFloat32(inner + spec.config + 28, style[0], true);
    write(inner + spec.config + 672, style.slice(1));
    if (content) {
      write(inner + spec.raw, content);
      bytes[inner + spec.rawValid] = 1;
    } else {
      e.yg.get(get(get(owner) + 16))(owner);
    }
    bytes[inner + spec.valid] = 0;
    e.yg.get(get(get(owner) + 8))(output, owner, constraints);
    return {
      envelope: floats(inner + spec.envelope, 12),
      size: floats(output, 6),
      content: floats(inner + spec.raw, 6),
      contentConstraints: floats(inner + spec.raw + 24, 4),
    };
  };
  const observations = [], inputs = [];
  const add = (item, expected, cold = false) => {
    observations.push({ ...item, cold, expected: expected.map(bits) });
    inputs.push(inputLine(item));
  };
  const limits = [
    [0, 0, 640, 608], [640, 608, 640, 608], [0, 0, 844, 390],
    [100, 50, 500, 80], [-10, -0, 5, -1], [-Infinity, -Infinity, Infinity, Infinity],
    [NaN, 200, 800, NaN], [-0, -0, -0, -0],
  ];
  const contents = [
    [0, 0, 0, 0, 0, 0], [360, 500, 380, 600, 400, 700],
    [-100, -200, 20, 30, 800, 900], [-0, -0, -0, -0, -0, -0],
    [Infinity, Infinity, Infinity, Infinity, Infinity, Infinity],
    [NaN, 200, 300, 400, 500, NaN],
  ];
  const styles = [
    [1, 10, 15, 10], [1, 8, 0, 8], [0.5, 8, 0, 8], [0, 8, 0, 8],
    [-1, 8, 0, 8], [NaN, 8, 0, 8],
    [1, 0.1, 0.2, 0.3], [1, 33554432, 1, -33554432],
  ];
  for (let tab = 0; tab < 4; ++tab) {
    for (const page of limits) {
      for (const style of styles) {
        for (const content of contents) {
          const result = measure(tab, page, style, content);
          add({ tab, limits: page, style, content },
            [...result.envelope, ...result.size]);
        }
      }
    }
    for (const page of limits.slice(0, 4)) {
      for (const style of styles.slice(0, 3)) {
        const result = measure(tab, page, style);
        add({ tab, limits: page, style, content: result.content },
          [...result.contentConstraints, ...result.envelope, ...result.size], true);
      }
    }
  }

  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-scroll-layout-'));
  const executable = candidate ?? path.join(directory, sdk ? 'candidate.cjs' : 'candidate');
  if (!candidate) {
    const args = [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror', '-fno-fast-math',
      '-ffp-contract=off', '-Iclient', 'tests/client/settings-scroll-layout-probe-driver.cpp',
      ...settingsScrollLayoutSources, '-o', executable,
    ];
    if (sdk) args.push('-fno-exceptions', '-fno-rtti', '-sENVIRONMENT=node',
      '-sMODULARIZE=0', '-sWASM_ASYNC_COMPILATION=0', '-sEXIT_RUNTIME=1',
      '-sFILESYSTEM=0', '-sSTACK_SIZE=1048576', '-sSTACK_OVERFLOW_CHECK=2');
    execute(sdk ?? 'c++', args);
  }
  const outputLines = execute(sdk ? process.execPath : executable,
    sdk ? [executable] : [], `${inputs.join('\n')}\n`).trim().split('\n');
  assert.equal(outputLines.length, observations.length);
  const mismatches = [];
  for (const [index, observation] of observations.entries()) {
    const actual = outputLines[index].trim().split(/\s+/).map(Number);
    assert.equal(actual.length, 26);
    const selected = actual.slice(observation.cold ? 4 : 8);
    observation.candidate = selected;
    if (!selected.every((value, at) => equivalent(value, observation.expected[at])))
      mismatches.push(index);
  }
  const candidateSources = await Promise.all([
    ...settingsScrollLayoutSources, 'client/ui/settings_scroll_layout.hpp',
    'tests/client/settings-scroll-layout-probe-driver.cpp',
  ].map(async file => ({ file, sha256: sha256(await fs.readFile(path.join(root, file))) })));
  return {
    schema: 'client.settings-scroll-layout-differential/1',
    build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    transformation: original.transformation, candidateSources,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    fixture: {
      textMetric: 'half-font-size-per-codepoint',
      seededContent: 'original raw cache holds explicit independently supplied size ranges',
      coldContent: 'original full content tree measures its own dependencies',
      comparison: 'all float bits except permitted arithmetic NaN payload differences',
      candidateExecution: sdk ? 'pinned-emscripten-node' : 'native',
    },
    observations, mismatches,
    result: mismatches.length ? 'local-differential-failed' : 'local-differential-passed',
    limitations: [
      'These are isolated original-page measurements, not browser/font/pixel acceptance.',
      'Original memory coordinates are confined to the analysis observer.',
      'No natural Settings input, storage, live account or Ready action is exercised.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2), options = {};
  while (args.length) {
    const key = args.shift();
    assert(['--out', '--sdk', '--candidate'].includes(key) && args.length);
    options[key.slice(2)] = args.shift();
  }
  assert(options.out, 'Expected --out <new-file>');
  const report = await probeSettingsScrollLayout(options);
  await fs.mkdir(path.dirname(options.out), { recursive: true });
  await fs.writeFile(options.out, `${JSON.stringify(report, (_, value) =>
    typeof value === 'number' && !Number.isFinite(value) ? String(value)
      : Object.is(value, -0) ? '-0' : value, 2)}\n`, { flag: 'wx' });
  console.log(JSON.stringify({
    result: report.result, observations: report.observations.length,
    mismatches: report.mismatches.length, report: options.out,
  }));
  process.exitCode = report.mismatches.length ? 1 : 0;
}
