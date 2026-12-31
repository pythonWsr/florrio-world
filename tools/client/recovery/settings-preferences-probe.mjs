import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { openSettingsStorageOriginal } from './settings-storage-probe.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const driver = 'tests/client/settings-preferences-probe-driver.cpp';
export const settingsPreferencesSources = [
  'client/ui/settings_preferences.cpp', 'client/core/local_storage.cpp'];
const realmValues = ['', 'vultr-miami', 'vultr-frankfurt', 'vultr-tokyo'];
const languageValues = ['', 'en_US', 'zh_CN', 'zh_TW', 'vi_VN', 'pt_BR', 'ja_JP', 'ru_RU'];

// Exact records retained from the default-favorites original fixture, not a codec.
const codec = [
  { quality: 0, record: 'AAAAgD8BAA==' },
  { quality: 1, record: 'AQAAgD8BAA==' },
  { quality: 2, record: 'AgAAgD8BAA==' },
  { quality: 158, record: 'ngEAAIA/AQA=' },
  { quality: 255, record: '/wEAAIA/AQA=' },
];

function execute(command, arguments_, input) {
  const result = spawnSync(command, arguments_, {
    cwd: root, input, encoding: 'utf8', maxBuffer: 16 * 1024 * 1024,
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

function snapshot(value) {
  const { qualityScale, ...rest } = value;
  return { ...rest, qualityScaleBits: bits(qualityScale) };
}

function selection(kind, selected) {
  return { kind, selected, ...(kind === 'quality' ? {} : {
    value: (kind === 'realm' ? realmValues : languageValues)[selected],
  }) };
}

const save = id => ({ kind: 'save', id });

function scenarios() {
  const cases = [
    { name: 'realm-sequence', actions: [1, 1, 3, 0].map(index => selection('realm', index)) },
    { name: 'realm-matching-current', realm: 'vultr-miami', override: 'forced-server',
      actions: [selection('realm', 1)] },
    { name: 'realm-clears-override', override: 'forced-server',
      actions: [selection('realm', 1)] },
    { name: 'realm-cache-retained', storage: { florrio_realm: 'vultr-miami' },
      actions: [0, 0, 1, 2, 2, 0].map(index => selection('realm', index)) },
    { name: 'quality-coalescing', actions: [
      ...[2, 0, 1].map(index => selection('quality', index)), save(0),
      selection('quality', 2), save(1)] },
    { name: 'quality-byte-comparison', actions: [
      ...[258, 256, 513, 0xffffffff, 0xffffff00, 1].map(index => selection('quality', index)),
      save(0), selection('quality', 158), save(1),
      selection('quality', 255), save(2)] },
    { name: 'quality-cached-identical-record', actions: [
      selection('quality', 0), save(0), selection('quality', 1),
      selection('quality', 0), save(1)] },
    { name: 'language-sequence',
      actions: [1, 1, 2, 0, 0].map(index => selection('language', index)) },
    { name: 'language-all-options',
      actions: [...languageValues.keys(), 0, 0].map(index => selection('language', index)) },
    { name: 'language-positive-cache', storage: { florrio_lang: 'zh_CN' },
      actions: [2, 6, 0, 0].map(index => selection('language', index)) },
    { name: 'language-c-string-prefix', storage: { florrio_lang: 'zh_CN\0ja_JP' },
      actions: [2, 6, 0, 0].map(index => selection('language', index)) },
    { name: 'language-c-string-leading-nul', storage: { florrio_lang: '\0zh_CN' },
      actions: [0, 0, 1, 1, 0].map(index => selection('language', index)) },
    { name: 'empty-storage-values', storage: {
      florrio_lang: '', florrio_realm: '', florrio_settings: '' },
      actions: [selection('language', 0), selection('realm', 1),
        selection('quality', 0), save(0)] },
    { name: 'storage-unavailable', unavailable: true, actions: [
      selection('realm', 1), selection('language', 2),
      selection('quality', 0), save(0), selection('language', 0),
      selection('language', 0)] },
  ];
  for (const kind of ['realm', 'quality', 'language']) {
    const key = kind === 'quality' ? 'florrio_settings' : `florrio_${kind === 'language' ? 'lang' : kind}`;
    cases.push({ name: `${kind}-write-fault`, fault: { operation: 'set', key },
      actions: kind === 'quality' ? [selection(kind, 0), save(0)]
        : [selection(kind, kind === 'realm' ? 1 : 2),
          selection(kind, kind === 'realm' ? 1 : 2)] });
  }
  cases.push({ name: 'language-delete-fault', storage: { florrio_lang: 'zh_CN' },
    fault: { operation: 'delete', key: 'florrio_lang' },
    actions: [selection('language', 0)] });
  cases.push({ name: 'language-read-fault', fault: { operation: 'get', key: 'florrio_lang' },
    applyFaultAfterStartup: true, actions: [selection('language', 2)] });
  return cases;
}

async function originalScenario(item) {
  // Read-fault injection during startup would test a different boundary.
  const fault = item.applyFaultAfterStartup ? {} : item.fault;
  const original = await openSettingsStorageOriginal({
    storage: item.storage, unavailable: item.unavailable, fault,
  });
  assert.equal(original.initializationError, null);
  if (item.realm !== undefined) original.assign(5455656, item.realm);
  if (item.override !== undefined) original.assign(5455680, item.override);
  const initial = snapshot(original.snapshot());
  if (item.applyFaultAfterStartup) Object.assign(fault, item.fault);
  const observations = [];
  for (const action of item.actions) {
    const value = action.kind === 'save'
      ? original.fireTimer(action.id)
      : original.react(action.kind, action.selected);
    observations.push({ error: value.error, events: value.events,
      after: snapshot(value.after) });
  }
  return { original, initial, observations };
}

export async function probeSettingsPreferences() {
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-preferences-'));
  try {
    const executable = path.join(temporary, 'candidate');
    execute(process.env.CXX ?? 'c++', [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-fast-math', '-ffp-contract=off', '-Iserver', '-Iclient',
      driver, ...settingsPreferencesSources, 'server/core/json.cpp', '-o', executable,
    ]);
    const inputs = [], records = [], transformations = [];
    for (const item of scenarios()) {
      const run = await originalScenario(item);
      transformations.push({ name: item.name, ...run.original.transformation });
      inputs.push(JSON.stringify({
        storage: item.storage ?? {}, unavailable: item.unavailable ?? false,
        fault: item.fault ?? null, codec, initial: run.initial, actions: item.actions,
      }));
      records.push({ name: item.name, actions: item.actions, expected: run.observations });
    }
    const lines = execute(executable, [], `${inputs.join('\n')}\n`).trimEnd().split('\n');
    assert.equal(lines.length, records.length);
    const observations = [];
    for (const [index, line] of lines.entries()) {
      const candidate = JSON.parse(line), record = records[index];
      assert.equal(candidate.length, record.expected.length);
      for (const [step, value] of candidate.entries()) {
        const expected = record.expected[step];
        observations.push({
          scenario: record.name, step, action: record.actions[step],
          expected, candidate: value,
          matches: JSON.stringify(value) === JSON.stringify(expected)
            || JSON.stringify(sortKeys(value)) === JSON.stringify(sortKeys(expected)),
        });
      }
    }
    const mismatches = observations.filter(item => !item.matches);
    return {
      schema: 'client.settings-preferences-candidate-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all([
        driver, 'client/ui/settings_preferences.hpp', ...settingsPreferencesSources,
        'server/core/json.hpp', 'server/core/json.cpp',
      ].map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      transformations, scenarios: records.length, observations, mismatches,
      result: mismatches.length ? 'different' : 'bounded-exact',
      limitations: [
        'Reaction boundaries start from declared original startup state; startup and localization initialization are not candidate equivalence claims.',
        'Default-favorites records are explicit codec fixtures; a complete local-record codec remains a required dependency.',
        'Realm preparation is an explicit offline callback fixture, not a socket or live Hello acceptance.',
        'The storage capability and timer host are declared fixtures; natural browser scheduling is not exercised.',
        'Failure continuations are bounded cache observations, not acceptance of natural frames after an exception.',
        'No Ready action, gameplay entry or credential operation is invoked.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

function sortKeys(value) {
  if (Array.isArray(value)) return value.map(sortKeys);
  if (value && typeof value === 'object')
    return Object.fromEntries(Object.keys(value).sort().map(key => [key, sortKeys(value[key])]));
  return value;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const report = await probeSettingsPreferences(), output = path.resolve(process.argv[3]);
  await fs.mkdir(path.dirname(output), { recursive: true });
  await fs.writeFile(output, `${JSON.stringify(report, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${report.observations.length} Settings preference reactions; ${report.mismatches.length} mismatches.`);
}
