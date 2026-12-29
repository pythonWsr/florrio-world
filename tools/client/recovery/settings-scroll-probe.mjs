import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { openSettingsContentOriginal } from './settings-content-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
export const settingsScrollSources = ['client/ui/settings_scroll.cpp'];

function execute(command, args, input) {
  const result = spawnSync(command, args, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 32 * 1024 * 1024,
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

function originalMotion(state, scroller) {
  const { get, view } = state;
  return [
    ...[704, 708, 748, 752, 728, 732, 712, 716, 720, 724, 756]
      .map(offset => get(scroller + offset).toString()),
    view().getBigUint64(scroller + 768, true).toString(),
    Number(view().getUint8(scroller + 776) !== 0).toString(),
  ];
}

function inputLine(item) {
  return [
    ...[item.touch, item.current, item.direct, item.wheelTarget,
      item.pointer, item.horizontal, item.vertical].map(Number),
    ...[...item.viewport, ...item.content].map(bits32),
    bits64(item.elapsed), bits64(item.wheel),
    ...[...item.movement, ...item.displayed, ...item.target, ...item.velocity,
      item.scale, item.maximumScale, item.targetScale].map(bits32),
    bits64(item.lastActivity), Number(item.activityPending),
  ].join(' ');
}

async function openOriginal() {
  const original = await openSettingsContentOriginal();
  const { e, view, get, put, alloc } = original.state;
  const bytes = new Uint8Array(e.Nf.buffer);
  const config = original.contentRoots[0] + 4660, scroller = config + 36;
  assert.equal(get(config), 1);
  assert.equal(bytes[config + 4], 0);
  const rectangle = alloc(432);
  e.observe_rectangle(rectangle, 6243872, 10, 20, 300, 200);
  const bounds = get(rectangle + 412);
  assert.equal(bytes[rectangle + 420], 1);
  assert(bounds > 0);
  const observe = item => {
    for (const [index, value] of item.viewport.entries())
      view().setFloat32(bounds + 68 + index * 4, [10, 20][index] + value, true);
    for (const [offset, value] of [
      [704, item.displayed[0]], [708, item.displayed[1]],
      [748, item.target[0]], [752, item.target[1]],
      [728, item.velocity[0]], [732, item.velocity[1]],
      [720, item.scale], [724, item.maximumScale], [756, item.targetScale],
      [672, 40 + item.movement[0]], [676, 80 + item.movement[1]],
    ]) view().setFloat32(scroller + offset, value, true);
    view().setFloat64(scroller + 768, item.lastActivity, true);
    bytes[scroller + 776] = Number(item.activityPending);
    put(5438104, 37);
    put(scroller + 448, item.current ? 37 : 36);
    bytes[scroller + 436] = Number(item.direct);
    bytes[scroller + 438] = 0;
    put(scroller + 456, 0);
    bytes[scroller + 1424] = Number(item.horizontal);
    bytes[scroller + 2080] = Number(item.vertical);
    put(scroller + 568, Number(item.pointer));
    view().setBigInt64(scroller + 584, -1n, true);
    view().setBigInt64(scroller + 656, -1n, true);
    bytes[scroller + 664] = Number(item.pointer);
    bytes[5774001] = Number(item.pointer);
    put(5773976, 40);
    put(5773980, 80);
    bytes[5775561] = 1;
    bytes[5775560] = Number(item.touch);
    bytes[5775536] = 0;
    bytes[5775537] = 1;
    put(6568132, 0);
    put(5438092, item.wheelTarget ? scroller : 0);
    view().setFloat64(5773992, item.wheel, true);
    e.observe_scrollUpdate(scroller, item.elapsed, rectangle,
      ...item.content, 0, config);
    put(5438124, 0);
    return originalMotion(original.state, scroller);
  };
  return { original, observe };
}

export async function probeSettingsScroll() {
  const { original, observe } = await openOriginal(), records = [];
  const add = input => {
    const item = {
      touch: false, current: true, direct: false, wheelTarget: true,
      pointer: false, horizontal: false, vertical: false,
      viewport: [300, 200], content: [400, 900], elapsed: 16,
      wheel: 0, movement: [0, 0], displayed: [20, 30],
      target: [80, 100], velocity: [0.25, -0.5],
      scale: 1.25, maximumScale: 1.5, targetScale: 2,
      lastActivity: 123, activityPending: true, ...input,
    };
    records.push({ input: item, expected: observe(item) });
  };
  for (const touch of [false, true]) {
    for (const viewport of [[300, 200], [120, 500], [640, 608]]) {
      for (const content of [[400, 900], [400, 50], [120, 500]]) {
        for (const elapsed of [0, 0.125, 16, 100, 1000, -16]) {
          for (const [current, direct, wheelTarget, horizontal, vertical] of [
            [true, false, true, false, false],
            [false, false, true, false, false],
            [true, true, true, false, false],
            [true, false, false, true, false],
            [true, false, false, false, true],
          ]) {
            for (const wheel of [-2, 0, 1])
              add({ touch, viewport, content, elapsed, current, direct,
                wheelTarget, horizontal, vertical, wheel });
          }
        }
      }
    }
  }
  for (const touch of [false, true]) {
    for (const elapsed of [0.125, 16, 100, -16]) {
      for (const movement of [[0, 0], [15.25, -40.5], [-75, 160]]) {
        for (const target of [[0, 0], [-20, -50], [1000, 2000]])
          add({ touch, elapsed, movement, target, pointer: true, direct: true });
      }
    }
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-scroll-'));
  try {
    const executable = path.join(temporary, 'candidate');
    execute(process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-fast-math', '-ffp-contract=off', '-Iclient',
      'tests/client/settings-scroll-probe-driver.cpp',
      ...settingsScrollSources, '-o', executable,
    ]);
    const output = execute(executable, [], `${records.map(item =>
      inputLine(item.input)).join('\n')}\n`).trimEnd().split('\n');
    assert.equal(output.length, records.length);
    const mismatches = [];
    const observations = records.map((item, index) => {
      const candidate = output[index].split(' ');
      const matches = candidate.every((value, at) => value === item.expected[at]);
      const result = { index, ...item, candidate, matches };
      if (!matches) mismatches.push(result);
      return result;
    });
    return {
      schema: 'client.settings-scroll-motion-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: original.transformation,
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all(settingsScrollSources.map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Only the Settings width-fit, disabled-zoom configuration is selected.',
        'Motion receives normalized one-pointer deltas; input capture is not restored here.',
        'Original input generation, mouse ownership and wheel values are controlled fixtures.',
        'No scrollbar drawing, input clipping or page route is established.',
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
  const report = await probeSettingsScroll();
  const output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(JSON.stringify({ output, result: report.result,
    cases: report.observations.length, mismatches: report.mismatches.length }));
  if (report.mismatches.length) process.exitCode = 1;
}
