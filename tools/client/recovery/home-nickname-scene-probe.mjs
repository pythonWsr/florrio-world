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
  normalizeHomeNicknameRectangles, probeHomeNicknamePrompt,
} from './home-nickname-prompt-probe.mjs';
import { normalizeHomeReadyCommands } from './home-ready-composite-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
export const nicknameSceneSources = [
  'client/browser/home_nickname_prompt.cpp',
  'client/ui/button.cpp', 'client/ui/checkbox.cpp', 'client/ui/text_document.cpp',
  'client/ui/ready_icon_paths.cpp', 'client/render/vector_icon_path.cpp',
  'client/render/canvas_commands.cpp', 'client/render/text_measurement.cpp',
  'client/input/registry.cpp', 'client/input/rectangle.cpp',
  'client/core/nickname_validation.cpp',
  'client/core/localization.cpp', 'client/core/localization_format.cpp',
  'client/core/localization_data.cpp', 'client/core/content_keys.cpp',
  'client/core/numeric_format.cpp',
];

export function executeNicknameScene(command, arguments_, input) {
  const result = spawnSync(command, arguments_, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 16 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export function compileNicknameScene(executable, driver) {
  executeNicknameScene(process.env.CXX ?? 'c++', [
    '-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
    '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
    '-Iclient', driver, ...nicknameSceneSources, '-o', executable,
  ]);
}

function floatFromBits(bits) {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(Number(bits));
  return bytes.readFloatLE();
}

function normalizeArrowFills(commands, resources) {
  let style = { transform: [1, 0, 0, 1, 0, 0], color: [0, 0, 0], alpha: 1 };
  const saved = [], output = [];
  for (const { opcode, operands: [id, ...values] } of commands) {
    if (opcode === 61) resources.set(id, []);
    else if ([63, 64, 68, 69, 70].includes(opcode)) {
      assert(resources.has(id), `Unknown path ${id}`);
      resources.get(id).push([opcode, ...values]);
    } else if (id === 77) {
      if (opcode === 3) saved.push(structuredClone(style));
      else if (opcode === 4) {
        assert(saved.length);
        style = saved.pop();
      } else if (opcode === 6) style.transform = values;
      else if (opcode === 21) style.color = values;
      else if (opcode === 25) style.alpha = values[0];
      else if (opcode === 10) {
        assert(resources.has(values[0]));
        output.push({
          ...structuredClone(style), fillRule: values[1],
          geometry: resources.get(values[0]),
        });
      }
    }
  }
  assert.equal(saved.length, 0);
  return output;
}

export async function probeHomeNicknameScene() {
  const original = await probeHomeNicknamePrompt();
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-nickname-scene-'));
  try {
    const executable = path.join(temporary, 'candidate');
    compileNicknameScene(executable, 'tests/client/home-nickname-prompt-probe-driver.cpp');
    const fixtures = [...original.observations, ...original.inputPolling,
      original.inputRecreation, ...original.drawingFeedback, ...original.transformed];
    const hex = value => Buffer.from(value).toString('hex') || '-';
    const lines = executeNicknameScene(executable, [],
      `${fixtures.map(item => [
        hex(item.input), hex(item.error),
        item.options.pointer?.stale ? 3 : item.options.pointer?.down ? 2
          : item.options.pointer?.hovered ? 1 : 0,
        ...(item.options.transform ?? [1, 0, 0, 1, 0, 0]),
      ].join(' ')).join('\n')}\n`)
      .trimEnd().split('\n');
    assert.equal(lines.length, fixtures.length);
    const resources = new Map(), mismatches = [];
    const observations = fixtures.map((expected, index) => {
      const fields = lines[index].split(' ');
      assert.equal(fields.length, 16);
      const measured = fields.slice(0, 6).map(floatFromBits);
      const raw = Buffer.from(fields[6], 'hex');
      const commands = decodeCanvasCommands(raw).map(command => ({
        opcode: command.opcode,
        operands: command.operands.map(operand => operand.value),
      }));
      const drawCommands = normalizeHomeReadyCommands(commands);
      const inputRectangles = normalizeHomeNicknameRectangles(commands);
      const arrows = normalizeArrowFills(commands, new Map());
      const expectedArrows = normalizeArrowFills(expected.commands, resources);
      const nativePlacement = fields.slice(7, 15).map(Number);
      const native = expected.virtualInputs[0].layout;
      const expectedPlacement = [
        native.x, native.y, native.width, native.height, native.fontSize,
        native.padding, native.maxLength, Number(native.enabled),
      ];
      const valid = Number(fields[15]) !== 0;
      const expectedValid = expected.drawCommands.find(item =>
        item.kind === 'rounded_rect' && item.rect[0] === -3)?.color[0] === 73;
      const matches = {
        measurement: isDeepStrictEqual(measured, expected.measured),
        drawing: isDeepStrictEqual(drawCommands, expected.drawCommands),
        inputRectangles: isDeepStrictEqual(inputRectangles, expected.inputRectangleCommands),
        nativePlacement: isDeepStrictEqual(nativePlacement, expectedPlacement),
        arrows: isDeepStrictEqual(arrows, expectedArrows),
        validity: valid === expectedValid,
      };
      if (!Object.values(matches).every(Boolean)) mismatches.push({
        index, options: expected.options, matches,
        expected: { measured: expected.measured, drawCommands: expected.drawCommands,
          inputRectangles: expected.inputRectangleCommands,
          nativePlacement: expectedPlacement, arrows: expectedArrows, valid: expectedValid },
        candidate: { measured, drawCommands, inputRectangles, nativePlacement, arrows, valid },
      });
      return {
        options: expected.options, input: expected.input, measured, drawCommands,
        inputRectangles, nativePlacement, arrows, valid, matches,
        originalCommandsSha256: expected.commandsSha256,
        candidateCommandsSha256: sha256(raw),
      };
    });
    return {
      schema: 'client.home-nickname-scene-differential/1',
      build: original.build, originalSha256: original.originalSha256,
      jsSha256: original.jsSha256, transformation: original.transformation,
      originalDriverSha256: original.driverSha256,
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all([
        'tests/client/home-nickname-prompt-probe-driver.cpp', ...nicknameSceneSources,
      ].map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      comparison: {
        textWidthMetric: 'Unicode codepoint count * fontSize * 0.5',
        constraints: { minimum: [640, 608], maximum: [640, 608] },
        parentTransform: [1, 0, 0, 1, 0, 0], surface: 77,
        comparedFields: [
          'all six float32 measured size components',
          'text and rounded rectangle order, transforms, styles and geometry',
          'input fill/stroke rectangles, color and line width',
          'both arrow paths, fills, affine transforms and colors',
          'native-input rectangle, font, padding, byte limit and enabled state',
          'nickname validity after original editor polling',
        ],
      },
      observations, mismatches,
      result: mismatches.length ? 'mismatched'
        : 'drawing-differential-passed-not-homepage-accepted',
      limitations: [...original.limitations,
        'The candidate receives values after original polling; it does not emulate that host.',
        'Native-input focus, removal, DOM, IME, mobile keyboard and touch are not accepted.',
        'Title row transition and scene activation require the parent browser integration.',
        'The component returns activation; it does not send packets or request Ready.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const result = await probeHomeNicknameScene();
  const output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(result, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${result.observations.length} nickname scenes; ${result.mismatches.length} mismatches.`);
  if (result.mismatches.length) process.exitCode = 1;
}
