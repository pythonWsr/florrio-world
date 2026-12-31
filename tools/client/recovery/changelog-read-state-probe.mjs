import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { isDeepStrictEqual } from 'node:util';
import { addFunctionExports } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const coreSources = [
  'client/core/changelog.cpp', 'client/core/localization_data.cpp',
  'client/core/changelog_read_state.cpp', 'client/core/local_storage.cpp',
];
const hex = value => Buffer.from(value).toString('hex') || '-';
const record = (locale, revision, tail = '') =>
  Buffer.from(`${locale}\0${revision}${tail}`).toString('base64');
const operations = ['attention', 'attention', 'mark', 'attention',
  'mark', 'remove', 'attention', 'attention'];

function run(command, args, input) {
  const result = spawnSync(command, args, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 16 * 1024 * 1024,
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

export async function probeChangelogReadState({ emscripten = false } = {}) {
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = addFunctionExports(wasm, {
    observe_attention: 7450, observe_mark: 2445, observe_revision: 2446,
    observe_remove: 732,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const observations = [];
  const fixtures = [
    ...await Promise.all(['en_US', 'ja_JP', 'pt_BR', 'ru_RU', 'vi_VN', 'zh_CN', 'zh_TW']
      .map(async locale => ({ name: locale, locale,
        source: await fs.readFile(path.join(root,
          `reference/52618cae/embedded/i18n/${locale}/changelog.txt`), 'utf8') }))),
    ...Array.from({ length: 20 }, (_, size) => ({
      name: `length-${size}`, locale: 'en_US',
      source: `${'D'.repeat(size + 1)}\n\t${'x'.repeat(size)}\n\tbody ${size}\n` +
        'Previous\n\tThis older entry does not select the revision.\n',
    })),
    { name: 'unicode', locale: 'zh_CN',
      source: '\u66f4\u65b0\n\t\u6d4b\u8bd5\ud83c\udf38\n\t <n/> %u\n' },
    { name: 'zero-newest-lines', locale: 'en_US', source: '\t\n' },
  ];
  for (const fixture of fixtures) {
    const modes = fixture.name === 'en_US'
      ? ['absent', 'empty', 'current', 'old', 'other-locale', 'missing-second',
        'missing-terminator', 'trailing-data', 'invalid-prefix', 'unpadded',
        'url-safe', 'unavailable']
      : ['old'];
    for (const mode of modes) {
      let e;
      const effects = [];
      let stored;
      const available = mode !== 'unavailable';
      let preparing = true;
      const bytes = () => new Uint8Array(e.Nf.buffer);
      const view = () => new DataView(e.Nf.buffer);
      const get = at => view().getUint32(at, true);
      const cstring = at => {
        let end = at;
        while (bytes()[end]) ++end;
        return Buffer.from(bytes().subarray(at, end)).toString('utf8');
      };
      const allocString = text => {
        const data = Buffer.from(`${text}\0`);
        const at = e.Qf(data.length);
        bytes().set(data, at);
        return at;
      };
      const nativeString = at => {
        const tag = view().getInt8(at + 11);
        const start = tag < 0 ? get(at) : at;
        const length = tag < 0 ? get(at + 4) : tag;
        return Buffer.from(bytes().subarray(start, start + length)).toString('utf8');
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
            if (args[0] === 4632807) {
              effects.push(hex('available'));
              return Number(!(preparing || available));
            }
            const key = cstring(get(args[2]));
            if (args[0] === 4625006) {
              if (key === 'florrio_custom_changelog') return allocString(fixture.source);
              assert.equal(key, 'changelog');
              effects.push(hex('read:changelog'));
              return stored ? allocString(stored) : 0;
            }
            if (args[0] === 4624956) {
              if (key === 'florrio_custom_changelog') return 0;
              assert.equal(key, 'changelog');
              effects.push(hex('remove:changelog'));
              stored = undefined;
              return 0;
            }
            if (args[0] === 4624894) {
              assert.equal(key, 'changelog');
              stored = cstring(get(args[2] + 4));
              effects.push(hex(`write:changelog:${stored}`));
              return 0;
            }
          }
          throw new Error(`Undeclared import ${item.module}.${item.name} ${JSON.stringify(args)}`);
        };
      }
      const seedLocale = () => {
        bytes().set(Buffer.from(fixture.locale), 5989556);
        bytes()[5989567] = fixture.locale.length;
        bytes()[5989568] = 1;
      };
      ({ exports: e } = await WebAssembly.instantiate(module, imports));
      seedLocale();
      assert.equal(cstring(427662), '%zu\n');
      assert.equal(cstring(366949), '%zu');
      e.observe_revision();
      bytes()[5664984] = 1;
      const revision = nativeString(5664972);
      assert.match(revision, /^\d{1,10}$/);
      // State observations use a separate original instance: parser reads must
      // not warm its shared LocalStorage capability/cache before the sequence.
      ({ exports: e } = await WebAssembly.instantiate(module, imports));
      seedLocale();
      bytes().set(Buffer.from(revision), 5664972);
      bytes()[5664983] = revision.length;
      bytes()[5664984] = 1;
      preparing = false;
      const seeds = {
        absent: undefined, empty: '', current: record(fixture.locale, revision, '\0'),
        old: record(fixture.locale, 'old', '\0'),
        'other-locale': record('different', 'old', '\0'),
        'missing-second': Buffer.from(fixture.locale).toString('base64'),
        'missing-terminator': record(fixture.locale, revision),
        'trailing-data': record(fixture.locale, revision, '\0ignored\0'),
        'invalid-prefix': `!${record(fixture.locale, revision)}`,
        unpadded: record(fixture.locale, revision).replace(/=+$/, ''),
        'url-safe': record(fixture.locale, '\xff\xff').replaceAll('+', '-').replaceAll('/', '_'),
        unavailable: record(fixture.locale, 'old', '\0'),
      };
      stored = seeds[mode];
      effects.length = 0;
      const key = allocString('changelog');
      const steps = [];
      for (const kind of operations) {
        const start = effects.length;
        let value = false;
        if (kind === 'attention') value = !!e.observe_attention();
        else if (kind === 'mark') e.observe_mark();
        else e.observe_remove(key);
        steps.push({ value, acknowledged: !!bytes()[5664985],
          effects: effects.slice(start), stored: stored === undefined ? null : hex(stored) });
      }
      observations.push({ name: `${fixture.name}:${mode}`, locale: fixture.locale,
        source: fixture.source, revision, available, stored: seeds[mode],
        operations, expected: steps });
    }
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-changelog-read-state-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    const sources = [...coreSources,
      ...(emscripten ? ['client/browser/changelog_revision.cpp'] : [])];
    run(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror', '-Iclient',
      ...sources, 'tests/client/changelog-read-state-probe-driver.cpp',
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const input = observations.map(item => [
      JSON.stringify(item.locale), hex(item.source), item.revision,
      Number(item.available), Number(item.stored !== undefined), hex(item.stored ?? ''),
      ...item.operations,
    ].join(' ')).join('\n') + '\n';
    const actual = run(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], input).trimEnd().split('\n').map(JSON.parse);
    assert.equal(actual.length, observations.length);
    const mismatches = [];
    for (const [index, item] of observations.entries()) {
      item.candidate = actual[index];
      item.matches = isDeepStrictEqual(item.expected, item.candidate.steps) &&
        (!emscripten || item.candidate.revision === item.revision);
      if (!item.matches) mismatches.push(item);
      item.sourceSha256 = sha256(Buffer.from(item.source));
      delete item.source;
    }
    return { schema: 'client.changelog-read-state-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : 'native',
      fingerprintLibraryVerified: emscripten, observations, mismatches,
      limitations: [
        'Native state tests receive original revision strings; only wasm32 SDK tests establish libc++ fingerprint equivalence.',
        'Unchanged original functions run with synthetic storage and selected locale; no live browser or server is observed.',
        'Fingerprint calculation and read-state sequences use separate original instances; state fixtures seed only the observed immutable locale/revision caches.',
        'Empty documents, allocation failure and malformed UTF-8 are outside the fingerprint boundary.',
      ] };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const output = process.argv[2];
  assert(output, 'Expected a new report path');
  const report = await probeChangelogReadState({
    emscripten: process.argv.includes('--emscripten'),
  });
  await fs.writeFile(output, JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
