import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { after, before, test } from 'node:test';

import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { openCandidate } from '../../tools/client/recovery/candidate-runner.mjs';

let directory;
const candidates = {};

before(async () => {
  directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-client-string-registry-'));
  for (const config of ['diagnostic', 'release']) {
    const out = process.env[`CLIENT_${config.toUpperCase()}_DIRECTORY`] ??
      path.join(directory, config);
    if (!process.env[`CLIENT_${config.toUpperCase()}_DIRECTORY`]) {
      await buildCandidate({ config, out });
    }
    candidates[config] = await openCandidate(out);
  }
});

after(async () => {
  if (directory) await fs.rm(directory, { recursive: true, force: true });
});

function allocateKey(exports, bytes) {
  const pointer = exports.Qf(bytes.length || 1);
  if (bytes.length) new Uint8Array(exports.Nf.buffer, pointer, bytes.length).set(bytes);
  return pointer;
}

function key(exports, value) {
  const bytes = Buffer.isBuffer(value) ? value : Buffer.from(value);
  return { pointer: allocateKey(exports, bytes), length: bytes.length };
}

test('embedded resources lazily build the ordered string registry', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    e.string_registry_reset();
    assert.equal(e.string_registry_size(), 0);
    assert.equal(e.string_registry_initialized(), 0);
    e.string_registry_initialize_embedded();
    assert.equal(e.string_registry_size(), 4135);
    assert.equal(e.string_registry_initialized(), 1);
    assert.equal(e.string_registry_initialize_count(), 1);

    const common = key(e, 'Colors/common');
    assert.equal(e.string_registry_lookup(common.pointer, common.length), 1);
    assert.equal(e.string_registry_lookup_value(), 1);
    e.string_registry_initialize_embedded();
    assert.equal(e.string_registry_size(), 4135);
    assert.equal(e.string_registry_initialize_count(), 1);
    assert.equal(e.string_registry_lookup(common.pointer, common.length), 1);
    assert.equal(e.string_registry_lookup_value(), 1);
    const first = e.Qf(32);
    assert.equal(e.string_registry_key_copy(1, first, 32), common.length);
    assert.equal(Buffer.from(e.Nf.buffer, first, common.length).toString(),
      'Colors/common');
    const undead = Buffer.from('Colors/undead');
    const undeadPointer = e.Qf(32);
    assert.equal(e.string_registry_key_copy(23, undeadPointer, 32), undead.length);
    assert.deepEqual(Buffer.from(e.Nf.buffer, undeadPointer, undead.length), undead);
    const achievement = Buffer.from('Achievements/0/Name');
    const achievementPointer = e.Qf(32);
    assert.equal(e.string_registry_key_copy(24, achievementPointer, 32),
      achievement.length);
    assert.deepEqual(Buffer.from(e.Nf.buffer, achievementPointer, achievement.length),
      achievement);
    const lastKey = Buffer.from('HI/Death/Revive');
    const lastKeyPointer = e.Qf(32);
    assert.equal(e.string_registry_key_copy(4134, lastKeyPointer, 32),
      lastKey.length);
    assert.deepEqual(Buffer.from(e.Nf.buffer, lastKeyPointer, lastKey.length),
      lastKey);

    const locale = key(e, 'en_US');
    const language = e.Qf(64);
    const languageLength = Buffer.byteLength('English (US)');
    assert.equal(e.string_registry_locale_name_copy(locale.pointer, locale.length,
      language, 64), languageLength);
    assert.equal(Buffer.from(e.Nf.buffer, language, languageLength).toString(),
      'English (US)');
    const alias = key(e, 'en');
    assert.equal(e.string_registry_locale_name_copy(alias.pointer, alias.length,
      language, 64), languageLength);
    assert.equal(Buffer.from(e.Nf.buffer, language, languageLength).toString(),
      'English (US)');
    assert.equal(e.string_registry_lookup(common.pointer, common.length), 1);
    assert.equal(e.string_registry_lookup_value(), 1);
    assert.equal(e.string_registry_locale_name_copy(locale.pointer, locale.length,
      language, 64), languageLength);
    assert.equal(Buffer.from(e.Nf.buffer, language, languageLength).toString(),
      'English (US)');

    const missing = key(e, 'missing');
    assert.equal(e.string_registry_lookup(missing.pointer, missing.length), 0);
    assert.equal(e.string_registry_lookup_value(), 0);
    assert.equal(e.string_registry_translate(missing.pointer, missing.length), 0);
    assert.equal(e.string_registry_missing_count(), 1);
    const destination = e.Qf(32);
    const missingLength = e.string_registry_missing_copy(destination, 32);
    assert.equal(missingLength, missing.length);
    assert.equal(Buffer.from(e.Nf.buffer, destination, missingLength).toString(),
      'missing');

    assert.equal(e.string_registry_translate(common.pointer, common.length), 1);
    assert.equal(e.string_registry_missing_count(), 1);

    const binary = key(e, Buffer.from([0, 0xff, 0x41]));
    e.string_registry_set(binary.pointer, binary.length, 0xffffffff);
    assert.equal(e.string_registry_lookup(binary.pointer, binary.length), 1);
    assert.equal(e.string_registry_lookup_value() >>> 0, 0xffffffff);
    assert.equal(e.string_registry_erase(binary.pointer, binary.length), 1);
    assert.equal(e.string_registry_erase(binary.pointer, binary.length), 0);

    e.Pf(common.pointer);
    e.Pf(locale.pointer);
    e.Pf(alias.pointer);
    e.Pf(first);
    e.Pf(undeadPointer);
    e.Pf(achievementPointer);
    e.Pf(lastKeyPointer);
    e.Pf(language);
    e.Pf(missing.pointer);
    e.Pf(binary.pointer);
    e.Pf(destination);
  }
});

test('reset clears values, initialization state, and missing-key history', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    const value = key(e, 'value');
    const missing = key(e, 'gone');
    e.string_registry_reset();
    e.string_registry_set(value.pointer, value.length, 9);
    assert.equal(e.string_registry_lookup(value.pointer, value.length), 0);
    assert.equal(e.string_registry_size(), 4135);
    assert.equal(e.string_registry_translate(missing.pointer, missing.length), 0);
    assert.equal(e.string_registry_initialize_count(), 1);
    assert.equal(e.string_registry_missing_count(), 1);
    e.string_registry_reset();
    assert.equal(e.string_registry_size(), 0);
    assert.equal(e.string_registry_initialized(), 0);
    assert.equal(e.string_registry_initialize_count(), 0);
    assert.equal(e.string_registry_missing_count(), 0);
    assert.equal(e.string_registry_lookup(value.pointer, value.length), 0);
    assert.equal(e.string_registry_size(), 4135);
    e.Pf(value.pointer);
    e.Pf(missing.pointer);
  }
});

test('Of preserves the initialized registry and live runtime allocations', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    e.string_registry_reset();
    const item = key(e, 'live-runtime');
    const allocation = e.Qf(4096);
    const heap = new Uint8Array(e.Nf.buffer);
    heap.fill(0x5a, allocation, allocation + 4096);
    e.string_registry_initialize_embedded();
    for (let index = 0; index < 4; ++index) {
      e.Of();
      assert.equal(e.string_registry_size(), 4135);
      const common = key(e, 'Colors/common');
      assert.equal(e.string_registry_lookup(common.pointer, common.length), 1);
      assert.equal(e.string_registry_lookup_value(), 1);
      assert.equal(e.string_registry_initialize_count(), 1);
      e.Pf(common.pointer);
      assert(heap.subarray(allocation, allocation + 4096).every(byte => byte === 0x5a));
    }
    e.Pf(allocation);
    e.Pf(item.pointer);
  }
});
