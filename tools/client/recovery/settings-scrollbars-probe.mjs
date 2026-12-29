import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { openSettingsContentOriginal } from './settings-content-probe.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
export const settingsScrollbarSources = [
  'client/ui/settings_scrollbars.cpp', 'client/ui/viewport.cpp',
  'client/ui/checkbox.cpp', 'client/render/canvas_commands.cpp',
  'client/input/rectangle.cpp', 'client/input/registry.cpp',
];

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

function line(item) {
  return [
    item.device, Number(item.desktop),
    ...[...item.origin, ...item.viewport, ...item.content].map(bits32),
    ...item.pixels, bits32(item.renderScale), bits32(item.padding),
    ...[...item.displayed, ...item.target, ...item.maximum, item.scale].map(bits32),
    bits64(item.lastActivity), Number(item.activity),
    bits64(item.elapsed), bits64(item.now),
    ...[item.horizontal, item.vertical].flatMap(bar => [
      bits32(bar.opacity), bar.captured ?? -2, ...bar.previous.map(bits32),
    ]),
    item.pointers.length,
    ...item.pointers.flatMap(pointer => [pointer.id, ...pointer.position.map(bits32)]),
    item.activateHorizontal ?? -2, item.activateVertical ?? -2,
    ...item.transform.map(bits32), ...item.synchronized.map(bits32),
    bits64(item.alpha), Number(item.cap), Number(item.grayscale), ...item.tint,
  ].join(' ');
}

async function openOriginal() {
  const original = await openSettingsContentOriginal();
  const { e, view, get, put, alloc } = original.state;
  const bytes = new Uint8Array(e.Nf.buffer);
  const config = original.contentRoots[0] + 4660, scroller = config + 36;
  bytes.copyWithin(scroller + 628, config, config + 28);
  assert.equal(get(scroller + 628), 1);
  const context = alloc(240), surfaceState = alloc(32), pointerStorage = alloc(384);
  put(6245128, surfaceState);
  const float = (at, value) => view().setFloat32(at, value, true);
  const observe = item => {
    float(surfaceState + 16, item.renderScale);
    float(scroller + 640, item.padding);
    bytes.fill(0, context, context + 240);
    item.transform.forEach((value, index) => float(context + index * 4, value));
    item.synchronized.forEach((value, index) =>
      float(context + 24 + index * 4, value));
    bytes[context + 48] = 1;
    put(context + 52, item.cap ? 1 : 0);
    view().setFloat64(context + 168, item.alpha, true);
    bytes[context + 192] = Number(item.grayscale);
    item.tint.forEach((value, index) => { bytes[context + 216 + index] = value; });
    item.pixels.forEach((value, index) => put(context + 220 + index * 4, value));
    put(context + 228, 77);
    for (const [offset, value] of [
      [680, item.origin[0]], [684, item.origin[1]],
      [688, item.viewport[0]], [692, item.viewport[1]],
      [696, item.content[0]], [700, item.content[1]],
      [704, item.displayed[0]], [708, item.displayed[1]],
      [712, item.maximum[0]], [716, item.maximum[1]],
      [720, item.scale], [748, item.target[0]], [752, item.target[1]],
    ]) float(scroller + offset, value);
    view().setFloat64(scroller + 768, item.lastActivity, true);
    bytes[scroller + 776] = Number(item.activity);
    bytes[5775561] = 1;
    bytes[5775560] = Number(item.device !== 0);
    bytes[5775563] = 1;
    bytes[5775562] = Number(item.device === 2);
    bytes[5775536] = Number(!item.desktop && item.device === 0);
    bytes[5775537] = Number(item.desktop);
    bytes[5440140] = 0;
    view().setFloat64(6236048, item.now, true);
    put(5438104, 37);
    const touches = item.pointers.filter(pointer => pointer.id !== -1);
    put(5438160, touches.length);
    put(5438164, 8);
    put(5438168, pointerStorage);
    bytes.fill(0, pointerStorage, pointerStorage + 384);
    touches.forEach((pointer, index) => {
      const at = pointerStorage + index * 48;
      view().setBigInt64(at, BigInt(pointer.id), true);
      pointer.position.forEach((value, axis) => float(at + 8 + axis * 4, value));
      bytes[at + 24] = 1;
    });
    put(6568132, touches.length);
    const mouse = item.pointers.find(pointer => pointer.id === -1);
    bytes[5774001] = Number(Boolean(mouse));
    [5773976, 5773980].forEach((at, axis) =>
      view().setInt32(at, mouse?.position[axis] ?? 0, true));
    for (const [bar, targetOffset, stateOffset, activated] of [
      [item.horizontal, 784, 1416, item.activateHorizontal],
      [item.vertical, 1440, 2072, item.activateVertical],
    ]) {
      const target = scroller + targetOffset;
      put(target + 448, 37);
      bytes[target + 437] = Number(activated === -1);
      put(target + 456, activated !== undefined && activated !== -1 ? 1 : 0);
      put(target + 464, 0);
      view().setBigInt64(target + 472, BigInt(activated ?? -1), true);
      view().setBigInt64(scroller + stateOffset, BigInt(bar.captured ?? -1), true);
      bytes[scroller + stateOffset + 8] = Number(bar.captured !== undefined);
      bar.previous.forEach((value, index) =>
        float(scroller + stateOffset + 16 + index * 4, value));
      float(scroller + (targetOffset === 784 ? 760 : 764), bar.opacity);
    }
    put(4648944, 0);
    e.observe_scrollbars(scroller, context, item.elapsed);
    put(5438124, 0);
    const raw = Buffer.from(bytes.slice(get(4648952),
      get(4648952) + get(4648944)));
    const output = [];
    for (const [opacity, stateOffset] of [[760, 1416], [764, 2072]]) {
      const captured = bytes[scroller + stateOffset + 8] !== 0;
      output.push(get(scroller + opacity).toString(), Number(captured).toString(),
        captured ? view().getBigInt64(scroller + stateOffset, true).toString() : '-1',
        get(scroller + stateOffset + 16).toString(),
        get(scroller + stateOffset + 20).toString());
    }
    output.push(get(scroller + 748).toString(), get(scroller + 752).toString());
    for (const [opacity, targetOffset] of [[760, 784], [764, 1440]]) {
      const visible = view().getFloat32(scroller + opacity, true) > 0.0001;
      output.push(visible && item.desktop
        ? Buffer.from(bytes.slice(scroller + targetOffset + 8,
          scroller + targetOffset + 40)).toString('hex')
        : '-');
    }
    output.push(raw.length ? raw.toString('hex') : '-');
    return { values: output, commands: decodeCanvasCommands(raw).map(command => ({
      opcode: command.opcode,
      operands: command.operands.map(operand => operand.value),
    })) };
  };
  return { original, observe };
}

export async function probeSettingsScrollbars() {
  const { original, observe } = await openOriginal(), records = [];
  const add = input => {
    const item = {
      device: 0, desktop: true, origin: [10, 20], viewport: [300, 200],
      content: [400, 900], pixels: [1280, 720], renderScale: 1, padding: 0,
      displayed: [0, 30], target: [80, 100], maximum: [0, 475], scale: 0.75,
      lastActivity: 1000, activity: true, elapsed: 16, now: 1000,
      horizontal: { opacity: 0.25, previous: [40, 80] },
      vertical: { opacity: 0.75, previous: [40, 80] },
      pointers: [], activateHorizontal: undefined, activateVertical: undefined,
      transform: [1, 0, 0, 1, 0, 0], synchronized: [0, 0, 0, 0, 0, 0],
      alpha: 0.8, cap: false, grayscale: false, tint: [0, 0, 0, 0],
      ...input,
    };
    records.push({ input: item, expected: observe(item) });
  };
  for (const device of [0, 1, 2])
    for (const desktop of device === 0 ? [false, true] : [false])
      for (const now of [999, 1500, 1500.0000001])
        for (const elapsed of [0, 0.125, 16, 100, -16])
          for (const maximum of [[0, 475], [200, 0], [0, 0]])
            add({ device, desktop, now, elapsed, maximum });
  for (const pixels of [[1920, 1080], [2560, 1440], [390, 844]])
    for (const viewport of [[300, 200], [1, 3], [600.25, 901.5]])
      for (const displayed of [[-100, -200], [0, 30], [1000, 2000]])
        for (const alpha of [-1, 0.25, 2])
          add({ pixels, viewport, displayed, alpha, maximum: [200, 475] });
  for (const axis of ['horizontal', 'vertical'])
    for (const id of [-1, 73])
      for (const missing of [false, true])
        for (const captured of [false, true])
          for (const desktop of [false, true]) {
            const pointer = { id, position: id === -1 ? [50, 100] : [50.25, 100.5] };
            add({
              desktop, maximum: [200, 475],
              pointers: missing ? [] : [pointer],
              [axis]: { opacity: 0.75, previous: [40, 80],
                ...(captured ? { captured: id } : {}) },
              [axis === 'horizontal' ? 'activateHorizontal' : 'activateVertical']: id,
            });
          }
  for (const cap of [false, true])
    for (const transform of [[1, 0, 0, 1, 0, 0], [0.7, 0, 0, 0.7, 55, -33]])
      for (const tint of [[0, 0, 0, 0], [50, 120, 17, 200]])
        add({ cap, transform, tint, maximum: [200, 475],
          synchronized: transform });
  for (const origin of [[1e8, -1e8], [-67108864, 33554432],
    [12.375, -7.8125], [1e-30, -1e-30]])
    for (const displayed of [[1, 3], [17.75, 133.375], [175, 440]])
      for (const pixels of [[1280, 720], [1920, 1080]])
        add({ origin, displayed, pixels, maximum: [200, 475] });
  for (const value of [NaN, Infinity, -Infinity, 0, -0, -1])
    for (const axis of [0, 1])
      for (const field of ['displayed', 'content', 'viewport']) {
        const item = {
          displayed: [1, 30], content: [400, 900], viewport: [300, 200],
        };
        item[field][axis] = value;
        add({ ...item, maximum: [200, 475] });
      }
  for (const scale of [NaN, Infinity, -Infinity, 0, -0, -1])
    add({ scale, maximum: [200, 475] });
  for (const device of [0, 1, 2])
    for (const desktop of device === 0 ? [false, true] : [false])
      for (const displayed of [[0, -8], [0, 0], [0, 31.25], [0, 65.1],
        [0, 1000]])
        for (const elapsed of [0, 16, 100])
          add({ padding: 8, device, desktop, elapsed, origin: [0, 20],
            viewport: [150, 90.70000457763672],
            content: [150, 155.8000030517578], scale: 1,
            maximum: [0, 65.0999984741211], displayed });
  for (const axis of ['horizontal', 'vertical'])
    for (const id of [-1, 73])
      for (const missing of [false, true])
        for (const captured of [false, true])
          for (const desktop of [false, true])
            add({ padding: 8, desktop, origin: [0, 20],
              viewport: [150, 90.70000457763672],
              content: [150, 155.8000030517578], scale: 1,
              maximum: [0, 65.0999984741211], displayed: [0, 31.25],
              pointers: missing ? [] : [{ id,
                position: id === -1 ? [141, 66] : [141.25, 66.5] }],
              [axis]: { opacity: 0.75, previous: [141, 40],
                ...(captured ? { captured: id } : {}) },
              [axis === 'horizontal' ? 'activateHorizontal' : 'activateVertical']: id });
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-scrollbars-'));
  try {
    const executable = path.join(temporary, 'candidate');
    if (!process.env.CLIENT_SCROLLBARS_DRIVER) execute(process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1',
      '-fno-fast-math', '-ffp-contract=off', '-Iclient',
      'tests/client/settings-scrollbars-probe-driver.cpp',
      ...settingsScrollbarSources, 'client/render/text_measurement.cpp',
      '-o', executable,
    ]);
    const input = `${records.map(record => line(record.input)).join('\n')}\n`;
    const output = (process.env.CLIENT_SCROLLBARS_DRIVER
      ? execute(process.execPath, [path.resolve(process.env.CLIENT_SCROLLBARS_DRIVER)], input)
      : execute(executable, [], input)).trimEnd().split('\n');
    assert.equal(output.length, records.length);
    const mismatches = [];
    const observations = records.map((record, index) => {
      const actual = output[index].split(' ');
      const expected = record.expected.values;
      const floatingState = new Set([0, 3, 4, 5, 8, 9, 10, 11]);
      const nanBits = value => (Number(value) & 0x7fffffff) > 0x7f800000;
      const finiteGeometry = [
        ...record.input.origin, ...record.input.viewport, ...record.input.content,
        ...record.input.displayed, record.input.scale, ...record.input.transform,
      ].every(Number.isFinite) && record.input.scale !== 0 &&
        record.input.content.every(value => value !== 0);
      const geometryEqual = (left, right) => {
        if (left === right) return true;
        if (left === '-' || right === '-') return false;
        const a = Buffer.from(left, 'hex'), b = Buffer.from(right, 'hex');
        return a.length === b.length && a.length === 32 &&
          Array.from({ length: 8 }, (_, index) => {
            const x = a.readUInt32LE(index * 4), y = b.readUInt32LE(index * 4);
            return x === y || nanBits(x) && nanBits(y);
          }).every(Boolean);
      };
      const commandsEqual = (left, right) => {
        if (left === right) return true;
        if (left === '-' || right === '-') return false;
        const a = decodeCanvasCommands(Buffer.from(left, 'hex'));
        const b = decodeCanvasCommands(Buffer.from(right, 'hex'));
        return a.length === b.length && a.every((command, commandIndex) => {
          const other = b[commandIndex];
          return command.opcode === other.opcode &&
            command.operands.length === other.operands.length &&
            command.operands.every((operand, operandIndex) =>
              Object.is(operand.value, other.operands[operandIndex].value));
        });
      };
      const passed = actual.length === expected.length &&
        actual.every((value, valueIndex) => {
          const other = expected[valueIndex];
          if (value === other) return true;
          if (floatingState.has(valueIndex)) return nanBits(value) && nanBits(other);
          if (valueIndex === 12 || valueIndex === 13)
            return !finiteGeometry || geometryEqual(value, other);
          return valueIndex === 14 && commandsEqual(value, other);
        });
      if (!passed) mismatches.push({ case: index, expected: record.expected.values, actual });
      return { ...record, actual, hitGeometryCompared: finiteGeometry, passed };
    });
    return {
      schema: 'client.settings-scrollbars-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: original.transformation,
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all(settingsScrollbarSources.map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      boundaries: [
        'Width-fit Settings configuration with zoom disabled only.',
        'NaN payload bits are retained in observations but are not a deterministic comparison boundary.',
        'Hit polygons compare finite nonzero-scale content only; nonfinite original paths may retain prior router geometry.',
        'Pointer ownership ordering is supplied by an explicit typed router dependency.',
        'No full content clipping, Settings page, native browser input or pixel acceptance.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const report = await probeSettingsScrollbars();
  const output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(JSON.stringify({ output, result: report.result,
    cases: report.observations.length, mismatches: report.mismatches.length }));
  assert.equal(report.result, 'local-differential-passed');
}
