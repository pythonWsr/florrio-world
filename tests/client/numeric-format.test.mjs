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
  directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-client-numeric-format-'));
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

function installString(exports, value) {
  const bytes = Buffer.from(value, 'utf8');
  const pointer = exports.Qf(bytes.length || 1);
  new Uint8Array(exports.Nf.buffer, pointer, bytes.length).set(bytes);
  return { pointer, length: bytes.length };
}

test('numeric formatting and stream flags use value semantics in both candidates', () => {
  for (const { exports: e } of Object.values(candidates)) {
    const digits = value => {
      const packed = e.numeric_format_four(value) >>> 0;
      return Buffer.from([packed & 0xff, (packed >>> 8) & 0xff,
        (packed >>> 16) & 0xff, packed >>> 24]).toString();
    };
    for (let value = 0; value <= 9999; ++value) {
      assert.equal(digits(value), String(value).padStart(4, '0'));
    }
    assert.throws(() => e.numeric_format_four(10000), WebAssembly.RuntimeError);
    assert.equal(e.numeric_stream_base(0), 0);
    assert.equal(e.numeric_stream_base(64), 8);
    assert.equal(e.numeric_stream_base(8), 16);
    assert.equal(e.numeric_stream_base(74), 10);
  }
});

test('numeric parser reports end, recognition and overflow without host calls', () => {
  for (const { exports: e } of Object.values(candidates)) {
    const cases = [
      ['  -42 tail', 0, 0xffffffffffffffd6n, 5, 1],
      ['0xff!', 0, 255n, 4, 1],
      ['0755', 0, 493n, 4, 1],
      ['101', 2, 5n, 3, 1],
      ['', 0, 0n, 0, 0],
      [' \t\n', 0, 0n, 0, 0],
      ['+', 0, 0n, 0, 0],
      ['-', 0, 0n, 0, 0],
      ['none', 0, 0n, 0, 0],
      ['0x', 0, 0n, 2, 1],
      ['0xg', 0, 0n, 2, 1],
      ['09', 0, 0n, 1, 1],
      ['0b10', 0, 0n, 1, 1],
      ['123\0tail', 0, 123n, 3, 1],
      ['123', 1, 0n, 0, 0],
      ['123', 37, 0n, 0, 0],
      ['18446744073709551615', 10, 0xffffffffffffffffn, 20, 1],
    ];
    for (const [text, base, value, end, status] of cases) {
      const { pointer, length } = installString(e, text);
      assert.equal(BigInt.asUintN(64, e.numeric_parse_value(pointer, length, base)),
        value, text);
      assert.equal(e.numeric_parse_end(pointer, length, base), end, text);
      assert.equal(e.numeric_parse_status(pointer, length, base), status, text);
      e.Pf(pointer);
    }

    for (const text of ['18446744073709551616', '-18446744073709551616',
      `${'9'.repeat(10000)}x`]) {
      const overflow = installString(e, text);
      assert.equal(BigInt.asUintN(64,
        e.numeric_parse_value(overflow.pointer, overflow.length, 10)),
      0xffffffffffffffffn);
      assert.equal(e.numeric_parse_end(overflow.pointer, overflow.length, 10),
        text.endsWith('x') ? text.length - 1 : text.length);
      assert.equal(e.numeric_parse_status(overflow.pointer, overflow.length, 10), 3);
      e.Pf(overflow.pointer);
    }
  }
});

test('word-pair shifts and byte scans are stable across boundary distances', () => {
  for (const { exports: e } of Object.values(candidates)) {
    const value = 0x0123456789abcdefn;
    const left = distance => BigInt.asUintN(64, e.numeric_shift_left(value, distance));
    const right = distance => BigInt.asUintN(64, e.numeric_shift_right(value, distance));
    for (let distance = 0; distance <= 80; ++distance) {
      assert.equal(left(distance), distance >= 64 ? 0n :
        BigInt.asUintN(64, value << BigInt(distance)));
      assert.equal(right(distance), distance >= 64 ? 0n :
        value >> BigInt(distance));
    }

    const pointer = e.Qf(5);
    new Uint8Array(e.Nf.buffer, pointer, 5).set([4, 4, 4, 7, 4]);
    assert.equal(e.numeric_scan_first_different(pointer, 5, 4), 3);
    assert.equal(e.numeric_scan_first_different(pointer, 3, 4), 3);
    e.Pf(pointer);
  }
});
