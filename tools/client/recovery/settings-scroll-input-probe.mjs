import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { Reader } from './wasm-inventory.mjs';
import { addFunctionExports, sections } from './original-runner.mjs';
import { makeWorld } from './world-probe.mjs';
import { openSettingsContentOriginal } from './settings-content-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
export const settingsScrollInputSources = [
  'client/ui/settings_scroll_input.cpp', 'client/ui/settings_scroll.cpp',
];

function execute(command, args, input) {
  const result = spawnSync(command, args, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 32 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function leb(value) {
  const output = [];
  do {
    const byte = value % 128;
    value = Math.floor(value / 128);
    output.push(byte | (value ? 128 : 0));
  } while (value);
  return Buffer.from(output);
}

function bits(value, double = false) {
  const bytes = Buffer.alloc(double ? 8 : 4);
  if (double) {
    bytes.writeDoubleLE(value);
    return bytes.readBigUInt64LE().toString();
  }
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE().toString();
}

function appendGeometry(wasm) {
  const inventory = sections(wasm), functions = inventory.find(item => item.id === 3);
  const code = inventory.find(item => item.id === 10);
  const declarations = new Reader(wasm, functions.payload, functions.end);
  const count = declarations.unsigned(), typesBegin = declarations.offset;
  const types = Array.from({ length: count }, () => declarations.unsigned());
  declarations.done();
  const reader = new Reader(wasm, code.payload, code.end);
  assert.equal(reader.unsigned(), count);
  const bodiesBegin = reader.offset, hashes = [];
  let locals;
  for (let index = 0; index < count; ++index) {
    const length = reader.unsigned(), begin = reader.offset;
    const body = reader.take(length);
    hashes.push(sha256(body));
    if (index + 362 === 3692) {
      assert.equal(begin, 3462847);
      const localReader = new Reader(body);
      assert.deepEqual(localReader.vector(item => [item.unsigned(), item.byte()]),
        [[16, 0x7f], [20, 0x7d], [5, 0x7c], [1, 0x7e]]);
      locals = body.subarray(0, localReader.offset);
    }
  }
  reader.done();
  assert(locals);
  const regions = [
    { role: 'absolute-content-transform', begin: 0x34de73, end: 0x34df82 },
    { role: 'content-local-clip', begin: 0x34dff8, end: 0x34e052 },
  ];
  const op = (code, value) => Buffer.concat([Buffer.from([code]), leb(value)]);
  const local = value => op(0x20, value), assign = value => op(0x21, value);
  const constant = value => op(0x41, value);
  const setup = Buffer.concat([
    local(1), assign(7),
    local(1), constant(240), Buffer.from([0x6a]), assign(3),
  ]);
  const clipSetup = Buffer.concat([
    local(3), constant(1608), Buffer.from([0x6a]), assign(11),
    local(3), constant(1616), Buffer.from([0x6a]), assign(6),
  ]);
  const body = Buffer.concat([locals, setup,
    wasm.subarray(regions[0].begin, regions[0].end), clipSetup,
    wasm.subarray(regions[1].begin, regions[1].end), Buffer.from([0x0b])]);
  const replacements = new Map([
    [3, Buffer.concat([leb(count + 1), wasm.subarray(typesBegin, functions.end),
      leb(types[3692 - 362])])],
    [10, Buffer.concat([leb(count + 1), wasm.subarray(bodiesBegin, code.end),
      leb(body.length), body])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(item => {
    const payload = replacements.get(item.id);
    return payload ? Buffer.concat([Buffer.from([item.id]), leb(payload.length), payload])
      : wasm.subarray(item.start, item.end);
  })]);
  const patched = addFunctionExports(appended, {
    observe_scrollGeometry: 362 + count,
    observe_constructWorld: 1514,
  });
  const after = sections(patched.bytes);
  const nextCode = after.find(item => item.id === 10);
  const verification = new Reader(patched.bytes, nextCode.payload, nextCode.end);
  assert.equal(verification.unsigned(), count + 1);
  for (const digest of hashes)
    assert.equal(sha256(verification.take(verification.unsigned())), digest);
  const preservedSections = inventory.filter(item => ![3, 7, 10].includes(item.id))
    .map(item => {
      const next = after.find(candidate => candidate.id === item.id);
      const digest = sha256(wasm.subarray(item.start, item.end));
      assert.equal(sha256(patched.bytes.subarray(next.start, next.end)), digest);
      return { section: item.id, sha256: digest };
    });
  return { bytes: patched.bytes, transformation: {
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(hashes.join('\n'))),
    preservedSections, regions: regions.map(item => ({
      ...item, sha256: sha256(wasm.subarray(item.begin, item.end)),
    })), setupHex: setup.toString('hex'), clipSetupHex: clipSetup.toString('hex'),
    appendedBodySha256: sha256(body), instrumentedSha256: sha256(patched.bytes),
  } };
}

async function openGeometryOriginal() {
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = appendGeometry(wasm);
  const state = await makeWorld(await WebAssembly.compile(patched.bytes));
  const { e, alloc, view, get } = state;
  const owner = alloc(5500), output = alloc(2500);
  const observe = item => {
    for (const [offset, value] of [
      [5376, item.origin[0]], [5380, item.origin[1]],
      [5384, item.viewport[0]], [5388, item.viewport[1]],
      [5400, item.displayed[0]], [5404, item.displayed[1]],
      [5416, item.scale],
    ]) view().setFloat32(owner + offset, value, true);
    e.observe_scrollGeometry(owner, output);
    return [...Array.from({ length: 6 }, (_, i) => get(output + i * 4)),
      ...[1604, 1608, 1612, 1616].map(offset => get(output + 240 + offset))].map(String);
  };
  return { observe, transformation: patched.transformation };
}

async function openCaptureOriginal() {
  const original = await openSettingsContentOriginal();
  const { e, view, get, put, alloc } = original.state;
  const bytes = new Uint8Array(e.Nf.buffer);
  const config = original.contentRoots[0] + 4660, scroller = config + 36;
  const rectangle = alloc(432), touches = alloc(48 * 8);
  e.observe_rectangle(rectangle, 6243872, 10, 20, 300, 200);
  const observe = item => {
    const floats = [
      [704, item.displayed[0]], [708, item.displayed[1]],
      [748, item.target[0]], [752, item.target[1]],
      [728, item.velocity[0]], [732, item.velocity[1]],
      [720, item.scale], [724, item.maximumScale], [756, item.targetScale],
      [672, item.previous[0]], [676, item.previous[1]],
    ];
    for (const [offset, value] of floats)
      view().setFloat32(scroller + offset, value, true);
    view().setFloat64(scroller + 768, 123, true);
    bytes[scroller + 776] = 1;
    put(5438104, 37);
    put(scroller + 448, item.current ? 37 : 36);
    bytes[scroller + 436] = Number(item.selected !== -2);
    bytes[scroller + 438] = 0;
    put(scroller + 456, 0);
    bytes[scroller + 1424] = 0;
    bytes[scroller + 2080] = 0;
    put(scroller + 568, Number(item.selected !== -2));
    put(scroller + 576, 0);
    view().setBigInt64(scroller + 584, BigInt(item.selected), true);
    view().setBigInt64(scroller + 656, BigInt(item.captured), true);
    bytes[scroller + 664] = Number(item.captured !== -2);
    const mouse = item.pointers.find(pointer => pointer.id === -1);
    bytes[5774001] = Number(Boolean(mouse));
    put(5773976, mouse?.position[0] ?? 0);
    put(5773980, mouse?.position[1] ?? 0);
    const liveTouches = item.pointers.filter(pointer => pointer.id !== -1);
    put(5438160, liveTouches.length);
    put(5438168, touches);
    liveTouches.forEach((pointer, index) => {
      const at = touches + index * 48;
      view().setBigInt64(at, BigInt(pointer.id), true);
      pointer.position.forEach((value, axis) =>
        view().setFloat32(at + 8 + axis * 4, value, true));
    });
    bytes[5775561] = 1;
    bytes[5775560] = Number(item.touch);
    bytes[5775536] = 0;
    bytes[5775537] = 1;
    put(6568132, 0);
    put(5438092, 0);
    view().setFloat64(5773992, 0, true);
    e.observe_scrollUpdate(scroller, item.elapsed, rectangle, 400, 900, 0, config);
    put(5438124, 0);
    return [
      bytes[scroller + 664] ? view().getBigInt64(scroller + 656, true).toString() : '-2',
      ...[672, 676, 704, 708, 748, 752, 728, 732, 712, 716, 720, 724, 756]
        .map(offset => get(scroller + offset).toString()),
      view().getBigUint64(scroller + 768, true).toString(),
      Number(bytes[scroller + 776] !== 0).toString(),
    ];
  };
  return { observe, transformation: original.transformation };
}

function inputLine(item) {
  if (item.mode === 'G')
    return ['G', ...[...item.origin, ...item.viewport, ...item.displayed, item.scale]
      .map(value => bits(value))].join(' ');
  return [
    'C', Number(item.touch), Number(item.current), bits(item.elapsed, true),
    item.selected, item.pointers.length,
    ...item.pointers.flatMap(pointer => [pointer.id, ...pointer.position.map(value => bits(value))]),
    item.captured, ...[...item.previous, ...item.displayed, ...item.target,
      ...item.velocity, item.scale, item.maximumScale, item.targetScale]
      .map(value => bits(value)),
  ].join(' ');
}

function equal(item, left, right) {
  return left.length === right.length && left.every((value, index) => {
    if (value === right[index]) return true;
    if (item.mode !== 'G') return false;
    const nan = bits => (Number(bits) & 0x7fffffff) > 0x7f800000;
    return nan(value) && nan(right[index]);
  });
}

export async function probeSettingsScrollInput({ candidate, runner } = {}) {
  const capture = await openCaptureOriginal(), geometry = await openGeometryOriginal();
  const records = [];
  const add = overrides => {
    const input = {
      mode: 'C', touch: true, current: true, elapsed: 16,
      selected: 10, captured: -2, previous: [123, 234],
      pointers: [{ id: -1, position: [40, 80] },
        { id: 10, position: [32.25, 64.5] }, { id: 20, position: [-15, 100] }],
      displayed: [20, 30], target: [80, 100], velocity: [0.25, -0.5],
      scale: 1.25, maximumScale: 1.5, targetScale: 2, ...overrides,
    };
    records.push({ input, expected: capture.observe(input) });
  };
  for (const touch of [false, true])
    for (const current of [false, true])
      for (const elapsed of [0.125, 16, 100, -16])
        for (const selected of [-2, -1, 10, 20])
          for (const captured of [-2, -1, 10, 20, 99])
            add({ touch, current, elapsed, selected, captured });
  for (const previous of [[0, -0], [-30, 500], [1e10, -1e10]])
    for (const captured of [-1, 10, 20])
      for (const selected of [-1, 10, 20])
        add({ previous, captured, selected });
  for (const origin of [[10, 20], [-0, 0], [-5, 300]])
    for (const viewport of [[300, 200], [0, -0], [-10, 500]])
      for (const displayed of [[20, 45], [-0, 0], [-100, 10000]])
        for (const scale of [0, -0, 0.75, 1, 2, -1, Infinity, NaN]) {
          const input = { mode: 'G', origin, viewport, displayed, scale };
          records.push({ input, expected: geometry.observe(input) });
        }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-scroll-input-'));
  try {
    if (!candidate) {
      candidate = path.join(temporary, 'candidate');
      execute(process.env.CXX ?? 'c++', [
        '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
        '-fno-fast-math', '-ffp-contract=off', '-Iclient',
        'tests/client/settings-scroll-input-probe-driver.cpp',
        ...settingsScrollInputSources, '-o', candidate,
      ]);
    }
    const output = execute(runner ?? candidate, runner ? [candidate] : [],
      `${records.map(item => inputLine(item.input)).join('\n')}\n`)
      .trimEnd().split('\n').map(line => line.trimEnd().split(' '));
    assert.equal(output.length, records.length);
    const observations = records.map((record, index) => ({
      ...record, candidate: output[index],
      matches: equal(record.input, record.expected, output[index]),
    }));
    const mismatches = observations.filter(item => !item.matches);
    return {
      schema: 'client.settings-scroll-input-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformations: { capture: capture.transformation, geometry: geometry.transformation },
      sources: await Promise.all([...settingsScrollInputSources,
        'tests/client/settings-scroll-input-probe-driver.cpp',
        'tools/client/recovery/settings-scroll-input-probe.mjs'].map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      candidateSha256: sha256(await fs.readFile(candidate)), observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'The router supplies an already-resolved sole active pointer and its live position.',
        'Two-pointer gesture side effects, pointer acquisition routing and clip-path ownership remain separate.',
        'Geometry uses retained expression slices; capture executes the entire unchanged original scroll function.',
        'Float NaN payloads are compared by classification; other geometry and state values compare stored bits.',
        'No natural browser input, full Settings page, server action or Ready click is exercised.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv[2], '--out');
  assert.equal(process.argv.length, 4);
  const report = await probeSettingsScrollInput();
  const output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(JSON.stringify({ output, result: report.result,
    cases: report.observations.length, mismatches: report.mismatches.length }));
  if (report.mismatches.length) process.exitCode = 1;
}
