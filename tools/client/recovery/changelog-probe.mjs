import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';

import { addFunctionExports } from './original-runner.mjs';
import { sha256, BUILD, ORIGINAL_SHA, JS_SHA } from './fixture.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const sources = ['client/core/changelog.cpp', 'client/core/localization_data.cpp'];

function execute(command, args, input) {
  const result = spawnSync(command, args, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 16 * 1024 * 1024,
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

export async function probeChangelog({ emscripten = false } = {}) {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, { observe_parseChangelog: 1624 });
  const module = await WebAssembly.compile(patched.bytes);
  const fixtures = [
    '', '\n', '# comment\n', '  # indented comment\n\tline\n',
    '\torphan\n', '\torphan\nDate\n\tbody\n', 'Date\n\tbody',
    'Date\n\tbody\n', 'Date\n\tbody\nNext\n', 'Date\nNext\n\tbody\n',
    'Date\n\tbody\n  \n\tcontinuation\n', 'Date\r\n\tbody\r\n',
    '\v\n\tbody\n', '\t\n', '\t\nDate\n\t\n',
    'Date\n\tone\n\n# ignored\n\ttwo\n',
    'Date\n\t# body comment\n', '# comment\r\nDate\r\n\tbody\r\n',
    'Date\0tail\n\tbody\0tail\n', 'Date\n\tbody\n\tfinal',
    'Date\n\tbody\n# final', 'Date', 'Date\n',
  ].map((source, index) => ({ name: `edge-${index}`, source }));
  for (const locale of ['en_US', 'ja_JP', 'pt_BR', 'ru_RU', 'vi_VN', 'zh_CN', 'zh_TW']) {
    fixtures.push({ name: locale, source: await fs.readFile(path.join(root,
      `reference/52618cae/embedded/i18n/${locale}/changelog.txt`), 'utf8') });
  }
  const observations = [];
  for (const fixture of fixtures) {
    let e;
    const calls = [];
    const bytes = () => new Uint8Array(e.Nf.buffer);
    const view = () => new DataView(e.Nf.buffer);
    const get = at => view().getUint32(at, true);
    const cstring = at => {
      let end = at;
      while (bytes()[end]) ++end;
      return Buffer.from(bytes().subarray(at, end)).toString('utf8');
    };
    const imports = {};
    for (const item of WebAssembly.Module.imports(module)) {
      imports[item.module] ??= {};
      imports[item.module][item.name] = (...args) => {
        if (item.module === 'a' && item.name === 'Ka') {
          bytes().copyWithin(args[0], args[1], args[1] + args[2]);
          return 0;
        }
        if (item.module === 'a' && item.name === 'a') {
          if (args[0] === 4632807) return 0;
          if (args[0] === 4625006) {
            assert.equal(cstring(get(args[2])), 'florrio_custom_changelog');
            calls.push('read-custom-changelog');
            const data = Buffer.from(`${fixture.source}\0`);
            const at = e.Qf(data.length);
            bytes().set(data, at);
            return at;
          }
          if (args[0] === 4624956) {
            calls.push('remove-custom-changelog');
            return 0;
          }
        }
        throw new Error(`Undeclared original import ${item.module}.${item.name} ${JSON.stringify(args)}`);
      };
    }
    ({ exports: e } = await WebAssembly.instantiate(module, imports));
    e.observe_parseChangelog();
    const entries = [];
    const count = get(5664956), start = get(5664964);
    const text = (at, length) => Buffer.from(bytes().subarray(at, at + length)).toString('hex');
    for (let index = 0; index < count; ++index) {
      const entry = start + index * 20, lines = [];
      for (let line = 0; line < get(entry + 8); ++line) {
        const value = get(entry + 16) + line * 8;
        lines.push(text(get(value), get(value + 4)));
      }
      entries.push({ date: text(get(entry), get(entry + 4)), lines });
    }
    observations.push({ name: fixture.name,
      source: Buffer.from(fixture.source.split('\0')[0]).toString('hex'),
      expected: entries, calls });
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-changelog-probe-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror', '-fno-exceptions',
      '-fno-rtti', '-Iclient', ...sources, 'tests/client/changelog-probe-driver.cpp',
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const output = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [],
      observations.map(item => item.source || '-').join('\n') + '\n')
      .trimEnd().split('\n').map(line => JSON.parse(line));
    assert.equal(output.length, observations.length);
    const mismatches = [];
    for (const [index, item] of observations.entries()) {
      item.candidate = output[index];
      item.matches = isDeepStrictEqual(item.expected, item.candidate);
      if (!item.matches) mismatches.push(item);
    }
    return { schema: 'client.changelog-parser-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : 'native',
      probeSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all(sources.map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      observations, mismatches, result: mismatches.length ? 'mismatched' : 'local-differential-passed',
      limitations: [
        'Only the original changelog parsing boundary is observed, not page layout, animation, storage failure or browser pixels.',
        'Custom changelog is supplied through the original browser storage import; all original function bodies and data sections are unchanged.',
        'The browser storage interface returns UTF-8 zero-terminated text, so embedded NUL truncation occurs before parsing.',
      ] };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const output = process.argv[2];
  assert(output, 'Expected a new report path');
  const report = await probeChangelog({ emscripten: process.argv.includes('--emscripten') });
  await fs.writeFile(output, JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
