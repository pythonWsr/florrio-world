import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { openAccountContentOriginal } from './account-content-original.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';
import { normalizeHomeReadyCommands } from './home-ready-composite-probe.mjs';
import { normalizeSettingsChromeResources } from './settings-chrome-probe.mjs';
import { accountContentImageDraws } from './account-content-commands.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
export const accountContentRendererSources = [
  'client/ui/account_content_renderer.cpp', 'client/ui/account_content_layout.cpp',
  'client/ui/account_controls.cpp', 'client/ui/account_text.cpp',
  'client/ui/row_transition.cpp', 'client/ui/button.cpp', 'client/ui/checkbox.cpp',
  'client/ui/text_document.cpp', 'client/browser/login_icons.cpp',
  'client/ui/login_icon_paths.cpp', 'client/render/vector_icon_cache.cpp',
  'client/render/vector_icon_path.cpp', 'client/render/vector_icon_renderer.cpp',
  'client/render/canvas_commands.cpp', 'client/render/text_measurement.cpp',
  'client/input/registry.cpp', 'client/input/rectangle.cpp',
  'client/core/localization.cpp', 'client/core/localization_format.cpp',
  'client/core/localization_data.cpp', 'client/core/content_keys.cpp',
  'client/core/numeric_format.cpp',
];
const driver = 'tests/client/account-content-renderer-probe-driver.cpp';
const floatFromBits = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(Number(value));
  return bytes.readFloatLE();
};

function execute(command, args, input) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
    maxBuffer: 128 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function cases() {
  const result = [], add = input => result.push({
    limits: [640, 608, 640, 608], transform: [1, 0, 0, 1, 0, 0],
    clip: [-10000, -10000, 20000, 20000], origin: [0, 0],
    layoutProgress: 1, visualProgress: 1, available: true,
    buttonWidth: 250, profile: true, links: [false, false, false],
    mode: 0, revealed: false, eventGeneration: 0, pinReleased: false,
    providerLabels: ['Add a Passkey', 'Sign in with Discord', 'Sign in with Apple'],
    nickname: 'Test', handle: 'account', pin: '123456',
    hovered: -1, pressed: -1, activeTouches: 0,
    alignment: 1, outerAlignment: 1, preserveReveal: false,
    linkInfo: ['Link your accounts'], ...input,
  });
  for (const limits of [
    [640, 608, 640, 608], [1280, 655, 1280, 655], [844, 390, 844, 390],
    [20, 10, 20, 10], [0, 0, 0, 0], [100, 80, 1000, 1000],
  ]) for (const transform of [
    [1, 0, 0, 1, 0, 0], [2, 0, 0, 2, 30, -20],
    [1.5, 0.25, -0.5, 1.25, 10.125, 20.75],
  ]) for (const alignment of [0, 1, 2])
    add({ name: 'geometry', limits, transform, alignment });
  for (const profile of [false, true])
    for (let mask = 0; mask < 8; ++mask)
      for (const mode of [0, 1, 2])
        add({ name: 'provider-presentation', profile, mode,
          links: [Boolean(mask & 1), Boolean(mask & 2), Boolean(mask & 4)] });
  for (const layoutProgress of [0, 0.00001, Math.fround(0.0001),
    0.125, 0.5, Math.fround(0.9999), 1])
    for (const visualProgress of [0, 0.00001, Math.fround(0.0001),
      0.125, 0.5, Math.fround(0.9999), 1])
      add({ name: 'passkey-transition', layoutProgress, visualProgress,
        available: layoutProgress !== 0.5 });
  for (const eventGeneration of [6, 7])
    for (let index = 0; index < 4; ++index)
      for (const feedback of [
        { hovered: index }, { pressed: index }, { pressed: index, activeTouches: 2 },
      ]) add({ name: 'feedback', eventGeneration, ...feedback });
  for (const profile of [false, true])
    for (const revealed of [false, true])
      for (const eventGeneration of [6, 7])
        for (const pinReleased of [false, true])
          for (const clip of [
            [-10000, -10000, 20000, 20000], [10000, 10000, 1, 1],
            [0, 0, 640, 100], [0, 330, 640, 25],
          ]) add({ name: 'pin-visibility-and-release', profile, revealed,
            eventGeneration, pinReleased, clip });
  for (const buttonWidth of [-1, 0, 75.25, 800])
    for (const limits of [[640, 608, 640, 608], [10, 20, 1000, 900]])
      add({ name: 'shared-sign-out-width', buttonWidth, limits });
  for (const clip of [
    [0, 0, 0, 0], [0, 20, 640, 0], [0, 60, 640, 40],
    [0, 180, 640, 50], [0, 220, 640, 30], [0, 260, 640, 80],
    [0, 300, 640, 200], [-100, -100, 1, 1],
  ]) for (const origin of [[0, 0], [50.125, -60.25]])
    add({ name: 'cell-culling', clip, origin });
  for (const values of [
    { nickname: '', handle: '', pin: '' },
    { nickname: '\u73a9\u5bb6', handle: '\u8d26\u6237', pin: '\u4ee3\u7801' },
    { nickname: 'n'.repeat(100), handle: 'h'.repeat(100), pin: 'p'.repeat(100) },
    { providerLabels: ['', 'D', 'A'] },
    { providerLabels: ['P'.repeat(100), 'D'.repeat(100), 'A'.repeat(100)] },
  ]) for (const revealed of [false, true])
    add({ name: 'text', ...values, revealed });
  for (const transform of [
    [1.125, -0.375, 0.625, 1.875, -71.0625, 143.8125],
    [-1.75, 0.5, 0.25, -0.875, 241.3125, -44.625],
    [0.001, 0.004, -0.003, 0.002, 10.125, 20.75],
    [512, -128, 64, 256, -13.125, 24.75],
  ]) for (const alignment of [0, 1, 2])
    for (const visualProgress of [0, 0.125, 0.5, 1])
      add({ name: 'affine-composition', transform, alignment, visualProgress });
  for (const linkInfo of [
    [], [''], ['First line', 'Second line is longer'],
    ['', 'Middle', ''], ['\u8d26\u6237', 'Unicode \u2713'],
  ]) for (const transform of [
    [1, 0, 0, 1, 0, 0], [1.5, 0.25, -0.5, 1.25, 10.125, 20.75],
  ]) for (const alignment of [0, 1, 2])
    add({ name: 'explanatory-document', linkInfo, transform, alignment });
  add({ name: 'pin-sequence-hide', revealed: false });
  add({ name: 'pin-sequence-release', preserveReveal: true,
    eventGeneration: 7, pinReleased: true });
  add({ name: 'pin-sequence-next-frame', preserveReveal: true });
  add({ name: 'pin-sequence-culled-absence', preserveReveal: true,
    profile: false, clip: [10000, 10000, 1, 1] });
  add({ name: 'pin-sequence-return', preserveReveal: true });
  add({ name: 'pin-sequence-reached-absence', preserveReveal: true, profile: false });
  add({ name: 'pin-sequence-hidden-return', preserveReveal: true });
  return result;
}

export async function probeAccountContentRenderer({
  emscripten = false, sanitize = false,
} = {}) {
  assert(!(emscripten && sanitize));
  const original = await openAccountContentOriginal();
  const inputs = cases(), expected = inputs.map(input => original.draw(input));
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-account-content-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', sanitize ? '-O1' : '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', driver, ...accountContentRendererSources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const input = inputs.map(item => [
      item.layoutProgress, item.visualProgress, Number(item.available),
      item.buttonWidth, Number(item.profile), ...item.links.map(Number),
      item.mode, Number(item.revealed), item.eventGeneration, Number(item.pinReleased),
      item.hovered, item.pressed, item.activeTouches, item.alignment, item.outerAlignment,
      Number(item.preserveReveal),
      ...item.limits, ...item.clip, ...item.origin, ...item.transform,
      ...[item.nickname, item.handle, item.pin, ...item.providerLabels].map(JSON.stringify),
      item.linkInfo.length, ...item.linkInfo.map(JSON.stringify),
    ].join(' ')).join('\n') + '\n';
    const lines = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], input).trimEnd().split('\n');
    assert.equal(lines.length, inputs.length);
    const paths = new Map(), mismatches = [];
    const observations = lines.map((line, index) => {
      const fields = line.split(' ');
      assert.equal(fields.length, 10);
      const raw = Buffer.from(fields[9], 'hex');
      const commands = decodeCanvasCommands(raw).map(command => ({
        opcode: command.opcode, operands: command.operands.map(operand => operand.value),
      }));
      const candidate = {
        measured: fields.slice(0, 6).map(floatFromBits),
        registrations: Number(fields[6]), revealedAfter: Boolean(Number(fields[7])),
        registrationOrder: JSON.parse(fields[8]),
        drawCommands: normalizeHomeReadyCommands(commands),
        resources: normalizeSettingsChromeResources(commands, 77, paths),
        imageDraws: accountContentImageDraws(commands),
      };
      const observed = Object.fromEntries(Object.keys(candidate)
        .map(key => [key, expected[index][key]]));
      const matches = isDeepStrictEqual(observed, candidate);
      const row = { input: inputs[index], matches, original: observed, candidate };
      if (!matches) mismatches.push({ index, ...row });
      return row;
    });
    return {
      schema: 'client.account-content-renderer-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: original.transformation,
      runtime: emscripten ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      candidateSources: await Promise.all([
        ...accountContentRendererSources, 'client/ui/account_content_renderer.hpp', driver,
      ].map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'The entire unchanged original content renderer executes with constructed child fixtures, not natural root construction.',
        'Profile, provider dimensions/labels, literal explanatory document, cached capability, transitions and input flags are synthetic.',
        'Synthetic half-font-size-per-codepoint measurement is not browser pixel or real font acceptance.',
        'Provider releases and sign-out authorization are not executed; their effects remain with the application owner.',
        'Page shell/scroll/controller ownership, natural input, live credentials, Ready and gameplay are not accepted.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeAccountContentRenderer({
    emscripten: process.argv.includes('--emscripten'),
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
