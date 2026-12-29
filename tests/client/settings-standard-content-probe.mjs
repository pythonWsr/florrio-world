import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from '../../tools/client/recovery/fixture.mjs';
import { openSettingsDropdownOriginal } from '../../tools/client/recovery/settings-dropdown-probe.mjs';
import { decodeCanvasCommands } from '../../tools/client/recovery/canvas-commands.mjs';
import { settingsDropdownSources } from '../../tools/client/recovery/settings-dropdown-candidate-probe.mjs';
import { wrappedTextSources } from '../../tools/client/recovery/wrapped-text-probe.mjs';

const root = fileURLToPath(new URL('../../', import.meta.url));
export const settingsStandardContentSources = [...new Set([
  ...settingsDropdownSources, ...wrappedTextSources,
  'client/ui/settings_content.cpp', 'client/ui/settings_panel.cpp',
  'client/ui/settings_scroll_layout.cpp', 'client/ui/settings_scroll_input.cpp',
  'client/ui/settings_standard_content_renderer.cpp',
])];
const driver = 'tests/client/settings-standard-content-probe-driver.cpp';
const contentRoots = [5745224, 5752032, 5757504];
const game = contentRoots[0] + 24, graphics = contentRoots[1] + 24;
const controls = contentRoots[2] + 32;
const rows = [
  [6, game + 472], [8, game + 1360], [11, game + 2248], [3, game + 3136],
  [7, graphics + 224], [13, graphics + 1112], [19, graphics + 2000],
  [23, controls + 8], [22, controls + 1024], [21, controls + 2040],
  [20, controls + 2928], [12, controls + 4016], [16, controls + 5024],
  [17, controls + 5912], [18, controls + 6800],
];

function execute(command, arguments_, input, environment) {
  const result = spawnSync(command, arguments_, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 128 * 1024 * 1024,
    env: environment ?? process.env,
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

function float(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(Number(value));
  return bytes.readFloatLE();
}

// Compare every paint primitive with the effective Canvas state. This excludes
// the enclosing scroll clip and harmless deferred-transform cache commands.
function drawing(raw, initial = {}) {
  let state = {
    transform: [1, 0, 0, 1, 0, 0], lineWidth: 1, join: initial.join ? 1 : 0,
    cap: initial.cap ? 1 : 0, font: 10, align: 0,
    fill: [0, 0, 0], stroke: [0, 0, 0],
  };
  const stack = [], result = [];
  let current = [];
  for (const command of decodeCanvasCommands(raw)) {
    const op = command.opcode;
    const operands = command.operands.map(item => item.value);
    if (operands[0] !== 77) continue;
    const values = operands.slice(1);
    if (op === 3) stack.push(structuredClone(state));
    else if (op === 4) state = stack.pop();
    else if (op === 6) state.transform = values;
    else if (op === 14) current = [];
    else if ([15, 16, 26, 27].includes(op))
      current.push({ op, values, transform: state.transform });
    else if ([19, 20].includes(op))
      result.push({ op, values, transform: state.transform,
        color: op === 19 ? state.fill : state.stroke,
        ...(op === 20 ? { lineWidth: state.lineWidth, join: state.join } : {}) });
    else if ([8, 9].includes(op))
      result.push({ op, path: structuredClone(current),
        color: op === 8 ? state.fill : state.stroke,
        ...(op === 9 ? { lineWidth: state.lineWidth, join: state.join,
          cap: state.cap } : {}) });
    else if (op === 21) state.fill = values;
    else if (op === 22) state.stroke = values;
    else if (op === 33) [state.lineWidth] = values;
    else if (op === 42) [state.font] = values;
    else if (op === 43) [state.align] = values;
    else if (op === 44) [state.cap] = values;
    else if (op === 45) [state.join] = values;
    else if ([40, 41].includes(op))
      result.push({ op, values, transform: state.transform, font: state.font,
        align: state.align, join: state.join, cap: state.cap,
        color: op === 40 ? state.fill : state.stroke,
        ...(op === 41 ? { lineWidth: state.lineWidth } : {}) });
  }
  assert.equal(stack.length, 0);
  return result;
}

async function original(widthFactor) {
  const owner = await openSettingsDropdownOriginal({ textWidthFactor: widthFactor });
  const { e, alloc, get, put, view } = owner.state;
  const heap = new Uint8Array(e.Nf.buffer);
  const number = (at, value) => view().setFloat32(at, value, true);
  const doubles = (at, value) => view().setFloat64(at, value, true);
  const floats = (at, count) => Array.from({ length: count }, (_, index) =>
    view().getFloat32(at + index * 4, true));
  const string = at => {
    const long = heap[at + 11] > 127;
    const begin = long ? get(at) : at, length = long ? get(at + 4) : heap[at + 11];
    return Buffer.from(heap.subarray(begin, begin + length)).toString('utf8');
  };
  const labels = rows.map(([field, at]) => [field, string(at + 668 + 20)]);
  const warningAt = game + 212;
  const warning = Buffer.from(heap.subarray(get(warningAt + 12),
    get(warningAt + 12) + get(warningAt + 16))).toString('utf8');
  const help = string(controls + 7468 + 48 + 20);
  assert(labels.every(([, label]) => label.length > 0));
  assert(warning.length > 0 && help.length > 0);
  const context = alloc(240), frame = alloc(64), measured = alloc(24);
  const surface = alloc(32);
  number(surface + 16, 1);
  put(6245128, surface);
  const scrollBases = [4696, 3360, 8368];
  const rawMetrics = [game + 4032, graphics + 2896, controls + 7856];
  const viewportMetrics = [4608, 3272, 8280];
  const observe = item => {
    const node = contentRoots[item.tab], scroll = node + scrollBases[item.tab];
    heap[6245084] = 1;
    heap[6236056] = 1;
    doubles(6236048, 1000);
    heap[5775561] = 1;
    heap[5775560] = Number(item.mobile);
    heap[5775563] = 1;
    heap[5775562] = 0;
    heap[5775536] = Number(item.observed);
    heap[5775537] = Number(item.desktop);
    put(6568132, item.devices);
    for (const [field, at] of rows) {
      heap[6244116 + get(get(at))] = Number((item.values & (1 << field)) !== 0);
      number(at + 640, 0);
      doubles(at + 648, 0);
      heap[at + 656] = 0;
    }
    const style = item.warm ? [8, 0, 8] : [10, 15, 10];
    style.forEach((value, index) => number(scroll + 636 + index * 4, value));
    for (const [offset, value] of [
      [704, item.scroll[0]], [708, item.scroll[1]],
      [748, item.scroll[0]], [752, item.scroll[1]],
      [728, 0], [732, 0], [720, item.scale], [724, item.scale],
      [756, item.scale], [760, 0], [764, 0],
    ]) number(scroll + offset, value);
    put(5438096, 0);
    put(5438092, 0);
    put(5773976, -1000);
    put(5773980, -1000);
    heap[5774001] = 0;
    heap[5774553] = 0;
    heap.fill(0, context, context + 240);
    [0, 12, 104, 116].forEach(offset => number(context + offset, 1));
    number(context + 16, item.origin[0]);
    number(context + 20, item.origin[1]);
    heap[context + 48] = 1;
    put(context + 52, Number(item.cap));
    put(context + 56, Number(item.join));
    doubles(context + 168, 1);
    put(context + 228, 77);
    item.limits.forEach((value, index) => number(frame + index * 4, value));
    doubles(frame + 16, 0);
    put(frame + 24, context);
    [-10000, -10000, 20000, 20000, 0, 0].forEach(
      (value, index) => number(frame + 28 + index * 4, value));
    const table = get(node);
    e.yg.get(get(table + 16))(node);
    e.yg.get(get(table + 8))(measured, node, frame);
    put(4648944, 0);
    e.yg.get(get(table + 12))(node, frame);
    const raw = Buffer.from(heap.subarray(get(4648952), get(4648952) + get(4648944)));
    return { labels, warning, help, ...item, expected: {
      extent: floats(rawMetrics[item.tab], 2),
      viewport: floats(node + viewportMetrics[item.tab], 2),
      draws: drawing(raw, item),
    }, originalCommandsSha256: sha256(raw) };
  };
  return { observe, transformation: owner.transformation };
}

export async function probeSettingsStandardContent({
  emscripten = false, sanitize = false,
} = {}) {
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-standard-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', sanitize ? '-O1' : '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      ...(sanitize ? ['-g', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : []),
      ...(emscripten ? [
        '--cache', path.join(root, 'build/client/emscripten-cache'),
        '-sENVIRONMENT=node', '-sWASM_ASYNC_COMPILATION=0', '-sEXIT_RUNTIME=1',
      ] : []),
      '-Iclient', driver, ...settingsStandardContentSources, '-o', executable,
    ]);
    const records = [], transformations = [];
    for (const widthFactor of [0.35, 0.5, 0.9]) {
      const target = await original(widthFactor);
      transformations.push({ widthFactor, ...target.transformation });
      const fixtures = [];
      for (const tab of [0, 1, 2])
        for (const warm of [false, true])
          for (const height of [0, 20, 80, 120, 250, 1000])
            for (const mode of [
              { mobile: false, observed: false, desktop: true, devices: 0 },
              { mobile: false, observed: true, desktop: false, devices: 1 },
              { mobile: true, observed: true, desktop: false, devices: 1 },
            ]) fixtures.push({
              tab, warm, limits: [420, height, 420, height], ...mode,
              origin: [0, 0], scroll: [0, 0], scale: 1,
              values: height & 1 ? 0 : 0x5a5a5a, join: false, cap: false,
            });
      for (const tab of [0, 1, 2])
        for (const origin of [[37.25, -19.5], [-70, 64]])
          for (const scroll of [[0, 0], [0, 17.5]])
            fixtures.push({
              tab, warm: true, limits: [420, 120, 420, 120],
              mobile: false, observed: false, desktop: true, devices: 0,
              origin, scroll, scale: 1, values: 0xffffff,
              join: true, cap: true,
            });
      records.push(...fixtures.map(target.observe).map(item => ({ widthFactor, ...item })));
    }
    const input = records.map(item => [
      1, item.widthFactor,
      ...item.labels.flatMap(([field, text]) =>
        [field, Buffer.from(text).toString('hex') || '-']),
      Buffer.from(item.warning).toString('hex') || '-',
      Buffer.from(item.help).toString('hex') || '-',
      item.tab, Number(item.mobile), Number(item.observed), Number(item.desktop),
      item.devices, item.values, Number(item.warm), ...item.limits.map(bits),
      ...item.origin.map(bits), ...item.scroll.map(bits), bits(item.scale),
      Number(item.join), Number(item.cap),
    ].join(' ')).join('\n');
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], `${input}\n`).trimEnd().split('\n');
    assert.equal(output.length, records.length);
    for (const [index, item] of records.entries()) {
      const tokens = output[index].trim().split(' ');
      const count = Number(tokens[4]);
      const raw = Buffer.from(tokens[5 + count * 9] === '-' ? '' : tokens[5 + count * 9], 'hex');
      item.candidate = {
        extent: tokens.slice(0, 2).map(float), viewport: tokens.slice(2, 4).map(float),
        draws: drawing(raw, item),
      };
      item.checkboxRegions = Array.from({ length: count }, (_, region) => ({
        field: Number(tokens[5 + region * 9]),
        points: tokens.slice(6 + region * 9, 14 + region * 9).map(float),
      }));
      item.matches = isDeepStrictEqual(item.candidate, item.expected);
    }
    const mismatches = records.filter(item => !item.matches);
    return {
      schema: 'client.settings-standard-content-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformations, candidateRuntime: emscripten ? 'emscripten-node' : 'native',
      sanitizer: sanitize ? 'address,undefined' : null,
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateDriverSha256: sha256(await fs.readFile(path.join(root, driver))),
      candidateSources: await Promise.all(settingsStandardContentSources.map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      observations: records, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Only Game, Graphics and Controls inner content; full Settings route, browser storage and global focus excluded.',
        'Original full Settings/dropdown constructor regions run in an analysis fixture, preserving every original body.',
        'All paint primitives include effective transforms, colors, font/outline and line state; enclosing scroll clip and cache commands are not compared as content.',
        'Page geometry is independently derived with typed scroll layout; original page metrics are expected observations only.',
        'Deterministic codepoint width fixture and fallback bounds, not browser font pixels.',
        'No Ready, gameplay or server operation is invoked.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  const emscripten = args.includes('--emscripten'), sanitize = args.includes('--sanitize');
  const output = args[args.indexOf('--out') + 1];
  assert(output && args.includes('--out'), 'Expected [--emscripten] [--sanitize] --out <new-file>');
  const report = await probeSettingsStandardContent({ emscripten, sanitize });
  await fs.mkdir(path.dirname(path.resolve(output)), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${report.observations.length} standard Settings cases; ${report.mismatches.length} mismatches.`);
}
