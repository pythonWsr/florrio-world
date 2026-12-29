import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { openWrappedTextOriginal, wrappedTextSources } from './wrapped-text-probe.mjs';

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

export async function probeWrappedTextRender({ emscripten = false } = {}) {
  const original = await openWrappedTextOriginal();
  const fixtures = [
    ['empty', ''], ['ascii', 'alpha beta gamma'], ['newlines', '\nA\n\nBC\n'],
    ['punctuation', 'a,b c-d.e'], ['cjk', '\u4e2d\u6587\u4e16\u754c'],
  ].flatMap(([name, text]) => [-16, 0, 4, 16, 18].flatMap(fontSize =>
    [0, 24, 1000].flatMap(width => [
      { clip: [-10000, -10000, 20000, 20000], allocated: [1000, 1000] },
      { clip: [0, 0, 0, 0], allocated: [1000, 1000] },
      { clip: [8, 22.4, 16, 22.4], allocated: [24, 22.4] },
      { clip: [100, 100, -10, -10], allocated: [0, 0] },
      { clip: [-10, -10, 30, 30], allocated: [-1, -1] },
    ].flatMap(placement => [
      { origin: [0, 0], transform: [1, 0, 0, 1, 0, 0], roundJoin: false, roundCap: false },
      { origin: [10, -5], transform: [2, 1, 3, 4, 5, 7], roundJoin: true, roundCap: true },
    ].map(view => ({ name, text, fontSize, width, ...placement, ...view }))))));
  const observations = fixtures.map(fixture => {
    const owner = original.make(fixture.text, fixture.fontSize);
    original.wrap(owner, fixture.width);
    original.measure(owner);
    const first = original.draw(owner, fixture);
    const repeated = original.draw(owner, fixture);
    return { ...fixture, original: [first.commandsHex, repeated.commandsHex] };
  });
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-wrapped-text-render-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-DCLIENT_CLEAN_BROWSER_RUNTIME=1', '-fno-fast-math', '-ffp-contract=off',
      ...(emscripten ? [
        '--cache', path.join(root, 'build/client/emscripten-cache'),
        '-sENVIRONMENT=node', '-sWASM_ASYNC_COMPILATION=0', '-sEXIT_RUNTIME=1',
      ] : []),
      '-Iclient', 'tests/client/wrapped-text-render-probe-driver.cpp',
      ...wrappedTextSources, '-o', executable,
    ]);
    const input = observations.map(item => [
      Buffer.from(item.text).toString('hex') || '-', floatBits(item.fontSize),
      floatBits(item.width), ...item.clip.map(floatBits), ...item.origin.map(floatBits),
      ...item.allocated.map(floatBits), ...item.transform.map(floatBits),
      Number(item.roundJoin), Number(item.roundCap),
    ].join(' ')).join('\n');
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], `${input}\n`).trimEnd().split('\n');
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, item] of observations.entries()) {
      item.candidate = output[index].trim().split(' ').map(hex => hex === '-' ? '' : hex);
      item.matches = item.candidate.length === 2 &&
        item.candidate.every((hex, at) => hex === item.original[at]);
      if (!item.matches) mismatches.push(item);
    }
    return {
      schema: 'client.wrapped-text-render-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: original.transformation,
      candidateRuntime: emscripten ? 'emscripten-node' : 'native',
      candidateSources: await Promise.all([
        ...wrappedTextSources, 'client/ui/wrapped_text.hpp',
        'tests/client/wrapped-text-render-probe-driver.cpp',
      ].map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      observations, mismatches,
      result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Original-only owner and placement construction; original function bodies and data remain unchanged.',
        'Existing wrapping/measurement evidence reused before draw, with fallback font bounds.',
        'Byte-length deterministic width host, not browser font acceptance.',
        'Only wrapped text drawing is covered; parent stacks and actual Settings ownership remain separate.',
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
  const report = await probeWrappedTextRender(), output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${report.observations.length} wrapped text render cases; ${report.mismatches.length} mismatches.`);
}
