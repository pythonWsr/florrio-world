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
import { normalizeSettingsChromeResources } from './settings-chrome-probe.mjs';
import { openAccountHeaderOriginal } from './account-header-original.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = [
  'client/ui/account_header.cpp', 'client/ui/account_panel.cpp',
  'client/ui/button.cpp', 'client/ui/checkbox.cpp',
  'client/render/close_icon.cpp', 'client/render/vector_icon_path.cpp',
  'client/render/canvas_commands.cpp', 'client/render/text_measurement.cpp',
  'client/input/registry.cpp', 'client/input/rectangle.cpp',
];
const driver = 'tests/client/account-header-probe-driver.cpp';
const floatFromBits = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(Number(value));
  return bytes.readFloatLE();
};

function execute(command, args, input) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
    maxBuffer: 32 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function probeAccountHeader({ emscripten = false, sanitize = false } = {}) {
  assert(!(emscripten && sanitize));
  const cases = [], expected = [];
  let transformation;
  for (const title of ['Account', '', 'Account settings and linked providers', '\u8d26\u6237']) {
    const original = await openAccountHeaderOriginal({ title });
    transformation = original.transformation;
    let construct = true;
    const add = (name, item) => {
      const observed = original.draw(item);
      cases.push({ name, title, construct, ...observed.input });
      expected.push(observed);
      construct = false;
      assert.deepEqual(observed.transformAfter, observed.input.transform);
    };
    for (const touch of [false, true]) {
      for (const limits of [
        [640, 608, 640, 608], [1280, 655, 1280, 655], [844, 390, 844, 390],
        [100, 20, 100, 20], [0, 0, 0, 0], [10, 0, 1000, 1000],
        [8, 20, 20, 40], [1000, 1000, 0, 0], [31.25, 17.5, 300.5, 80.25],
      ]) for (const transform of [
        [1, 0, 0, 1, 0, 0], [2, 0, 0, 2, 30, -20],
        [1.5, 0.25, -0.5, 1.25, 10.125, 20.75], [-1, 0, 0, 1, 0, 0],
      ]) add('geometry', { touch, limits, transform });
      for (const page of [0, 1, 2, 4])
        for (const eventGeneration of [6, 7])
          for (const event of [
            {}, { primaryReleased: true }, { releasedTouches: 1 },
            { primaryDown: true }, { activeTouches: 1 }, { hovered: true },
          ]) add('release-and-feedback', { touch, page, eventGeneration, ...event });
      for (const clip of [
        [10000, 10000, 1, 1], [-100, -100, 1, 1], [0, 0, 0, 0],
      ]) add('caller-clips-header', { touch, clip });
    }
    add('cache-prime', { touch: false });
    add('cache-retained-on-new-constraints', {
      limits: [100, 20, 100, 20], touch: true, invalidate: false,
    });
    add('cache-invalidated', { limits: [100, 20, 100, 20], touch: true });
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-account-header-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', sanitize ? '-O1' : '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', driver, ...sources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const input = cases.map(item => [
      Number(item.construct), Number(item.invalidate), JSON.stringify(item.title),
      ...item.limits, Number(item.touch), item.eventGeneration,
      Number(item.primaryReleased), Number(item.primaryDown), Number(item.hovered),
      item.activeTouches, item.releasedTouches, item.page, ...item.transform,
    ].join(' ')).join('\n') + '\n';
    const lines = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], input).trimEnd().split('\n');
    assert.equal(lines.length, cases.length);
    const mismatches = [], candidatePaths = new Map();
    const observations = lines.map((line, index) => {
      const fields = line.split(' ');
      assert.equal(fields.length, 8);
      const raw = Buffer.from(fields[7], 'hex');
      const commands = decodeCanvasCommands(raw).map(command => ({
        opcode: command.opcode, operands: command.operands.map(operand => operand.value),
      }));
      if (cases[index].construct) candidatePaths.clear();
      const candidate = {
        measured: fields.slice(0, 6).map(floatFromBits),
        pageAfter: Number(fields[6]),
        drawCommands: normalizeHomeReadyCommands(commands),
        resources: normalizeSettingsChromeResources(commands, 77, candidatePaths),
      };
      const original = Object.fromEntries(Object.keys(candidate)
        .map(key => [key, expected[index][key]]));
      const matches = isDeepStrictEqual(original, candidate);
      const row = { input: cases[index], matches, original, candidate,
        originalCommandsSha256: expected[index].commandsSha256,
        candidateCommandsSha256: sha256(raw) };
      if (!matches) mismatches.push({ index, ...row });
      return row;
    });
    return {
      schema: 'client.account-header-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA, transformation,
      runtime: emscripten ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all([
        ...sources, 'client/ui/account_header.hpp', 'client/render/close_icon.hpp', driver,
      ].map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Unchanged original constructor helpers and complete header renderer execute, not natural root construction.',
        'Width oracle is half-font-size per codepoint, not browser fonts or pixel equivalence.',
        'Input generation, pointer/touch flags, page, constraints and affine matrices are declared inputs.',
        'Header-local drawing, feedback, release gate and measurement cache are compared; outer clipping and focus are not accepted.',
        'No Account content, provider navigation, server credentials, Ready or protection routine is exercised.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeAccountHeader({
    emscripten: process.argv.includes('--emscripten'),
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
