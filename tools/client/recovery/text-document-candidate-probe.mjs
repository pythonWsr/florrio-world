import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { sha256 } from './fixture.mjs';
import { probeTextDocuments } from './text-document-probe.mjs';
import { settingsTranslationCreditsSources } from './settings-translation-credits-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));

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

export async function probeTextDocumentCandidate({ emscripten = false } = {}) {
  const original = await probeTextDocuments();
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-text-document-candidate-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    const sources = settingsTranslationCreditsSources.filter(
      source => !source.endsWith('/settings_translation_credits.cpp'));
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      ...(emscripten ? [
        '--cache', path.join(root, 'build/client/emscripten-cache'),
        '-sENVIRONMENT=node', '-sWASM_ASYNC_COMPILATION=0', '-sEXIT_RUNTIME=1',
      ] : []),
      '-Iclient', 'tests/client/text-document-probe-driver.cpp',
      ...sources, '-o', executable,
    ]);
    const input = original.cases.map(item => [
      item.lines.length,
      ...item.lines.flatMap(line => [
        floatBits(line.minimumHeight), line.vertical, line.horizontal, line.runs.length,
        ...line.runs.flatMap(run => [
          Buffer.from(run.text).toString('hex') || '-', floatBits(run.fontSize),
          ...run.fill, floatBits(run.outlineRatio), ...run.stroke,
        ]),
      ]),
      ...(item.transform ?? [1, 0, 0, 1, 0, 0]).map(floatBits),
    ].join(' ')).join('\n');
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], `${input}\n`).trimEnd().split('\n');
    assert.equal(output.length, original.cases.length);
    const mismatches = [];
    const observations = original.cases.map((item, index) => {
      const tokens = output[index].trim().split(' ');
      assert.equal(tokens.length, 6);
      const candidate = {
        extent: { width: fromFloatBits(tokens[0]), height: fromFloatBits(tokens[1]) },
        draws: tokens.slice(2).map(hex => hex === '-' ? '' : hex),
      };
      const expected = { extent: item.extent, draws: item.draws.map(draw => draw.hex) };
      const record = { name: item.name, expected, candidate,
        matches: isDeepStrictEqual(candidate, expected) };
      if (!record.matches) mismatches.push(record);
      return record;
    });
    return {
      schema: 'client.text-document-differential/1',
      originalSha256: original.originalSha256,
      originalJsSha256: original.originalJsSha256,
      transformation: original.transformation,
      candidateRuntime: emscripten ? 'emscripten-node' : 'native',
      candidateSources: await Promise.all([
        ...sources, 'client/ui/text_document.hpp', 'tests/client/text-document-probe-driver.cpp',
      ].map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'The retained original observation fixtures are reused, not new entry probes.',
        'Original text variants only; symbols and other markup variants are outside this boundary.',
        'Deterministic ASCII width host and fallback font bounds, not browser font acceptance.',
        'All commands are compared byte for byte, including measurement-surface font changes.',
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
  const report = await probeTextDocumentCandidate(), output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${report.observations.length * 4} text-document draws; ${report.mismatches.length} mismatched fixtures.`);
}
