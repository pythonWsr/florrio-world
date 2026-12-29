import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { openMarkupTextOriginal } from './markup-text-probe.mjs';
import { openTextDocumentOriginal } from './text-document-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
export const settingsTranslationCreditsSources = [
  'client/ui/settings_translation_credits.cpp', 'client/ui/text_document.cpp',
  'client/render/text_measurement.cpp', 'client/ui/checkbox.cpp',
  'client/render/canvas_commands.cpp', 'client/input/registry.cpp',
  'client/input/rectangle.cpp',
];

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

function parseCandidate(line) {
  const tokens = line.trim().split(' ');
  let cursor = 0;
  const number = () => Number(tokens[cursor++]);
  const float = () => fromFloatBits(number());
  const color = () => [number(), number(), number()];
  const hex = () => {
    const value = tokens[cursor++];
    return value === '-' ? '' : value;
  };
  if (number() === 0) {
    assert.equal(cursor, tokens.length);
    return { supported: false };
  }
  const lines = Array.from({ length: number() }, () => ({
    minimumHeight: float(), vertical: number(), horizontal: number(),
    runs: Array.from({ length: number() }, () => ({
      text: Buffer.from(hex(), 'hex').toString('utf8'), fontSize: float(),
      fill: color(), outlineRatio: float(), stroke: color(),
    })),
  }));
  const extent = { width: float(), height: float() }, commandsHex = hex();
  assert.equal(cursor, tokens.length);
  return { supported: true, lines, extent, commandsHex };
}

export async function probeSettingsTranslationCredits({ emscripten = false } = {}) {
  const data = await fs.readFile(path.join(root, 'client/core/localization_data.cpp'), 'utf8');
  const names = [...data.matchAll(/^UI\/Language\/Credits=(.*)$/gm)]
    .map((match, index) => ({ name: `translator-credits-${index}`, text: match[1] }));
  assert.equal(names.length, 7);
  const inputs = [
    ...names,
    { name: 'leading-break', text: '<n/>names' },
    { name: 'trailing-break', text: 'names<n/>' },
    { name: 'consecutive-breaks', text: 'A<n/><n/>B' },
    { name: 'break-only', text: '<n/>' },
    { name: 'literal-newline', text: 'A\nB' },
    { name: 'literal-punctuation', text: ' A > B,  C. ' },
  ];
  const cases = inputs.flatMap(fixture => [-16, 0, 4, 16, 18].flatMap(fontSize =>
    [0, 1, 2].flatMap(horizontal => [0, 1, 2, 3].flatMap(vertical =>
      [[1, 0, 0, 1, 0, 0], [2, 1, 3, 4, 5, 7]].map(transform => ({
        ...fixture, fontSize, horizontal, vertical, transform,
        fill: [12, 34, 56], stroke: [78, 90, 123], x: 10, y: 20,
      }))))));
  const parser = await openMarkupTextOriginal(), text = await openTextDocumentOriginal();
  const observed = cases.map(fixture => {
    const lines = parser.parse(fixture.text, fixture);
    const document = text.makeLines(lines.map(line => ({ ...line, atoms: line.runs })));
    const extent = text.measureDocument(document);
    const drawing = text.draw(document, fixture);
    return {
      ...fixture, original: { supported: true, lines, extent, commandsHex: drawing.hex },
    };
  });
  const unsupported = ['<n />', '<n>', '<s val="2">A</s>', '<c>A</c>', '<sym/>',
    '&lt;', 'A&', 'A<', '<!--comment-->', '<?instruction?>'].map((source, index) => ({
    name: `unsupported-${index}`, text: source, fontSize: 16, horizontal: 0, vertical: 2,
    fill: [255, 255, 255], stroke: [0, 0, 0], x: 10, y: 20,
    transform: [1, 0, 0, 1, 0, 0], original: { supported: false },
  }));
  const all = [...observed, ...unsupported];
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-translation-credits-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      ...(emscripten ? [
        '--cache', path.join(root, 'build/client/emscripten-cache'),
        '-sENVIRONMENT=node', '-sWASM_ASYNC_COMPILATION=0', '-sEXIT_RUNTIME=1',
      ] : []),
      '-Iclient', 'tests/client/settings-translation-credits-probe-driver.cpp',
      ...settingsTranslationCreditsSources, '-o', executable,
    ]);
    const input = all.map(item => [
      floatBits(item.fontSize), ...item.fill, ...item.stroke, item.horizontal, item.vertical,
      floatBits(item.x), floatBits(item.y), ...item.transform.map(floatBits),
      Buffer.from(item.text).toString('hex') || '-',
    ].join(' ')).join('\n');
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], `${input}\n`).trimEnd().split('\n');
    assert.equal(output.length, all.length);
    const mismatches = [];
    const observations = all.map((item, index) => {
      const candidate = parseCandidate(output[index]);
      const record = { ...item, candidate, matches: isDeepStrictEqual(candidate, item.original) };
      if (!record.matches) mismatches.push(record);
      return record;
    });
    return {
      schema: 'client.settings-translation-credits-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      translatorDataSha256: sha256(Buffer.from(data)),
      parserTransformation: parser.transformation,
      textDocumentTransformation: text.transformation,
      candidateRuntime: emscripten ? 'emscripten-node' : 'native',
      candidateSources: await Promise.all([
        ...settingsTranslationCreditsSources, 'client/ui/settings_translation_credits.hpp',
        'tests/client/settings-translation-credits-probe-driver.cpp',
      ].map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Domain builder only: plain text and exact <n/> separators from the retained translator corpus.',
        'Other markup and entities are explicitly unsupported; this is not a general parser recovery.',
        'Original parser output is copied into original text-document constructors before original measurement/draw.',
        'Deterministic ASCII width fixture and fallback font bounds, not browser font acceptance.',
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
  const report = await probeSettingsTranslationCredits(), output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${report.observations.length} translator cases; ${report.mismatches.length} mismatches.`);
}
