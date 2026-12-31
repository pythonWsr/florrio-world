import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { addFunctionExports } from './original-runner.mjs';
import {
  accountContentLayoutSources, openAccountContentLayoutOriginal,
} from './account-content-layout-probe.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/account-layout-owner-probe-driver.cpp';
const providers = [
  ['display_name', 2042], ['account_id_label', 2041], ['account_id', 2040],
  ['support_pin', 1453], ['support_pin_instructions1', 2039],
  ['support_pin_instructions2', 2038],
];
const floatBits = value => {
  const buffer = Buffer.alloc(4);
  buffer.writeFloatLE(value);
  return buffer.readUInt32LE();
};
const doubleBits = value => {
  const buffer = Buffer.alloc(8);
  buffer.writeDoubleLE(value);
  return buffer.readBigUInt64LE();
};
const normalizeFloat = value =>
  (value & 0x7f800000) === 0x7f800000 && (value & 0x7fffff) ? 'nan' : value;
const normalize = values => values.map((value, index) => index === 2
  ? /^(?:7ff|fff)[89a-f]/.test(value) ? 'nan' : value
  : normalizeFloat(value));

function execute(command, args, input) {
  const result = spawnSync(command, args, { cwd: root, input, encoding: 'utf8',
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
    maxBuffer: 64 * 1024 * 1024 });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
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
  for (const available of [false, true]) {
    for (const initialTime of [0, 1000.123456789, -(2 ** 35)]) {
      for (const order of [['C', 'O', 'C', 'O'], ['O', 'C', 'O', 'C']]) {
        const operations = [];
        // A measurement before the first update retains the constructor's
        // zero progress. The first update snaps rather than interpolating.
        operations.push({ kind: order[0], input: inputFor(1) });
        let time = initialTime;
        for (let frame = 0; frame < 100; ++frame) {
          time += [0, 0.000001, 8, 16.000000953674316, 33, 1000][frame % 6];
          operations.push({ kind: 'U', time,
            available: frame < 4 || frame >= 40 && frame < 70
              ? available : !available });
          for (const [index, kind] of order.entries())
            operations.push({ kind, input: inputFor(frame * 4 + index) });
        }
        result.push({ initialTime, operations });
      }
    }
  }
  for (const time of [-Infinity, Infinity, NaN, -16, -0, 0, Number.MIN_VALUE,
    2 ** -149, 2 ** 128]) {
    result.push({ initialTime: 0, operations: [
      { kind: 'U', time: 0, available: false },
      { kind: 'O', input: inputFor(0) },
      { kind: 'U', time, available: true },
      { kind: 'C', input: inputFor(1) },
      { kind: 'O', input: inputFor(2) },
      { kind: 'U', time, available: false },
      { kind: 'O', input: inputFor(3) },
    ] });
  }
  return result;
}

export async function probeAccountLayoutOwner({
  emscripten = false, sanitize = false,
} = {}) {
  assert(!(emscripten && sanitize));
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_assign: 415, observe_measure: 2043,
    observe_outer: 1215, observe_update: 2232,
    ...Object.fromEntries(providers.map(([name, fn]) => [`observe_${name}`, fn])),
  });
  const module = await WebAssembly.compile(patched.bytes);
  const cases = scenarios(), observations = [];
  for (const [scenario, item] of cases.entries()) {
    const original = await openAccountContentLayoutOriginal(module);
    const { owner, node, state, seed, read_content, constraints, result } = original;
    const { e, heap, view, get } = state;
    heap()[owner + 736] = 1;
    heap()[4648928] = 1;
    heap()[6236056] = 1;
    view().setFloat64(owner + 752, item.initialTime, true);
    for (const operation of item.operations) {
      if (operation.kind === 'U') {
        heap()[5402655] = Number(operation.available);
        view().setFloat64(6236048, operation.time, true);
        e.observe_update(owner);
        assert.equal(heap()[owner + 3056], 0);
      } else {
        seed({ ...operation.input,
          progress: view().getFloat32(owner + 740, true),
          available: Boolean(heap()[5402655]) });
        if (operation.kind === 'O') e.observe_outer(result, owner, constraints);
        else e.observe_measure(result, node, constraints);
      }
      const expected = [get(owner + 740), get(owner + 744),
        view().getBigUint64(owner + 752, true).toString(16).padStart(16, '0'),
        heap()[owner + 4592], heap()[owner + 4672]];
      if (operation.kind !== 'U') {
        expected.push(...read_content());
        if (operation.kind === 'O') expected.push(
          ...Array.from({ length: 4 }, (_, index) => get(owner + 4632 + index * 4)),
          ...Array.from({ length: 6 }, (_, index) => get(owner + 4648 + index * 4)),
          ...Array.from({ length: 6 }, (_, index) => get(owner + 4608 + index * 4)));
      }
      observations.push({ scenario, operation, expected: normalize(expected) });
    }
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-account-owner-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', sanitize ? '-O1' : '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', driver, ...accountContentLayoutSources,
      ...(sanitize ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const input = cases.map(item => [
      item.operations.length, String(doubleBits(item.initialTime)),
      ...item.operations.map(operation => operation.kind === 'U'
        ? ['U', String(doubleBits(operation.time)), Number(operation.available)].join(' ')
        : [operation.kind, ...[
          ...operation.input.limits, ...operation.input.passkey,
          ...operation.input.discord, ...operation.input.apple,
          operation.input.buttonWidth, ...operation.input.lines.flat(),
          ...operation.input.text.flat(),
        ].map(floatBits)].join(' ')),
    ].join('\n')).join('\n') + '\n';
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], input).trimEnd().split('\n')
      .map(line => normalize(JSON.parse(line)));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, row] of observations.entries()) {
      row.candidate = output[index];
      row.matches = isDeepStrictEqual(row.expected, row.candidate);
      if (!row.matches) mismatches.push(row);
    }
    return {
      schema: 'client.account-layout-owner-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : sanitize ? 'native-asan-ubsan' : 'native',
      candidateSources: await Promise.all([
        ...accountContentLayoutSources, 'client/ui/account_content_layout.hpp', driver,
      ].map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      scenarioCount: cases.length, observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'The unchanged update, outer and content measurement bodies execute outside natural Account startup.',
        'Cached capability, provider/line/text metrics and cached clock are explicit fixture inputs.',
        'Capability changes are synthetic; the original host capability predicate is process-cached.',
        'NaN payloads are canonicalized, while other float/double bits are compared exactly.',
        'Provider rendering/actions, sign-out child ownership, scrolling, shell and browser pixels are not accepted.',
        'No live credential, external request, Ready action, gameplay or integrity routine is exercised.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert(process.argv[2], 'Expected a new report path');
  const report = await probeAccountLayoutOwner({
    emscripten: process.argv.includes('--emscripten'),
    sanitize: process.argv.includes('--sanitize'),
  });
  await fs.writeFile(process.argv[2], JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} operations; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
