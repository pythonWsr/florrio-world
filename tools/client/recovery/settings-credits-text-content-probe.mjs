import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { openSettingsContentOriginal } from './settings-content-probe.mjs';
import { decodeCanvasCommands } from './canvas-commands.mjs';
import { settingsTranslationCreditsSources } from './settings-translation-credits-probe.mjs';
import { wrappedTextSources } from './wrapped-text-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
export const settingsCreditsTextContentSources = [...new Set([
  ...settingsTranslationCreditsSources, ...wrappedTextSources,
  'client/ui/settings_credits.cpp', 'client/ui/settings_credits_text_content.cpp',
  'client/ui/settings_scroll_input.cpp',
])];

function execute(command, arguments_, input) {
  const result = spawnSync(command, arguments_, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 64 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

function floatBits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeFloatLE(value);
  return bytes.readUInt32LE();
}

function fromFloatBits(value) {
  const bytes = Buffer.alloc(4);
  bytes.writeUInt32LE(Number(value));
  return bytes.readFloatLE();
}

function textRunGroups(raw) {
  const stack = [], result = [];
  for (const command of decodeCanvasCommands(raw)) {
    if (command.opcode === 3) stack.push({ begin: command.offset, texts: [] });
    else if (command.opcode === 40 && stack.length)
      stack.at(-1).texts.push(command.operands[3].value);
    else if (command.opcode === 4) {
      assert(stack.length);
      const group = stack.pop();
      if (group.texts.length === 1)
        result.push({ text: group.texts[0],
          hex: raw.subarray(group.begin, command.offset + command.bytes).toString('hex') });
    }
  }
  assert.equal(stack.length, 0);
  return result;
}

export async function probeSettingsCreditsTextContent({ emscripten = false } = {}) {
  const original = await openSettingsContentOriginal();
  const { e, get, view } = original.state, bytes = new Uint8Array(e.Nf.buffer);
  const string = pointer => {
    const long = bytes[pointer + 11] > 127;
    const length = long ? get(pointer + 4) : bytes[pointer + 11];
    const data = long ? get(pointer) : pointer;
    return Buffer.from(bytes.subarray(data, data + length)).toString('utf8');
  };
  const inner = original.contentRoots[3] + 24;
  const texts = [0, 36, 72, 108, 144, 1360].map(offset => string(inner + offset + 4));
  // Establish descriptor caches before observing this text-subtree boundary.
  original.measure({ selected: 3, target: 'content', render: true });
  const cases = [
    [640, 608, 640, 608], [320, 1000, 320, 1000], [100, 1200, 100, 1200],
    [0, 0, 640, 608], [0, 0, 100, 20], [1000, 2000, 1200, 3000],
    ...[36, 64, 80, 96, 120, 160, 200, 240, 280, 300, 336, 400]
      .map(width => [width, 250, width, 250]),
  ].flatMap(limits => [
    [-10000, -10000, 20000, 20000], [0, 0, 200, 200], [50, 100, 80, 120],
  ].map(clip => ({ limits, clip })));
  const observations = cases.map(fixture => {
    const observed = original.measure({ ...fixture, selected: 3, target: 'content', render: true });
    const raw = Buffer.from(observed.commandsHex, 'hex');
    const textRuns = textRunGroups(raw).filter(run =>
      !['Privacy Policy', 'Terms of Service'].includes(run.text));
    const metricBase = inner + 3272;
    const viewportBase = original.contentRoots[3] + 4544;
    return {
      ...fixture, texts, translators: '',
      expected: {
        extent: [view().getFloat32(metricBase, true), view().getFloat32(metricBase + 4, true)],
        viewport: [view().getFloat32(viewportBase, true),
          view().getFloat32(viewportBase + 4, true)],
        textRuns,
      },
      originalCommandsSha256: sha256(raw),
    };
  });
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-credits-text-content-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    const sources = settingsCreditsTextContentSources;
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      ...(emscripten ? [
        '--cache', path.join(root, 'build/client/emscripten-cache'),
        '-sENVIRONMENT=node', '-sWASM_ASYNC_COMPILATION=0', '-sEXIT_RUNTIME=1',
      ] : []),
      '-Iclient', 'tests/client/settings-credits-text-content-probe-driver.cpp',
      ...sources, '-o', executable,
    ]);
    const input = observations.map(item => [
      1, ...item.texts.map(text => Buffer.from(text).toString('hex') || '-'),
      Buffer.from(item.translators).toString('hex') || '-',
      ...item.limits.map(floatBits),
    ].join(' ')).join('\n');
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], `${input}\n`).trimEnd().split('\n');
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, item] of observations.entries()) {
      const [width, height, viewportWidth, viewportHeight, hex] =
        output[index].trim().split(' ');
      const raw = Buffer.from(hex === '-' ? '' : hex, 'hex');
      item.candidate = { extent: [fromFloatBits(width), fromFloatBits(height)],
        viewport: [fromFloatBits(viewportWidth), fromFloatBits(viewportHeight)],
        textRuns: textRunGroups(raw) };
      item.matches = isDeepStrictEqual(item.candidate, item.expected);
      if (!item.matches) mismatches.push(item);
    }
    return {
      schema: 'client.settings-credits-text-content-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: original.transformation,
      candidateRuntime: emscripten ? 'emscripten-node' : 'native',
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateDriverSha256: sha256(await fs.readFile(path.join(root,
        'tests/client/settings-credits-text-content-probe-driver.cpp'))),
      candidateSha256: sha256(await fs.readFile(executable)),
      candidateSources: await Promise.all(sources.map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'This component owns only Credits text. Legal-link drawing/input, scroll state and outer inset are excluded.',
        'Every text run save-to-restore group is compared byte for byte; outer clip/input commands are a distinct owner.',
        'Candidate clip/transform use typed scroll geometry and independently derived viewport, not original owner fields.',
        'The original owner is warmed once; this stationary fixture has scale one and zero displayed scroll offset.',
        'Only retained English content is constructed by this original integration fixture.',
        'Translator document syntax/draw has a separate all-language differential, not full owner integration.',
        'Deterministic ASCII width host and fallback font bounds, not browser font acceptance.',
        'No browser frame, Ready action, gameplay entry or server operation is invoked.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const report = await probeSettingsCreditsTextContent(), output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${report.observations.length} Credits text content cases; ${report.mismatches.length} mismatches.`);
}
