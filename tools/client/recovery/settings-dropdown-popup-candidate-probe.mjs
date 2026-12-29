import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';
import { openSettingsDropdownOriginal } from './settings-dropdown-probe.mjs';
import { settingsDropdownSources } from './settings-dropdown-candidate-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/settings-dropdown-popup-driver.cpp';
const keys = ['realm', 'quality', 'language'];
const focuses = ['none', 'control', 'scroll', 'scrollFirst', 'scrollSecond'];

function execute(command, args, input) {
  const result = spawnSync(command, args, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 128 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function bits32(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
}

function bits64(value) {
  const bytes = Buffer.alloc(8);
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString();
}

function inputLine(item) {
  const f = item.fixture, motion = f.motion;
  return [
    keys.indexOf(item.key), item.selected, item.hover, Number(item.hoverInitialized),
    focuses.indexOf(item.focus), Number(item.up), Number(item.down),
    bits32(f.height), Number(f.fillWidth), Number(f.fitOptions),
    ...f.anchor.map(bits32), ...f.transform.map(bits32), ...f.fill,
    bits64(f.elapsed), bits64(f.now), ...f.pixels, bits32(f.renderScale),
    f.device, Number(f.desktop), bits64(f.alpha), Number(f.join), Number(f.cap),
    ...[...motion.displayed, ...motion.target, ...motion.velocity,
      motion.scale, motion.maximumScale, motion.targetScale].map(bits32),
    bits64(motion.lastActivity), Number(motion.activityPending),
    ...f.opacity.map(bits32), Number(f.touchPhysics), Number(f.currentInput),
    Number(f.direct), Number(f.wheelTarget), bits64(f.wheel),
    Number(Boolean(f.movement)), ...(f.movement ?? [0, 0]).map(bits32),
    Number(f.horizontalDragged), Number(f.verticalDragged),
    ...item.pointer.map(bits32), Number(item.pointerHeld), Number(item.activateMouse),
    f.touches.length, ...f.touches.flatMap(touch =>
      [touch.id, ...touch.position.map(bits32), Number(touch.active ?? true)]),
    f.activatedTouches.length, ...f.activatedTouches,
    Number(Boolean(f.carriedClip)), ...(f.carriedClip ?? [0, 0, 0, 0]).map(bits32),
  ].join(' ');
}

function firstDifference(expected, actual) {
  const left = decodeCanvasCommands(Buffer.from(expected, 'hex'));
  const right = decodeCanvasCommands(Buffer.from(actual, 'hex'));
  for (let index = 0; index < Math.max(left.length, right.length); ++index) {
    if (!isDeepStrictEqual(left[index], right[index]))
      return { index, expected: left[index] ?? null, candidate: right[index] ?? null };
  }
  return null;
}

export async function probeSettingsDropdownPopupCandidate() {
  assert(!(process.env.CLIENT_DROPDOWN_POPUP_DRIVER &&
    process.env.CLIENT_DROPDOWN_POPUP_NATIVE_DRIVER),
  'Select a wasm or native popup driver, not both');
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-dropdown-popup-'));
  try {
    const executable = path.join(temporary, 'candidate');
    if (!process.env.CLIENT_DROPDOWN_POPUP_DRIVER &&
        !process.env.CLIENT_DROPDOWN_POPUP_NATIVE_DRIVER) execute(process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', driver, ...settingsDropdownSources, '-o', executable,
    ]);
    const observations = [], transformations = [];
    for (const textWidthFactor of [0.35, 0.5, 0.9]) {
      const original = await openSettingsDropdownOriginal({ textWidthFactor });
      transformations.push(original.transformation);
      const records = [];
      const add = input => {
        const { fixture = {}, ...rest } = input;
        const item = {
          category: 'focus-and-keyboard',
          key: 'realm', selected: 0, hover: 0, hoverInitialized: false,
          focus: 'control', up: false, down: false, pointer: [-1000, -1000],
          pointerHeld: false, activateMouse: false, ...rest,
          fixture: {
            height: 20, fillWidth: true, fitOptions: false,
            anchor: [0, 0, 1, 1, 150], transform: [1, 0, 0, 1, 0, 0],
            fill: [221, 221, 221], elapsed: 16, now: 1000,
            pixels: [1280, 720], renderScale: 1, device: 0, desktop: true,
            alpha: 1, join: false, cap: false, opacity: [0, 0],
            touchPhysics: false, currentInput: true, direct: false,
            wheelTarget: false, wheel: 0, horizontalDragged: false,
            verticalDragged: false, touches: [], activatedTouches: [], ...fixture,
            motion: {
              displayed: [0, 0], target: [0, 0], velocity: [0, 0],
              scale: 1, maximumScale: 1, targetScale: 1,
              lastActivity: 0, activityPending: false, ...fixture.motion,
            },
          },
        };
        let result;
        try {
          result = original.drawPopup({ ...item, popupFixture: item.fixture });
        } catch (cause) {
          throw new Error(`Original popup fixture failed: ${JSON.stringify({
            textWidthFactor, index: records.length, input: item,
          })}`, { cause });
        }
        records.push({ input: item, expected: {
          commandsHex: result.commandsHex,
          after: { ...result.after,
            focus: result.after.focus === 0 ? 0 : focuses.indexOf(item.focus) },
          layoutBits: item.focus === 'none' ? null : result.scrollLayout.map(bits32),
          motionBits: result.motionBits, scrollbarBits: result.scrollbarBits,
          contextBits: result.contextBits,
        } });
      };
      for (const key of keys) {
        for (const focus of focuses) add({ key, focus });
        for (const selected of [0, key === 'language' ? 7 : 2, 0xffffffff])
          for (const [up, down] of [[false, false], [true, false], [false, true], [true, true]])
            add({ key, selected, up, down });
        const count = key === 'realm' ? 4 : key === 'quality' ? 3 : 8;
        for (const height of [0, 13.25, 20, 48])
          for (const fillWidth of [false, true])
            for (const fitOptions of [false, true])
              for (const width of [-5, 0, 150, 321.25])
                add({ category: 'sizing', key,
                  fixture: { height, fillWidth, fitOptions,
                    anchor: [0, 0, 1, 1, width] } });
        for (const selected of [0, count - 1, count, 0xffffffff])
          for (const hover of [0, count - 1, 0xffffffff])
            for (const hoverInitialized of [false, true])
              for (const [up, down] of [[false, false], [true, false],
                [false, true], [true, true]])
                add({ category: 'retained-hover', key, selected, hover,
                  hoverInitialized, up, down });
        for (const anchor of [
          [0, 0, 1, 1, 150], [-25.5, 12.75, 0.5, 0.75, 150],
          [12.3, -7.7, 1.7, 0.85, 99.25], [500, 250, 2, 2, 350],
          [3, 4, -1, 1, 150], [3, 4, 1, -1, 150],
          [3, 4, -0.75, -1.5, 150],
        ])
          for (const transform of [[1, 0, 0, 1, 0, 0],
            [0.75, -0.25, 0.4, 1.5, 12.3, -7.7],
            [-1, 0, 0, -1, 500, 500], [0, -0, -0, 0, -0, 0]])
            add({ category: 'anchor-transform', key, fixture: { anchor, transform } });
        for (const fill of [[221, 221, 221], [0, 0, 0], [255, 255, 255],
          [12, 145, 230], [254, 1, 127]])
          for (const alpha of [0, 0.37, 1])
            for (const [join, cap] of [[false, false], [false, true],
              [true, false], [true, true]])
              add({ category: 'paint-state', key, fixture: { fill, alpha, join, cap } });
        for (const pointer of [[-1, 30], [0, 30], [1, 19], [1, 20], [1, 23],
          [1, 24], [1, 26], [10, 40], [10, 42], [10, 43], [10, 60],
          [10, 79], [10, 98], [10, 110], [10, 111], [10, 120],
          [149, 30], [150, 30], [151, 30]])
          for (const pointerHeld of [false, true])
            for (const activateMouse of [false, true])
              for (const currentInput of [false, true])
                add({ category: 'mouse-activation', key, pointer, pointerHeld,
                  activateMouse, fixture: { currentInput } });
        for (const fixture of [
          { touches: [{ id: 5, position: [10, 45] }], activatedTouches: [5] },
          { touches: [{ id: 5, position: [10, 45], active: false }],
            activatedTouches: [5] },
          { touches: [{ id: 5, position: [10, 45] }], activatedTouches: [6] },
          { touches: [{ id: 5, position: [10, 45] },
            { id: 6, position: [10, 65] }], activatedTouches: [5, 6] },
          { touches: [{ id: 5, position: [10, 45] },
            { id: 6, position: [10, 65] }], activatedTouches: [6, 5] },
          { touches: [{ id: 5, position: [-10, -10] },
            { id: 6, position: [10, 65] }], activatedTouches: [5, 6] },
          { touches: [{ id: 5, position: [10, 45], active: false },
            { id: 6, position: [10, 65] }], activatedTouches: [5, 6] },
          { touches: [{ id: 5, position: [10, 45] },
            { id: 6, position: [10, 65] }], activatedTouches: [99, 6, 5] },
        ])
          for (const [pointerHeld, activateMouse] of [[false, false],
            [false, true], [true, true]])
            add({ category: 'touch-ordering', key, pointer: [10, 30],
              pointerHeld, activateMouse, fixture });
        for (const x of [-0.01, 0, 0.01, 150, 150.01])
          for (const y of [19.99, 20, 23.49, 23.5, 23.51, 42.09, 42.1,
            42.11, 110.69, 110.7, 110.71])
            add({ category: 'touch-hit-boundaries', key,
              fixture: { touches: [{ id: 5, position: [x, y] }],
                activatedTouches: [5] } });
        for (const carriedClip of [[0, 0, 150, 200], [0, 0, 150, 40],
          [0, 40, 150, 5], [20, 20, 20, 40], [10, 45, 0, 0],
          [1000, 1000, 10, 10], [150, 200, -150, -200]])
          for (const pointer of [[10, 30], [10, 45], [20, 45], [30, 60]])
            add({ category: 'carried-clip', key, pointer, pointerHeld: true,
              activateMouse: true, fixture: { carriedClip } });
        for (const motion of [
          {}, { displayed: [-8, -20], target: [-5, -30] },
          { displayed: [5, 40], target: [10, 60], velocity: [-4, 7] },
          { displayed: [1000, 1000], target: [1000, 1000], velocity: [3, -6] },
          { scale: 0.75, maximumScale: 1.5, targetScale: 1.25,
            lastActivity: 750, activityPending: true },
          { displayed: [2, 31.25], target: [2, 31.25], scale: 2,
            maximumScale: 3, targetScale: 2 },
        ])
          for (const elapsed of [0, 16, 150])
            for (const touchPhysics of [false, true])
              for (const direct of [false, true])
                add({ category: 'scroll-motion', key,
                  fixture: { motion, elapsed, touchPhysics, direct,
                    opacity: [0.31, 0.67] } });
        for (const wheel of [-120, -1, 0, 1, 120])
          for (const wheelTarget of [false, true])
            for (const direct of [false, true])
              for (const touchPhysics of [false, true])
                add({ category: 'wheel', key,
                  fixture: { wheel, wheelTarget, direct, touchPhysics } });
        for (const movement of [[0, 0], [1.25, -2.75], [-30, 10]])
          for (const currentInput of [false, true])
            for (const direct of [false, true])
              for (const touchPhysics of [false, true])
                add({ category: 'pointer-motion', key,
                  pointer: [40, 80], pointerHeld: true,
                  fixture: { movement, currentInput, direct, touchPhysics,
                    motion: { target: [0, 20], displayed: [0, 15] } } });
        for (const pixels of [[0, 0], [390, 844], [1280, 720], [2560, 1440]])
          for (const renderScale of [0.75, 1.5])
            for (const device of [0, 1, 2])
              for (const desktop of [false, true])
                add({ category: 'scrollbar-density', key,
                  fixture: { pixels, renderScale, device, desktop,
                    opacity: [0.5, 0.5] } });
      }
      const input = `${textWidthFactor}\n${records.map(item => inputLine(item.input)).join('\n')}\n`;
      const output = (process.env.CLIENT_DROPDOWN_POPUP_DRIVER
        ? execute(process.execPath, [path.resolve(process.env.CLIENT_DROPDOWN_POPUP_DRIVER)], input)
        : execute(process.env.CLIENT_DROPDOWN_POPUP_NATIVE_DRIVER ?? executable, [], input))
        .trimEnd().split('\n');
      assert.equal(output.length, records.length);
      for (const [index, record] of records.entries()) {
        const candidate = JSON.parse(output[index]);
        const matches = isDeepStrictEqual(candidate, record.expected);
        observations.push({ textWidthFactor, ...record, candidate, matches,
          ...(matches ? {} : { firstCommandDifference: firstDifference(
            record.expected.commandsHex, candidate.commandsHex) }) });
      }
    }
    const mismatches = observations.filter(item => !item.matches);
    return {
      schema: 'client.settings-dropdown-popup-candidate-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformations, observations, mismatches,
      caseCounts: Object.fromEntries([...new Set(observations.map(
        item => item.input.category))].map(category => [category,
        observations.filter(item => item.input.category === category).length])),
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      candidateSources: await Promise.all([driver, 'client/ui/settings_dropdown.hpp',
        'client/ui/settings_scrollbars.hpp',
        ...settingsDropdownSources].map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      limitations: [
        'Original constructor regions and explicit routing facts are local fixtures, not natural browser navigation.',
        'Complete Canvas bytes and retained float state are compared; fixture text widths are not browser font acceptance.',
        'Pointer ownership generation and activated touch filtering remain supplied by the input router.',
        'No preference callback, storage, reconnect, authorization or Ready/gameplay action is invoked.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const report = await probeSettingsDropdownPopupCandidate();
  const output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(JSON.stringify({ output, cases: report.observations.length,
    mismatches: report.mismatches.length }));
  if (report.mismatches.length) process.exitCode = 1;
}
