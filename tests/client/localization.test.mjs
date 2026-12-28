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
  directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-client-localization-'));
  for (const config of ['diagnostic', 'release']) {
    const variable = `CLIENT_${config.toUpperCase()}_DIRECTORY`;
    const out = process.env[variable] ?? path.join(directory, config);
    if (!process.env[variable]) await buildCandidate({ config, out });
    candidates[config] = await openCandidate(out);
  }
});

after(async () => {
  if (directory) await fs.rm(directory, { recursive: true, force: true });
});

function install(exports, value) {
  const bytes = typeof value === 'string' ? Buffer.from(value, 'utf8') : value;
  const pointer = exports.Qf(bytes.length || 1);
  new Uint8Array(exports.Nf.buffer, pointer, bytes.length).set(bytes);
  return { pointer, length: bytes.length };
}

function withText(exports, text, action) {
  const value = install(exports, text);
  try { return action(value.pointer, value.length); }
  finally { exports.Pf(value.pointer); }
}

function load(exports, locale, text, name = 'test.txt') {
  return withText(exports, locale, (localePointer, localeLength) =>
    withText(exports, name, (namePointer, nameLength) =>
      withText(exports, text, (textPointer, textLength) =>
        exports.localization_load(localePointer, localeLength, namePointer,
          nameLength, textPointer, textLength))));
}

function select(exports, locale) {
  return withText(exports, locale, (pointer, length) =>
    exports.localization_select(pointer, length));
}

function locale(exports) {
  const size = exports.localization_locale_size();
  const pointer = exports.Qf(size || 1);
  try {
    assert.equal(exports.localization_locale_copy(pointer, size), size);
    return Buffer.from(new Uint8Array(exports.Nf.buffer, pointer, size)).toString();
  } finally { exports.Pf(pointer); }
}

function count(exports, locale) {
  return withText(exports, locale, (pointer, length) =>
    exports.localization_key_count(pointer, length));
}

function contains(exports, key, english = false) {
  return withText(exports, key, (pointer, length) =>
    exports.localization_contains(pointer, length, Number(english)));
}

function result(exports) {
  const size = exports.localization_result_size();
  const pointer = exports.Qf(size || 1);
  try {
    assert.equal(exports.localization_result_copy(pointer, size), size);
    return {
      text: Buffer.from(new Uint8Array(exports.Nf.buffer, pointer, size)).toString(),
      error: exports.localization_result_error(),
      errors: exports.localization_result_errors(),
    };
  } finally { exports.Pf(pointer); }
}

function render(exports, text, argumentsHandle = 0, format = false) {
  const size = withText(exports, text, (pointer, length) =>
    format ? exports.localization_format(pointer, length, argumentsHandle) :
      exports.localization_translate(pointer, length, argumentsHandle));
  assert.equal(exports.localization_result_size(), size);
  return result(exports);
}

function varuint(value) {
  const bytes = [];
  do {
    const part = value & 127;
    value >>>= 7;
    bytes.push(part | (value ? 128 : 0));
  } while (value);
  return Buffer.from(bytes);
}

function decodeArguments(exports, values) {
  const chunks = [varuint(values.length)];
  for (const [kind, value, rarity] of values) {
    if (kind === 'i32') {
      const encoded = value < 0 ? (-value * 2 - 1) >>> 0 : (value * 2) >>> 0;
      chunks.push(varuint(3), varuint(encoded));
    } else if (kind === 'u32') {
      chunks.push(varuint(7), varuint(value));
    } else if (kind === 'f64') {
      const bytes = Buffer.alloc(8);
      bytes.writeDoubleLE(value);
      chunks.push(varuint(10), bytes);
    } else if (kind === 'string') {
      chunks.push(varuint(11), Buffer.from(value), Buffer.from([0]));
    } else if (kind === 'mob' || kind === 'petal') {
      chunks.push(varuint(kind === 'mob' ? 12 : 15), varuint(value),
        Buffer.from([rarity]));
    } else {
      throw new Error(`Unknown synthetic argument kind: ${kind}`);
    }
  }
  return withText(exports, Buffer.concat(chunks), (pointer, length) => {
    const handle = exports.localized_arguments_decode(pointer, length);
    assert.equal(exports.localized_arguments_error(handle), 0);
    assert.equal(exports.localized_arguments_count(handle), values.length);
    return handle;
  });
}

function withArguments(exports, values, action) {
  const handle = decodeArguments(exports, values);
  try { return action(handle); }
  finally { exports.localized_arguments_release(handle); }
}

function assertText(actual, expected) {
  assert.deepEqual(actual, { text: expected, error: 0, errors: 0 });
}

test('embedded resources load into owned catalogs and select supported locales', () => {
  for (const { exports: e } of Object.values(candidates)) {
    e.localization_reset();
    assert.equal(locale(e), 'en_US');
    assert(e.localization_load_embedded() > 10000);
    assert(e.localization_load_skipped() > 0);
    assert.equal(e.localization_load_invalid(), 0);
    assert(count(e, 'en_US') > 1000);
    assert(count(e, 'zh_CN') > 1000);
    assert.equal(contains(e, 'Colors/common'), 1);
    assert.equal(contains(e, 'UI/Settings/Title'), 1);
    assertText(render(e, 'UI/Settings/Title'), 'Settings');
    assertText(render(e, 'Colors/common'), '#7EEF6D');
    assert.equal(select(e, 'zh_CN'), 1);
    assert.equal(locale(e), 'zh_CN');
    assertText(render(e, 'UI/Settings/Title'), '\u8bbe\u7f6e');
    assert.equal(select(e, 'en'), 1);
    assert.equal(locale(e), 'en_US');
    assert.equal(select(e, 'missing_locale'), 0);
    assert.equal(locale(e), 'en_US');
    assert.equal(select(e, 'en_US'), 1);
    assertText(render(e, 'Rarities/common/NameColored'),
      '<c val="#7EEF6D">Common</c>');
    e.localization_reset();
    assert.equal(contains(e, 'UI/Settings/Title'), 0);
  }
});

test('source parsing preserves values and reports malformed records without partial templates', () => {
  for (const { exports: e } of Object.values(candidates)) {
    e.localization_reset();
    assert.equal(load(e, 'en_US', [
      '# comment',
      '',
      '  Test/Name =  first = value  \r',
      'Test/Name=last',
      'Test/Empty=',
      'Test/Literal=\\{literal}',
      'missing separator',
      '=missing key',
      'Test/Bad={0',
      'Test/BadEscape=\\q',
      '',
    ].join('\n')), 4);
    assert.equal(e.localization_load_skipped(), 2);
    assert.equal(e.localization_load_invalid(), 4);
    assert.equal(count(e, 'en_US'), 3);
    assertText(render(e, 'Test/Name'), 'last');
    assertText(render(e, 'Test/Empty'), '');
    assertText(render(e, 'Test/Literal'), '{literal}');
    assert.equal(contains(e, 'Test/Bad'), 0);
    assert.equal(load(e, 'en_US', 'Test/Name=replaced', 'changelog.txt'), 0);
    assert.equal(e.localization_load_skipped(), 1);
    assertText(render(e, 'Test/Name'), 'last');
  }
});

test('references inherit their selected locale and remap semantic argument vectors', () => {
  for (const { exports: e } of Object.values(candidates)) {
    e.localization_reset();
    load(e, '', 'Base=base');
    load(e, 'en_US', [
      'Word=English',
      'EnglishOnly={#Word}',
      'ExplicitEnglish={@Word}',
      'LocalMissing={#OnlyEnglish}',
      'OnlyEnglish=english-only',
      'Join={0}/{1}',
      'Pair={#Join:1:0}',
      'Tail={#Join:1-}',
      'Alternatives={#Missing#Word}',
      'Nested={#Choice/{0:1orN}}',
      'Choice/1=one',
      'Choice/N=many',
    ].join('\n'));
    load(e, 'test', [
      'Word=Local',
      'LocalMissing={#OnlyEnglish}',
      'ExplicitEnglish={@EnglishOnly}',
      'Join={0}+{1}',
      'Pair={#Join:1:0}',
      'Tail={#Join:1-}',
    ].join('\n'));
    assert.equal(select(e, 'test'), 1);
    assert.equal(contains(e, 'EnglishOnly'), 1);
    assert.equal(contains(e, 'EnglishOnly', true), 1);
    assertText(render(e, 'EnglishOnly'), 'English');
    assertText(render(e, 'ExplicitEnglish'), 'English');
    assertText(render(e, 'Base'), 'base');
    assert.equal(render(e, 'LocalMissing').error, 4);
    assertText(render(e, 'Alternatives'), 'English');
    withArguments(e, [['string', 'first'], ['string', 'second'],
      ['string', 'third']], handle => {
      assertText(render(e, 'Pair', handle), 'second+first');
      assertText(render(e, 'Tail', handle), 'second+third');
    });
    withArguments(e, [['i32', 1]], handle =>
      assertText(render(e, 'Nested', handle), 'one'));
    withArguments(e, [['f64', 1.25]], handle =>
      assertText(render(e, 'Nested', handle), 'many'));
  }
});

test('typed argument handles feed escaped strings, numeric selectors and locale time formatting', () => {
  for (const { exports: e } of Object.values(candidates)) {
    e.localization_reset();
    e.localization_load_embedded();
    withArguments(e, [['i32', -2147483648], ['u32', 4294967295],
      ['f64', 12.5], ['string', '<tag>&']], handle => {
      assertText(render(e, '{0}|{1}|{2}|{3}', handle, true),
        '-2147483648|4294967295|12.5|&lt;tag&gt;&');
      assertText(render(e, '{3:raw}', handle, true), '<tag>&');
      assertText(render(e, '{3:raw:ignored}', handle, true), '<tag>&');
    });
    withArguments(e, [['i32', -123], ['f64', -21.75],
      ['f64', Infinity]], handle => {
      assertText(render(e, '{0:lastDigit}/{0:secondToLastDigit}', handle, true), '3/2');
      assertText(render(e, '{1:lastDigit}/{1:secondToLastDigit}', handle, true), '1/2');
      assertText(render(e, '{2:lastDigit}/{2:secondToLastDigit}', handle, true), '8/0');
      assertText(render(e, '{0:1orN}/{1:1orN}/{2:1orN}', handle, true), 'N/N/N');
    });
    withArguments(e, [['f64', 1234.5], ['f64', 0.125], ['f64', 61],
      ['f64', 3600]], handle => {
      assertText(render(e, '{0:short}', handle, true), '1.2k');
      assertText(render(e, '{0:tooltip}', handle, true), '1.2k');
      assertText(render(e, '{1:perc}', handle, true), '12.5');
      assertText(render(e, '{2:time}', handle, true), '1 minute');
      assertText(render(e, '{3:time}', handle, true), '1 hour');
    });
    withArguments(e, [['f64', 1250], ['f64', -1250]], handle => {
      assertText(render(e, '{0:tooltip}/{1:tooltip}', handle, true), '1.2k/-1250');
      e.localization_alt_pressed(1);
      assertText(render(e, '{0:tooltip}/{1:tooltip}', handle, true), '1250/-1250');
      e.localization_alt_pressed(0);
      assertText(render(e, '{0:tooltip}', handle, true), '1.2k');
    });
    withArguments(e, [['petal', 1, 9], ['mob', 1, 0]], handle => {
      assertText(render(e, '{0:rarity}/{1:rarity}', handle, true), 'unique/common');
      assert.equal(render(e, '{0:rarity:is-unique}', handle, true).error, 2);
      assert.equal(render(e, '{0}', handle, true).error, 2);
    });
  }
});

test('functions, error counters and result copies remain bounded and independent of input storage', () => {
  for (const { exports: e } of Object.values(candidates)) {
    e.localization_reset();
    assertText(render(e, '{!input}', 0, true), 'Mouse');
    e.localization_touch_input(1);
    assertText(render(e, '{!input}', 0, true), 'Touch');
    assertText(render(e, 'a{!zws}b/a{!zws:ignored}b', 0, true), 'a\u200Bb/a\u200Bb');
    assertText(render(e, '{!cmp:8:%%:2}/{!cmp:8:>:9}', 0, true), '1/0');
    assertText(render(e, '{!math:7:%:4}/{!math:2:+:3}', 0, true), '3/5');
    assertText(render(e, '{!choose:1000:10:a:b:c:d}', 0, true), 'd');
    assertText(render(e, '{!choose:0:10:a:b:c:d}', 0, true), 'a');
    e.localization_random_seed(42);
    const random = [];
    for (let index = 0; index < 32; ++index) {
      const generated = render(e, '{!rand:3:7}', 0, true);
      assert.equal(generated.error, 0);
      const value = Number(generated.text);
      assert(value >= 3 && value <= 7);
      random.push(value);
    }
    e.localization_random_seed(42);
    for (const value of random) {
      assertText(render(e, '{!rand:3:7}', 0, true), String(value));
    }
    e.localization_random_seed(42);
    const fixed = render(e, '{!rand:7:7}', 0, true);
    assertText(fixed, '7');
    const afterFixed = render(e, '{!rand:3:7}', 0, true);
    e.localization_random_seed(42);
    assertText(render(e, '{!rand:3:7}', 0, true), afterFixed.text);
    e.localization_random_seed(0);
    const zeroSeed = render(e, '{!rand:-3:2}', 0, true);
    e.localization_random_seed(1);
    assertText(render(e, '{!rand:-3:2}', 0, true), zeroSeed.text);
    e.localization_random_seed(123);
    for (let index = 0; index < 16; ++index) {
      const generated = render(e, '{!rand:-2147483648:2147483647}', 0, true);
      assert.equal(generated.error, 0);
      const value = Number(generated.text);
      assert(Number.isInteger(value) && value >= -2147483648 && value <= 2147483647);
    }
    e.localization_random_seed(42);
    const reversed = render(e, '{!rand:2:1}', 0, true);
    assert.equal(reversed.error, 0);
    assert(Number.isInteger(Number(reversed.text)));
    e.localization_random_seed(42);
    assertText(render(e, '{!rand:2:1}', 0, true), reversed.text);
    assertText(render(e, '{!rand:7:7}', 0, true), '7');
    assert.equal(render(e, '{!missing}', 0, true).error, 3);
    assert.equal(render(e, '{!cmp:1:unknown:2}', 0, true).error, 7);
    assert.deepEqual(render(e, '{0}/{1}', 0, true),
      { text: '/', error: 2, errors: 2 });
    assert.equal(render(e, '{0', 0, true).error, 1);
    assert.equal(render(e, 'Not/A/Key').error, 4);
    load(e, 'en_US', 'Cycle={#Cycle}');
    assert.equal(render(e, 'Cycle').error, 5);

    const input = install(e, 'owned result');
    assert.equal(e.localization_format(input.pointer, input.length, 0), input.length);
    new Uint8Array(e.Nf.buffer, input.pointer, input.length).fill(120);
    e.Pf(input.pointer);
    assertText(result(e), 'owned result');
    const destination = e.Qf(32);
    new Uint8Array(e.Nf.buffer, destination, 32).fill(0xa5);
    assert.equal(e.localization_result_copy(destination, 4), 0);
    assert(new Uint8Array(e.Nf.buffer, destination, 32).every(value => value === 0xa5));
    assert.equal(e.localization_result_copy(destination, 12), 12);
    assert.equal(new Uint8Array(e.Nf.buffer, destination + 12, 1)[0], 0xa5);
    e.Pf(destination);

    const released = decodeArguments(e, [['string', 'gone']]);
    e.localized_arguments_release(released);
    assert.throws(() => withText(e, '{0}', (pointer, length) =>
      e.localization_format(pointer, length, released)), WebAssembly.RuntimeError);
    e.localization_reset();
    assertText(render(e, '{!input}', 0, true), 'Mouse');
    assertText(result(e), 'Mouse');
  }
});

test('Of resets localization catalogs, result ownership, and decoded argument handles', () => {
  for (const { exports: e } of Object.values(candidates)) {
    e.localization_reset();
    assert.equal(load(e, 'en_US', 'Owned=owned/{0}'), 1);
    const handle = decodeArguments(e, [['string', 'argument']]);
    assertText(render(e, 'Owned', handle), 'owned/argument');
    e.Of();
    assert.equal(contains(e, 'Owned'), 0);
    assert.equal(e.localization_result_size(), 0);
    assert.throws(() => e.localized_arguments_error(handle), WebAssembly.RuntimeError);
  }
});
