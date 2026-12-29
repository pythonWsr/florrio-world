import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';

import { decodeCanvasCommands } from './canvas-commands.mjs';
import { sha256 } from './fixture.mjs';
import {
  normalizeHomeReadyCommands, probeHomeReadyComposite,
} from './home-ready-composite-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const candidateSources = [
  'tests/client/home-ready-scene-probe-driver.cpp',
  'client/browser/home_ready_scene.cpp',
  'client/ui/home_ready.cpp', 'client/ui/home_ready_layout.cpp',
  'client/ui/home_ready_activation.cpp',
  'client/ui/biome_choice_grid.cpp', 'client/ui/button.cpp',
  'client/ui/checkbox.cpp', 'client/ui/ready_icon_paths.cpp',
  'client/render/vector_icon_path.cpp', 'client/render/canvas_commands.cpp',
  'client/render/text_measurement.cpp', 'client/input/registry.cpp',
  'client/input/keyboard.cpp',
  'client/input/rectangle.cpp', 'client/net/packet_writer.cpp',
  'client/core/experience.cpp', 'client/core/localization.cpp',
  'client/core/localization_format.cpp', 'client/core/localization_data.cpp',
  'client/core/content_keys.cpp', 'client/core/numeric_format.cpp',
];

function execute(command, arguments_, input) {
  const result = spawnSync(command, arguments_, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 8 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function float_from_bits(bits) {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(Number(bits));
  return bytes.readFloatLE();
}

export async function probeHomeReadyScene() {
  const original = await probeHomeReadyComposite();
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-ready-scene-'));
  try {
    const executable = path.join(temporary, 'candidate');
    execute(process.env.CXX ?? 'c++', [
      '-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', ...candidateSources, '-o', executable,
    ]);
    const input = `${original.observations.map(item => [
      item.options.mask, Number(item.options.locked),
      Number(item.options.guestLimited),
    ].join(' ')).join('\n')}\n`;
    const lines = execute(executable, [], input).trimEnd().split('\n');
    assert.equal(lines.length, original.observations.length);
    const mismatches = [];
    const observations = original.observations.map((expected, index) => {
      const fields = lines[index].split(' ');
      assert.equal(fields.length, 7);
      const measured = fields.slice(0, 6).map(float_from_bits);
      const raw = Buffer.from(fields[6], 'hex');
      const commands = decodeCanvasCommands(raw).map(command => ({
        opcode: command.opcode,
        operands: command.operands.map(operand => operand.value),
      }));
      const drawCommands = normalizeHomeReadyCommands(commands);
      const measurementMatches = isDeepStrictEqual(measured, expected.measured);
      const drawingMatches = isDeepStrictEqual(drawCommands, expected.drawCommands);
      if (!measurementMatches || !drawingMatches) mismatches.push({
        index, options: expected.options, measurementMatches, drawingMatches,
        expected: { measured: expected.measured, drawCommands: expected.drawCommands },
        candidate: { measured, drawCommands },
      });
      return {
        options: expected.options, measured, drawCommands,
        originalCommandsSha256: expected.commandsSha256,
        candidateCommandsSha256: sha256(raw),
        measurementMatches, drawingMatches,
      };
    });
    return {
      schema: 'client.home-ready-scene-differential/1',
      build: original.build,
      originalSha256: original.originalSha256,
      jsSha256: original.jsSha256,
      transformation: original.transformation,
      originalDriverSha256: original.driverSha256,
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all(candidateSources.map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      comparison: {
        textWidthMetric: 'Unicode codepoint count * fontSize * 0.5',
        fontBounds: 'Fallback metrics; native font bounds disabled',
        constraints: { minimum: [640, 608], maximum: [640, 608] },
        parentTransform: [1, 0, 0, 1, 0, 0],
        surface: 77,
        drawKinds: ['rounded_rect', 'stroke_text', 'fill_text'],
        comparedFields: [
          'all six float32 measured size components',
          'drawing order', 'affine transform', 'geometry', 'radii',
          'RGB color', 'alpha', 'text', 'font size', 'text alignment',
          'text stroke width',
        ],
      },
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'drawing-differential-passed-not-homepage-accepted',
      limitations: [
        ...original.limitations,
        'Only normalized rounded-rectangle fills and text commands are compared here.',
        'Arrow geometry is covered by the separate Ready icon extraction differential.',
        'Pointer, keyboard and touch activation are outside these initial-state drawing cases.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] &&
    await fs.realpath(path.resolve(process.argv[1])).catch(() => undefined) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const result = await probeHomeReadyScene();
  const output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(result, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${result.observations.length} Ready scenes; ${result.mismatches.length} mismatches.`);
  if (result.mismatches.length) process.exitCode = 1;
}
