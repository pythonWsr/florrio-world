import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { addFunctionExports, sections } from './original-runner.mjs';
import { Reader } from './wasm-inventory.mjs';
import { openAccountContentLayoutOriginal } from './account-content-layout-probe.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/account-panel-layout-probe-driver.cpp';
const sources = [
  'client/ui/account_panel_layout.cpp', 'client/ui/account_content_layout.cpp',
  'client/ui/account_header.cpp', 'client/ui/account_panel.cpp',
  'client/ui/row_transition.cpp', 'client/ui/button.cpp', 'client/ui/checkbox.cpp',
  'client/render/close_icon.cpp', 'client/render/vector_icon_path.cpp',
  'client/render/canvas_commands.cpp', 'client/render/text_measurement.cpp',
  'client/input/registry.cpp', 'client/input/rectangle.cpp',
];
const bits = value => {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
};
const timeBits = value => {
  const bytes = Buffer.alloc(8);
  bytes.writeDoubleLE(value);
  return bytes.readBigUInt64LE().toString();
};

function leb(value) {
  const result = [];
  do {
    const byte = value & 127;
    value = Math.floor(value / 128);
    result.push(byte | (value ? 128 : 0));
  } while (value);
  return Buffer.from(result);
}

function instrument(wasm) {
  const inventory = sections(wasm);
  const functions = inventory.find(row => row.id === 3);
  const code = inventory.find(row => row.id === 10);
  const typeReader = new Reader(wasm, functions.payload, functions.end);
  const count = typeReader.unsigned(), typesBegin = typeReader.offset;
  const types = Array.from({ length: count }, () => typeReader.unsigned());
  const reader = new Reader(wasm, code.payload, code.end);
  assert.equal(reader.unsigned(), count);
  const bodiesBegin = reader.offset, identities = [];
  let locals;
  for (let index = 0; index < count; ++index) {
    const size = reader.unsigned(), begin = reader.offset;
    reader.take(size);
    identities.push(sha256(wasm.subarray(begin, begin + size)));
    if (index + 362 !== 3969) continue;
    const body = new Reader(wasm, begin, begin + size);
    body.vector(item => [item.unsigned(), item.byte()]);
    locals = wasm.subarray(begin, body.offset);
  }
  reader.done();
  assert(locals);
  const slices = [
    { name: 'capture', begin: 0x3d0600, end: 0x3d077a },
    { name: 'construct_touch', begin: 0x3d34f1, end: 0x3d3636 },
    { name: 'construct_desktop', begin: 0x3d414e, end: 0x3d4293 },
    { name: 'update_touch', begin: 0x3d3743, end: 0x3d377c },
    { name: 'update_desktop', begin: 0x3d42c5, end: 0x3d42fe },
  ];
  for (const item of slices) item.bytes = Buffer.concat([
    locals, Buffer.from([0x20, 0, 0x21, 8]),
    wasm.subarray(item.begin, item.end), Buffer.from([0x0b]),
  ]);
  const replacements = new Map([
    [3, Buffer.concat([leb(count + slices.length),
      wasm.subarray(typesBegin, functions.end),
      ...slices.map(() => leb(types[3969 - 362]))])],
    [10, Buffer.concat([leb(count + slices.length),
      wasm.subarray(bodiesBegin, code.end),
      ...slices.flatMap(item => [leb(item.bytes.length), item.bytes])])],
  ]);
  const appended = Buffer.concat([wasm.subarray(0, 8), ...inventory.map(row => {
    const payload = replacements.get(row.id);
    return payload ? Buffer.concat([Buffer.from([row.id]), leb(payload.length), payload])
      : wasm.subarray(row.start, row.end);
  })]);
  const patched = addFunctionExports(appended, {
    observe_assign: 415, observe_measure: 2043, observe_outer: 1215,
    observe_header: 723, observe_desktop: 1214, observe_touch: 1498,
    observe_display_name: 2042, observe_account_id_label: 2041,
    observe_account_id: 2040, observe_support_pin: 1453,
    observe_support_pin_instructions1: 2039,
    observe_support_pin_instructions2: 2038,
    ...Object.fromEntries(slices.map((item, index) =>
      [`observe_${item.name}`, 362 + count + index])),
  });
  const after = sections(patched.bytes);
  const preservedSections = inventory.filter(row => ![3, 7, 10].includes(row.id))
    .map(row => {
      const next = after.find(item => item.id === row.id);
      const digest = sha256(wasm.subarray(row.start, row.end));
      assert.equal(sha256(patched.bytes.subarray(next.start, next.end)), digest);
      return { section: row.id, sha256: digest };
    });
  const nextCode = after.find(row => row.id === 10);
  const verifier = new Reader(patched.bytes, nextCode.payload, nextCode.end);
  assert.equal(verifier.unsigned(), count + slices.length);
  for (const digest of identities)
    assert.equal(sha256(verifier.take(verifier.unsigned())), digest);
  return { bytes: patched.bytes, transformation: {
    kind: 'append-original-account-owner-slices-and-test-exports',
    originalFunctionBodiesUnchanged: true, originalBodyCount: count,
    originalBodyIdentitiesSha256: sha256(Buffer.from(identities.join('\n'))),
    preservedSections,
    slices: slices.map(item => ({
      name: item.name, function: 3969, begin: item.begin, end: item.end,
      sha256: sha256(wasm.subarray(item.begin, item.end)),
      setup: 'parameter0 supplies scratch frame local8; other declared state is original fixture memory',
    })),
    instrumentedSha256: sha256(patched.bytes),
  } };
}

function inputFor(index) {
  const scalar = axis => Math.fround(((index * 117 + axis * 71) % 997) / 3.7);
  return {
    limits: [
      [0, 0, 640, 608], [400, 600, 800, 900],
      [20, 10, 20, 10], [-20, -10, 0, 0],
      [scalar(0), scalar(1), scalar(2), scalar(3)],
    ][index % 5],
    passkey: [scalar(4), 35], discord: [scalar(5), 35], apple: [scalar(6), 35],
    buttonWidth: index % 3 ? scalar(7) : -1,
    lines: [[scalar(8), scalar(9)], [scalar(10), scalar(11)]],
    text: Array.from({ length: 6 }, (_, axis) =>
      [scalar(axis + 12), Math.fround(((index + axis) % 5) / 11)]),
  };
}

function scenarios() {
  const result = [];
  for (const touch of [false, true])
    for (const prime of [false, true])
      for (const width of [0, 100, 500.25]) {
        const operations = [{ kind: 'S', touch },
          { kind: 'H', touch: !touch, limits: [31, 17, 301, 81] }];
        let time = 1000.123456789;
        for (let frame = 0; frame < 60; ++frame) {
          const current = frame % 4 < 2 ? touch : !touch;
          time += [0, 0.000001, 8, 16.000000953674316, 33, 1000][frame % 6];
          operations.push({ kind: 'U', touch: current, time,
            available: frame < 4 || frame >= 40 });
          // Querying an inactive wrapper deliberately probes its retained cache.
          for (const mode of [current, !current, current])
            operations.push({ kind: 'M', touch: mode,
              input: inputFor(frame * 3 + Number(mode)) });
          operations.push({ kind: 'H', touch: current,
            limits: inputFor(frame).limits });
          operations.push({ kind: 'H', touch: !current,
            limits: inputFor(frame + 1).limits });
        }
        result.push({ touch, prime, width, initialTime: 1000.123456789, operations });
      }
  return result;
}

function execute(command, args, input) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
    maxBuffer: 64 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function probeAccountPanelLayout({
  emscripten = false, sanitize = false,
} = {}) {
  assert(!(emscripten && sanitize));
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = instrument(wasm);
  const module = await WebAssembly.compile(patched.bytes);
  const cases = scenarios(), observations = [];
  for (const [scenario, item] of cases.entries()) {
    const original = await openAccountContentLayoutOriginal(module, { ownerAddress: 4656696 });
    const { owner, state, seed, constraints, result } = original;
    const { e, heap, view, get, allocate } = state;
    const number = (at, value) => view().setFloat32(at, value, true);
    const put = (at, value) => view().setUint32(at, value, true);
    const words = (at, count) => Array.from({ length: count }, (_, index) =>
      get(at + index * 4));
    const setTouch = value => {
      heap()[5775561] = 1;
      heap()[5775560] = Number(value);
      heap()[5775536] = 0;
      heap()[5775537] = 0;
      put(6568132, 0);
    };
    const measureHeader = limits => {
      limits.forEach((value, index) =>
        number(constraints + index * 4, Math.fround(Math.max(Math.fround(value - 20), 0))));
      e.observe_header(result, 4655880, constraints);
      return Array.from({ length: 6 }, (_, index) =>
        bits(Math.fround(view().getFloat32(result + index * 4, true) + 20)));
    };
    number(4655884, item.width);
    heap()[4655888] = 1;
    number(4655924, 0.12);
    number(4655928, 24);
    heap()[owner + 736] = 1;
    heap()[4648928] = 1;
    heap()[6236056] = 1;
    view().setFloat64(owner + 752, item.initialTime, true);
    const scratch = allocate(60000);
    if (item.prime) {
      setTouch(!item.touch);
      measureHeader([31, 17, 301, 81]);
    }
    setTouch(item.touch);
    e.observe_capture(scratch, 0, 0, 0, 0);
    const captured = get(4656684);
    for (const operation of item.operations) {
      setTouch(operation.touch);
      let measured;
      if (operation.kind === 'U' || operation.kind === 'M')
        e[operation.touch ? 'observe_construct_touch' : 'observe_construct_desktop'](
          scratch, 0, 0, 0, 0);
      if (operation.kind === 'U') {
        heap()[5402655] = Number(operation.available);
        view().setFloat64(6236048, operation.time, true);
        e[operation.touch ? 'observe_update_touch' : 'observe_update_desktop'](
          scratch, 0, 0, 0, 0);
      } else if (operation.kind === 'M') {
        seed({ ...operation.input, available: Boolean(heap()[5402655]),
          progress: view().getFloat32(owner + 740, true) });
        e[operation.touch ? 'observe_touch' : 'observe_desktop'](result, constraints);
        const base = operation.touch ? 4662032 : 4662824;
        measured = [...words(result, 6), ...words(base + 48, 4),
          ...words(base + 64, 6), ...words(base + 88, 4), ...words(base + 104, 6)];
      } else if (operation.kind === 'H') {
        measured = measureHeader(operation.limits);
      }
      assert.equal(get(4656684), captured, 'Captured header height survives mode changes');
      observations.push({ scenario, operation, expected: [
        0, captured, heap()[4662960], heap()[4662168],
        heap()[4662952], heap()[4662160],
        heap()[owner + 4592], heap()[owner + 4672],
        get(owner + 740), get(owner + 744),
        view().getBigUint64(owner + 752, true).toString(16).padStart(16, '0'),
        ...(measured ?? []),
      ] });
    }
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-account-panel-owner-'));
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
      item.operations.length, Number(item.touch), Number(item.prime),
      bits(item.width), timeBits(item.initialTime),
      ...item.operations.map(operation => [
        operation.kind, Number(operation.touch),
        ...(operation.kind === 'U' ? [timeBits(operation.time), Number(operation.available)]
          : operation.kind === 'H' ? operation.limits.map(bits)
          : operation.kind === 'M' ? [
            ...operation.input.limits, ...operation.input.passkey,
            ...operation.input.discord, ...operation.input.apple,
            operation.input.buttonWidth, ...operation.input.lines.flat(),
            ...operation.input.text.flat(),
          ].map(bits) : []),
      ].join(' ')),
    ].join('\n')).join('\n') + '\n';
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], input).trimEnd().split('\n').map(JSON.parse);
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = output[index];
      row.matches = isDeepStrictEqual(row.expected, row.candidate);
      if (!row.matches) mismatches.push({ index, ...row });
    }
    return {
      schema: 'client.account-panel-layout-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all([
        ...sources, 'client/ui/account_panel_layout.hpp', driver,
      ].map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      scenarioCount: cases.length, observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Original root capture, both wrapper constructors and update slices execute, not the entire homepage root.',
        'Entire original header/wrapper/content measurements and content update are called unchanged.',
        'Header text width, provider/text/line metrics, clock, input mode and availability are declared inputs.',
        'Both wrapper constructors execute, but input-controller events, paint and teardown are not compared.',
        'Inactive-wrapper queries are synthetic cache probes, not a natural root traversal.',
        'No browser font/pixel, live credential, provider action, Ready or protection routine is exercised.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeAccountPanelLayout({
    emscripten: process.argv.includes('--emscripten'),
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} operations; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
