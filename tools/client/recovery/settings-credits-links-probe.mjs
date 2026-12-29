import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';
import { openSettingsContentOriginal } from './settings-content-probe.mjs';
import { settingsCreditsTextContentSources } from './settings-credits-text-content-probe.mjs';
import { normalizeHomeReadyCommands } from './home-ready-composite-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
export const settingsCreditsLinksSources = [...new Set([
  ...settingsCreditsTextContentSources, 'client/ui/settings_credits_links.cpp',
  'client/ui/button.cpp', 'client/ui/settings_scroll.cpp',
])];

function execute(command, args, input) {
  const result = spawnSync(command, args, {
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

function commands(bytes) {
  return decodeCanvasCommands(bytes).map(command => ({
    opcode: command.opcode,
    operands: command.operands.map(operand => operand.value),
  }));
}

function linkDrawing(raw, labels) {
  return normalizeHomeReadyCommands(commands(raw)).filter(draw =>
    draw.kind === 'rounded_rect'
      ? (draw.rect[2] === 294 && draw.rect[3] === 34) ||
        (draw.rect[2] === 286 && draw.rect[3] === 26)
      : labels.includes(draw.text));
}

function linkDrawCount(raw, labels) {
  let lastRect;
  let count = 0;
  for (const { opcode, operands } of commands(raw)) {
    if (opcode === 14) lastRect = undefined;
    else if (opcode === 30) lastRect = operands.slice(3, 5);
    else if (opcode === 8 && lastRect &&
        ((lastRect[0] === 294 && lastRect[1] === 34) ||
         (lastRect[0] === 286 && lastRect[1] === 26))) ++count;
    else if ((opcode === 40 || opcode === 41) && labels.includes(operands[3]))
      ++count;
  }
  return count;
}

const inputStates = [
  [1, 0, 0, 0, 0, 0, 0], // current, down, hovered, released, key, touches, completed
  [1, 0, 1, 0, 0, 0, 0],
  [1, 1, 1, 0, 0, 0, 0],
  [1, 0, 0, 1, 0, 0, 0],
  [1, 0, 1, 1, 0, 0, 0],
  [1, 0, 0, 0, 1, 0, 0],
  [1, 0, 0, 0, 0, 2, 0],
  [1, 0, 0, 0, 0, 0, 1],
  [1, 1, 1, 1, 1, 2, 3],
  [0, 0, 1, 1, 0, 0, 0],
  [0, 1, 1, 0, 1, 2, 1],
  [0, 0, 0, 0, 0, 0, 3],
];

export async function probeSettingsCreditsLinks({ emscripten = false } = {}) {
  const observations = [], transformations = [];
  for (const widthFactor of [0.35, 0.5, 0.9]) {
    let activeActions = [], labels = [];
    const original = await openSettingsContentOriginal({
      textWidthFactor: widthFactor,
      observationExports: {
        observe_linkHitPath: 471, observe_linkContains: 949,
        observe_destroyHitPath: 371, observe_freeHitPath: 362,
      },
      hostImport({ module, name, args, exports: e }) {
        if (module !== 'a' || name !== 'a' || args[0] !== 4615539) return;
        assert.equal(args[1], 4609864);
        const view = new DataView(e.Nf.buffer), bytes = new Uint8Array(e.Nf.buffer);
        const address = view.getUint32(args[2], true);
        const end = bytes.indexOf(0, address);
        assert(end >= address);
        const url = Buffer.from(bytes.subarray(address, end)).toString('utf8');
        const kind = ['pp.txt', 'tos.txt'].indexOf(url);
        assert.notEqual(kind, -1);
        const controls = [1672, 2392].map(offset => original.contentRoots[3] + offset);
        const raw = Buffer.from(bytes.subarray(view.getUint32(4648952, true),
          view.getUint32(4648952, true) + view.getUint32(4648944, true)));
        activeActions.push({
          kind,
          registrations: controls.filter(control => bytes[control + 628]).length,
          drawCount: linkDrawCount(raw, labels),
        });
        return 0;
      },
    });
    transformations.push({ widthFactor, ...original.transformation });
    const { e, alloc, get, put, view } = original.state;
    const bytes = new Uint8Array(e.Nf.buffer), point = alloc(8);
    const nativeString = at => {
      const long = bytes[at + 11] > 127;
      const length = long ? get(at + 4) : bytes[at + 11];
      return Buffer.from(bytes.subarray(long ? get(at) : at,
        (long ? get(at) : at) + length)).toString('utf8');
    };
    const base = original.contentRoots[3];
    const texts = [0, 36, 72, 108, 144, 1360]
      .map(offset => nativeString(base + 24 + offset + 4));
    labels = [2312, 3032].map(offset => nativeString(base + offset + 24));
    assert.deepEqual(labels, ['Privacy Policy', 'Terms of Service']);
    for (const limits of [
      [640, 2000, 640, 2000], [640, 608, 640, 608],
      [640, 510, 640, 510], [640, 490, 640, 490],
      [640, 400, 640, 400], [320, 1000, 320, 1000],
      [160, 2000, 160, 2000], [100, 20, 100, 20],
      [0, 0, 0, 0],
    ]) {
      for (const [index, privacy] of inputStates.entries()) {
        const terms = inputStates[(index * 5 + 3) % inputStates.length];
        const inputs = [privacy, terms];
        put(5438104, 17);
        put(5438124, 0);
        for (const [kind, state] of inputs.entries()) {
          const at = base + [1672, 2392][kind];
          const [current, down, hovered, released, key, touches, completed] = state;
          put(at + 448, current ? 17 : 16);
          bytes[at + 436] = down;
          bytes[at + 438] = key;
          bytes[at + 440] = released;
          bytes[at + 442] = hovered;
          put(at + 456, touches);
          put(at + 512, completed);
          bytes[at + 628] = 0;
        }
        activeActions = [];
        const observed = original.measure({
          selected: 3, target: 'content', render: true, limits,
        });
        const raw = Buffer.from(observed.commandsHex, 'hex');
        const regions = [1672, 2392].map(offset => {
          const at = base + offset;
          if (!bytes[at + 628]) return null;
          const center = [0, 1].map(axis => (
            view().getFloat32(at + 8 + axis * 4, true) +
            view().getFloat32(at + 24 + axis * 4, true)) * 0.5);
          center.forEach((value, axis) =>
            view().setFloat32(point + axis * 4, value, true));
          const hitPath = alloc(16);
          e.observe_linkHitPath(hitPath, at + 8, 0);
          const nonempty = e.observe_linkContains(hitPath, point);
          const reference = get(hitPath);
          if (reference) {
            const count = get(reference);
            put(reference, count - 1);
            if (count === 1) {
              e.observe_destroyHitPath(reference + 4);
              e.observe_freeHitPath(reference);
            }
          }
          e.observe_freeHitPath(hitPath);
          if (!nonempty) return [];
          return Array.from({ length: 8 }, (_, axis) =>
            get(at + 8 + axis * 4));
        });
        observations.push({
          widthFactor, texts, labels, limits, inputs,
          expected: {
            actions: activeActions, regions, drawing: linkDrawing(raw, labels),
          },
          originalCommandsSha256: sha256(raw),
        });
      }
    }
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-credits-links-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      ...(emscripten ? [
        '--cache', path.join(root, 'build/client/emscripten-cache'),
        '-sENVIRONMENT=node', '-sWASM_ASYNC_COMPILATION=0', '-sEXIT_RUNTIME=1',
      ] : []),
      '-Iclient', 'tests/client/settings-credits-links-probe-driver.cpp',
      ...settingsCreditsLinksSources, '-o', executable,
    ]);
    const input = observations.map(item => [
      1, ...[...item.texts, ...item.labels].map(text =>
        Buffer.from(text).toString('hex') || '-'),
      ...item.limits.map(bits), item.widthFactor, ...item.inputs.flat(),
    ].join(' ')).join('\n');
    const lines = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], `${input}\n`).trimEnd().split('\n');
    assert.equal(lines.length, observations.length);
    const mismatches = [];
    for (const [index, item] of observations.entries()) {
      const tokens = lines[index].split(' ');
      let cursor = 0;
      const count = Number(tokens[cursor++]), actions = [];
      for (let action = 0; action < count; ++action)
        actions.push({
          kind: Number(tokens[cursor++]), registrations: Number(tokens[cursor++]),
          commandBytes: Number(tokens[cursor++]),
        });
      const regions = Array.from({ length: 2 }, () => {
        if (!Number(tokens[cursor++])) return null;
        const nonempty = Number(tokens[cursor++]);
        const region = Array.from({ length: 8 }, () => Number(tokens[cursor++]));
        return nonempty ? region : [];
      });
      const raw = Buffer.from(tokens[cursor++] === '-' ? '' : tokens[cursor - 1], 'hex');
      assert.equal(cursor, tokens.length);
      item.candidate = {
        actions: actions.map(({ commandBytes, ...action }) => ({
          ...action, drawCount: linkDrawCount(raw.subarray(0, commandBytes), item.labels),
        })),
        regions, drawing: linkDrawing(raw, item.labels),
      };
      item.matches = isDeepStrictEqual(item.expected, item.candidate);
      if (!item.matches) mismatches.push({ index, ...item });
    }
    return {
      schema: 'client.settings-credits-links-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      candidateRuntime: emscripten ? 'emscripten-node' : 'native',
      transformations,
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all([
        ...settingsCreditsLinksSources, 'client/ui/settings_credits_links.hpp',
        'tests/client/settings-credits-links-probe-driver.cpp',
      ].map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Retained original Settings constructor outside natural browser startup.',
        'Controlled input facts, not a natural full-page focus or touch-router comparison.',
        'Declared text metrics; this is not browser font or pixel acceptance.',
        'Open-link effects observed at the original bridge; no external URL is opened.',
        'No gameplay, Ready action, live account or production switch is performed.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const report = await probeSettingsCreditsLinks(), output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${report.observations.length} Credits link cases; ${report.mismatches.length} mismatches.`);
  assert.equal(report.mismatches.length, 0);
}
