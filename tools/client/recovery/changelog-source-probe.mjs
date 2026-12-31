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
const sources = [
  'client/core/changelog.cpp', 'client/core/localization_data.cpp',
  'client/core/changelog_source.cpp', 'client/core/changelog_read_state.cpp',
  'client/core/local_storage.cpp',
];
const customKey = 'florrio_custom_changelog';
const hex = value => Buffer.from(value).toString('hex');
const inputHex = value => hex(value) || '-';
const record = (locale, revision) =>
  Buffer.from(`${locale}\0${revision}\0`).toString('base64');
const replacement = 'Later replacement\n\tMust not replace retained document.\n';

function execute(command, args, input) {
  const result = spawnSync(command, args, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 256 * 1024 * 1024,
    env: { ...process.env, EM_CACHE: path.join(root, 'build/client/emscripten-cache') },
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  return result.stdout;
}

async function originalInstance(module, fixture, available, saved) {
  let e;
  const values = new Map();
  if (fixture.source !== undefined) values.set(customKey, fixture.source);
  if (saved !== undefined) values.set('changelog', saved);
  const effects = [];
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
          effects.push('available');
          return Number(!available);
        }
        const key = cstring(get(args[2]));
        assert([customKey, 'changelog'].includes(key), key);
        if (args[0] === 4625006) {
          effects.push(`read:${key}`);
          if (!values.has(key)) return 0;
          return allocString(values.get(key));
        }
        if (args[0] === 4624956) {
          effects.push(`remove:${key}`);
          values.delete(key);
          return 0;
        }
        if (args[0] === 4624894) {
          const value = cstring(get(args[2] + 4));
          effects.push(`write:${key}:${value}`);
          values.set(key, value);
          return 0;
        }
      }
      throw new Error(`Undeclared import ${item.module}.${item.name} ${args}`);
    };
  }
  ({ exports: e } = await WebAssembly.instantiate(module, imports));
  bytes().set(Buffer.from(fixture.locale), 5989556);
  bytes()[5989567] = fixture.locale.length;
  bytes()[5989568] = 1;
  const entries = () => {
    const count = get(5664956), start = get(5664964);
    const text = (at, size) => hex(bytes().subarray(at, at + size));
    return Array.from({ length: count }, (_, index) => {
      const at = start + index * 20;
      return { date: text(get(at), get(at + 4)),
        lines: Array.from({ length: get(at + 8) }, (_, line) => {
          const row = get(at + 16) + line * 8;
          return text(get(row), get(row + 4));
        }) };
    });
  };
  const snapshot = value => ({
    value, sourceInitialized: !!bytes()[5664968],
    acknowledged: !!bytes()[5664985],
    revision: bytes()[5664984] ? nativeString(5664972) : null,
    entries: bytes()[5664968] ? entries() : null,
    effects: effects.map(hex),
    stored: [...values].sort(([a], [b]) => a.localeCompare(b))
      .map(([key, value]) => [key, hex(value)]),
  });
  return {
    revision() {
      e.observe_revision();
      bytes()[5664984] = 1;
      return nativeString(5664972);
    },
    step(kind) {
      effects.length = 0;
      let value = false;
      if (kind === 'document') {
        if (!bytes()[5664968]) {
          e.observe_document();
          bytes()[5664968] = 1;
        }
      } else if (kind === 'attention') value = !!e.observe_attention();
      else if (kind === 'mark') e.observe_mark();
      else if (kind === 'replace') values.set(customKey, replacement);
      else {
        assert.equal(kind, 'remove-saved');
        const key = allocString('changelog');
        e.observe_remove(key);
        e.Pf(key);
      }
      return snapshot(value);
    },
  };
}

export async function probeChangelogSource({ emscripten = false } = {}) {
  const wasm = await fs.readFile(path.join(root, 'reference/52618cae/client.wasm'));
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  const patched = addFunctionExports(wasm, {
    observe_document: 1624, observe_attention: 7450, observe_mark: 2445,
    observe_revision: 2446, observe_remove: 732,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const fixtures = [
    ...['en_US', 'ja_JP', 'pt_BR', 'ru_RU', 'vi_VN', 'zh_CN', 'zh_TW']
      .map(locale => ({ name: `embedded-${locale}`, locale })),
    ...[
      '', '\0after', '# comment\n', '\n', 'Heading without body', '\t\n',
      'Date\n\tFirst\n\tSecond\nOld\n\tOlder\n',
      'Date\0tail\n\tNot reached\n',
      'Date\n\tBody\0tail\n',
      '\u66f4\u65b0\n\t\u6d4b\u8bd5\ud83c\udf38\n',
      `${'D'.repeat(90)}\n\t${'body '.repeat(60)}\n`,
    ].map((source, index) => ({ name: `custom-${index}`, locale: 'en_US', source })),
  ];
  const observations = [];
  for (const fixture of fixtures) {
    for (const mode of ['old', 'other-locale', 'missing', 'empty', 'current', 'unavailable']) {
      const available = mode !== 'unavailable';
      const revision = (await originalInstance(module, fixture, available)).revision();
      const saved = mode === 'missing' ? undefined : mode === 'empty' ? ''
        : record(mode === 'other-locale' ? 'different' : fixture.locale,
          mode === 'current' ? revision : 'old');
      for (const startupDocument of [false, true]) {
        const operations = [
          ...(startupDocument ? ['document'] : []),
          'attention', 'attention', 'document', 'replace', 'document',
          'mark', 'attention', 'mark', 'remove-saved', 'attention',
        ];
        const original = await originalInstance(module, fixture, available, saved);
        const expected = operations.map(kind => original.step(kind));
        observations.push({
          name: `${fixture.name}:${mode}:${startupDocument ? 'startup' : 'lazy'}`,
          ...fixture, mode, available, saved, revision, operations, expected,
        });
        // Include the full boundary identity in each case's unambiguous name.
        observations.at(-1).name =
          `${fixture.name}:${mode}:${startupDocument ? 'startup' : 'lazy'}`;
      }
    }
  }
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-changelog-source-'));
  try {
    const executable = path.join(temporary, emscripten ? 'candidate.cjs' : 'candidate');
    execute(emscripten ? process.env.EMXX ?? 'em++' : process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror', '-Iclient',
      ...sources,
      ...(emscripten ? ['client/browser/changelog_revision.cpp'] : []),
      'tests/client/changelog-source-probe-driver.cpp',
      ...(emscripten ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576'] : []),
      '-o', executable,
    ]);
    const input = observations.map(item => [
      JSON.stringify(item.locale), Number(item.available),
      Number(item.source !== undefined), inputHex(item.source ?? ''),
      Number(item.saved !== undefined), inputHex(item.saved ?? ''),
      inputHex(replacement), item.revision, ...item.operations,
    ].join(' ')).join('\n') + '\n';
    const actual = execute(emscripten ? process.execPath : executable,
      emscripten ? [executable] : [], input).trimEnd().split('\n').map(JSON.parse);
    assert.equal(actual.length, observations.length);
    const mismatches = [];
    for (const [index, item] of observations.entries()) {
      item.candidate = actual[index];
      item.matches = isDeepStrictEqual(item.expected, item.candidate);
      if (!item.matches) mismatches.push(item);
      if (item.source !== undefined) item.sourceSha256 = sha256(Buffer.from(item.source));
      delete item.source;
    }
    return {
      schema: 'client.changelog-source-differential/1', build: BUILD,
      originalSha256: ORIGINAL_SHA, transformation: patched.transformation,
      runtime: emscripten ? 'emscripten-node' : 'native',
      fingerprintLibraryVerified: emscripten,
      candidateSources: await Promise.all(sources.map(async file => ({
        path: file, sha256: sha256(await fs.readFile(path.join(root, file))),
      }))),
      observations, mismatches,
      limitations: [
        'Original code and data are unchanged; analysis-only guards mirror the original cached document call sites.',
        'Synthetic browser storage and selected locales do not establish complete startup or page pixel equivalence.',
        'Native tests receive original revision strings; SDK cases compute actual pinned wasm32 libc++ revisions.',
        'Allocation failure, malformed UTF-8 and host exceptions are outside this differential; native core tests separately cover removal and revision exceptions.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const output = process.argv[2];
  assert(output, 'Expected a new report path');
  const report = await probeChangelogSource({
    emscripten: process.argv.includes('--emscripten'),
  });
  await fs.writeFile(output, JSON.stringify(report, null, 2) + '\n', { flag: 'wx' });
  console.log(`${report.observations.length} cases; ${report.mismatches.length} mismatches`);
  process.exitCode = report.mismatches.length ? 1 : 0;
}
