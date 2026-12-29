import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports, sections } from './original-runner.mjs';
import { Reader } from './wasm-inventory.mjs';
import { makeWorld } from './world-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));

function leb(value) {
  const output = [];
  do {
    const next = value % 128;
    value = Math.floor(value / 128);
    output.push(next | (value ? 128 : 0));
  } while (value);
  return Buffer.from(output);
}

function bits(value, width = 4) {
  const bytes = Buffer.alloc(width);
  if (width === 4) {
    bytes.writeFloatLE(value);
    return bytes.readUInt32LE().toString(16);
  }
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString(16);
}

function sameBits(left, right, width = 4) {
  const a = Buffer.alloc(width), b = Buffer.alloc(width);
  const parse = (buffer, value) => {
    if (width === 4) {
      buffer.writeUInt32LE(Number.parseInt(value, 16));
      return buffer.readFloatLE();
    }
    buffer.writeBigUInt64LE(BigInt(`0x${value}`));
    return buffer.readDoubleLE();
  };
  return left === right || (Number.isNaN(parse(a, left)) &&
                            Number.isNaN(parse(b, right)));
}

function instrument(wasm) {
  const inventory = sections(wasm);
  const functions = inventory.find(item => item.id === 3);
  const code = inventory.find(item => item.id === 10);
  const freader = new Reader(wasm, functions.payload, functions.end);
  const count = freader.unsigned(), entries = freader.offset;
  const reader = new Reader(wasm, code.payload, code.end);
  assert.equal(reader.unsigned(), count);
  const bodiesBegin = reader.offset, identities = [], locals = new Map();
  for (let index = 0; index < count; ++index) {
    const size = reader.unsigned(), begin = reader.offset;
    reader.take(size);
    identities.push(sha256(wasm.subarray(begin, begin + size)));
    if (![1925, 2186, 3693].includes(index + 362)) continue;
    const body = new Reader(wasm, begin, begin + size);
    body.vector(item => [item.unsigned(), item.byte()]);
    locals.set(index + 362, wasm.subarray(begin, body.offset));
  }
  reader.done();
  const original = (begin, end) => wasm.subarray(begin, end);
  const panelPrologue = original(0x1e9775, 0x1e977f);
  const panelEpilogue = original(0x1e9d4a, 0x1e9d53);
  const definitions = [
    {
      name: 'alpha', function: 2186, type: 85,
      slices: [[0x1e9775, 0x1e97f2], [0x1e9d4a, 0x1e9d53]],
      body: [original(0x1e9775, 0x1e97f2), panelEpilogue],
    },
    {
      name: 'inputMode', function: 1925, type: 11,
      slices: [[0x1a10b3, 0x1a1150]],
      body: [original(0x1a10b3, 0x1a1150), Buffer.from([0x1a, 0x0b])],
    },
    {
      name: 'mobilePlacement', function: 2186, type: 85,
      slices: [[0x1e98d2, 0x1e99c2]],
      body: [original(0x1e98d2, 0x1e99c2), Buffer.from([0x0b])],
    },
    {
      name: 'desktopPlacement', function: 2186, type: 85,
      slices: [[0x1e9775, 0x1e977f], [0x1e9aad, 0x1e9bae],
        [0x1e9d4a, 0x1e9d53]],
      // Supply the child measurement omitted with its virtual call.
      setup: 'local6[16]:f32 = parameter2',
      body: [panelPrologue, Buffer.from([0x20, 6, 0x20, 2, 0x38, 2, 16]),
        original(0x1e9aad, 0x1e9bae), panelEpilogue],
    },
    {
      name: 'contentConstraints', function: 3693, type: 3,
      slices: [[0x3550ab, 0x3550ff], [0x3551fa, 0x355203]],
      setup: 'copy sixteen computed constraint bytes to output',
      body: [original(0x3550ab, 0x3550ff),
        Buffer.from([0x20, 0, 0x20, 3, 0x41, 8, 0x6a, 0x41, 16,
          0xfc, 10, 0, 0]), original(0x3551fa, 0x355203)],
    },
  ];
  for (const item of definitions)
    item.bytes = Buffer.concat([locals.get(item.function), ...item.body]);
  const replacements = new Map([
    [3, Buffer.concat([leb(count + definitions.length),
      wasm.subarray(entries, functions.end),
      ...definitions.map(item => leb(item.type))])],
    [10, Buffer.concat([leb(count + definitions.length),
      wasm.subarray(bodiesBegin, code.end),
      ...definitions.flatMap(item => [leb(item.bytes.length), item.bytes])])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(item => {
    const payload = replacements.get(item.id);
    return payload ? Buffer.concat([Buffer.from([item.id]), leb(payload.length),
      payload]) : wasm.subarray(item.start, item.end);
  })]);
  const patched = addFunctionExports(appended, {
    ...Object.fromEntries(definitions.map((item, index) =>
      [`observe_${item.name}`, 362 + count + index])),
    observe_keyboardVisible: 2026,
    observe_contentSize: 3693,
    observe_constructWorld: 1514,
    observe_consumeWorld: 1568,
  });
  const after = sections(patched.bytes);
  const preservedSections = inventory.filter(item => ![3, 7, 10].includes(item.id))
    .map(item => {
      const next = after.find(other => other.id === item.id);
      const digest = sha256(wasm.subarray(item.start, item.end));
      assert.equal(sha256(patched.bytes.subarray(next.start, next.end)), digest);
      return { section: item.id, sha256: digest };
    });
  const verifier = new Reader(patched.bytes,
    after.find(item => item.id === 10).payload,
    after.find(item => item.id === 10).end);
  assert.equal(verifier.unsigned(), count + definitions.length);
  for (const digest of identities)
    assert.equal(sha256(verifier.take(verifier.unsigned())), digest);
  return { bytes: patched.bytes, transformation: {
    kind: 'append-original-settings-expression-slices-and-test-exports',
    originalFunctionBodiesUnchanged: true,
    originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(identities.join('\n'))),
    preservedSections,
    slices: definitions.map(item => ({
      name: item.name, function: item.function, type: item.type,
      ranges: item.slices.map(([begin, end]) => ({
        begin, end, sha256: sha256(original(begin, end)),
      })), setup: item.setup ?? null, bodySha256: sha256(item.bytes),
    })),
    instrumentedSha256: sha256(patched.bytes),
  } };
}

export async function probeSettingsPanel() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = instrument(wasm);
  const original = await makeWorld(await WebAssembly.compile(patched.bytes));
  const { e, alloc, put, view } = original;
  const bytes = new Uint8Array(e.Nf.buffer);
  const motion = alloc(16), context = alloc(64);
  const object = alloc(4700), constraints = alloc(16), output = alloc(24);
  const number = (at, value) => view().setFloat32(at, value, true);
  const floatBits = at => view().getUint32(at, true).toString(16);
  const doubleBits = at => view().getBigUint64(at, true).toString(16);
  const input = [], wanted = [], cases = [];
  const add = (kind, parameters, line, expected) => {
    input.push(line); wanted.push(expected); cases.push({ kind, ...parameters });
  };
  for (const alpha of [-1, -0, 0, 1e-8, 0.5, 0.9, 1, 2,
    Number.MIN_VALUE, NaN, -Infinity, Infinity]) {
    for (const elapsed of [-Infinity, -1, -0, 0, 1e-40, 1, 16,
      1000, Infinity, NaN]) {
      for (const open of [false, true]) {
        view().setFloat64(motion, alpha, true);
        e.observe_alpha(motion, 0, elapsed, 0, 0, Number(open));
        const next = view().getFloat64(motion, true);
        add('alpha', { alpha: bits(alpha, 8), elapsed: bits(elapsed), open },
          `1 ${bits(alpha, 8)} ${bits(elapsed)} ${Number(open)}`,
          [doubleBits(motion), Number(!(next < 0.00001)).toString(),
            Number(open && !(next < 0.9)).toString()]);
      }
    }
  }
  for (const mobile of [false, true])
    for (const observed of [false, true])
      for (const devices of [-1, 0, 1, 5])
        for (const initial of [false, true])
          for (const initialized of [false, true])
            for (const touchControls of [false, true]) {
              bytes[5775561] = 1;
              bytes[5775560] = Number(mobile);
              bytes[5775536] = Number(observed);
              bytes[5775537] = Number(initial);
              bytes[6245084] = Number(initialized);
              bytes[6245076] = Number(touchControls);
              put(6568132, devices);
              e.observe_inputMode();
              const desktop = Boolean(bytes[5775537]);
              const keyboard = e.observe_keyboardVisible();
              const available = observed || devices > 0;
              const touch = mobile || (available && !desktop);
              const args = [mobile, observed, devices, initial, initialized,
                touchControls].map(value => Number(value));
              add('input', { mobile, observed, devices, initial, initialized,
                touchControls }, `2 ${args.join(' ')}`,
              [Number(desktop), Number(!mobile && available), keyboard,
                Number(touch), Number(!touch)].map(String));
            }
  for (const alpha of [-1, -0, 0, 0.125, 0.5, 0.9, 1, 2, NaN,
    -Infinity, Infinity]) {
    for (const touch of [false, true]) {
      for (const [width, height, measured] of [
        [640, 360, 420], [1280, 720, 400.125], [2532, 1170, 640.7],
        [100, 20, 0], [16777217, 16777219, 419.99998],
      ]) {
        bytes.fill(0, context, context + 64);
        number(context, 1); number(context + 12, 1);
        view().setFloat64(motion, alpha, true);
        const draw = touch ? e.observe_mobilePlacement : e.observe_desktopPlacement;
        draw(motion, context, measured, width, height, 0);
        const movingCoordinate = floatBits(context + (touch ? 20 : 16));
        const extent = [bits(width), bits(touch ? height : height - 65)];
        add('placement', { alpha: bits(alpha, 8), touch, width, height,
          measured: bits(measured) },
        `3 ${bits(alpha, 8)} ${Number(touch)} ${width} ${height} ${bits(measured)}`,
        ['p', touch ? bits(0) : movingCoordinate,
          touch ? movingCoordinate : bits(65), ...extent, ...extent]);
      }
    }
  }
  for (const height of [-Infinity, -1, -0, 0, 19.9, 20, 20.1, 400,
    Infinity, NaN]) {
    for (const maximum of [0, 400, Infinity, NaN]) {
      const limits = [100, height, 500, maximum];
      const child = [200, height, 300, maximum, 500, height];
      limits.forEach((value, index) => number(constraints + index * 4, value));
      e.observe_contentConstraints(output, object, constraints);
      const inner = Array.from({ length: 4 }, (_, index) =>
        floatBits(output + index * 4));
      bytes[object + 4656] = 1;
      child.forEach((value, index) => number(object + 4608 + index * 4, value));
      e.observe_contentSize(output, object, constraints);
      const size = Array.from({ length: 6 }, (_, index) =>
        floatBits(output + index * 4));
      add('content', { limits: limits.map(value => bits(value)),
        child: child.map(value => bits(value)) },
      `4 ${[...limits, ...child].map(value => bits(value)).join(' ')}`,
      ['s', ...inner, ...size]);
    }
  }
  const sources = ['client/ui/settings_panel.cpp'];
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-panel-'));
  try {
    const executable = path.join(temporary, 'candidate');
    const compiled = spawnSync(process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-fast-math', '-ffp-contract=off', '-Iclient',
      'tests/client/settings-panel-probe-driver.cpp', ...sources, '-o', executable,
    ], { cwd: root, encoding: 'utf8' });
    assert.equal(compiled.status, 0, compiled.stderr);
    const executed = spawnSync(executable, [], {
      cwd: root, input: `${input.join('\n')}\n`, encoding: 'utf8',
      maxBuffer: 16 * 1024 * 1024,
    });
    assert.equal(executed.status, 0, executed.stderr);
    const lines = executed.stdout.trimEnd().split('\n');
    assert.equal(lines.length, cases.length);
    const mismatches = [], observations = lines.map((line, index) => {
      const actual = line.split(' ');
      assert.equal(actual.length, wanted[index].length);
      const width = cases[index].kind === 'alpha' ? 8 : 4;
      const matches = actual.every((value, field) =>
        value === wanted[index][field] ||
        (cases[index].kind !== 'input' &&
         !(cases[index].kind === 'alpha' && field > 0) &&
         !Number.isNaN(Number.parseInt(value, 16)) &&
         sameBits(value, wanted[index][field], width)));
      const record = { input: cases[index], original: wanted[index],
        candidate: actual, matches };
      if (!matches) mismatches.push({ index, ...record });
      return record;
    });
    return {
      schema: 'client.settings-panel-semantics-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all(sources.map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'These are isolated native expressions, not natural Settings entry.',
        'Placement compares the varying translation coordinate before parent-affine composition.',
        'Child measurement is supplied explicitly; wrapper/tab/scroll/dropdown rendering is not tested.',
        'NaNs are compared by classification; all other numbers compare exact stored bits.',
        'The descriptor inventory is not a complete Settings widget tree or browser acceptance.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] &&
    path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const report = await probeSettingsPanel();
  const output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${report.observations.length} Settings cases; ${report.mismatches.length} mismatches.`);
  if (report.mismatches.length) process.exitCode = 1;
}
