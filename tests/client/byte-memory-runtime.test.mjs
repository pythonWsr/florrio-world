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
  directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-byte-memory-'));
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

function allocated(exports, bytes, action) {
  const pointer = exports.Qf(bytes);
  try {
    return action(pointer, new Uint8Array(exports.Nf.buffer, pointer, bytes));
  } finally {
    exports.Pf(pointer);
  }
}

test('byte-memory and array semantics are registered candidate ABI exports', () => {
  for (const [config, candidate] of Object.entries(candidates)) {
    for (const name of [
      'byte_memory_copy', 'byte_memory_move', 'byte_memory_fill',
      'byte_memory_compare', 'byte_memory_find', 'byte_memory_string_length',
      'byte_memory_compare_strings', 'byte_memory_compare_strings_n',
      'byte_memory_compare_ascii_folded', 'byte_memory_compare_ascii_folded_n',
      'byte_memory_decode_utf8',
      'array_copy_words_forward', 'array_reverse_bytes', 'array_reverse_words',
    ]) {
      assert(candidate.manifest.abi.subsystemExports.includes(name), `${config}/${name}`);
      assert.equal(typeof candidate.exports[name], 'function', `${config}/${name}`);
    }
  }
});

test('byte-memory operations use Emscripten storage and preserve range contracts', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    allocated(e, 2048, (pointer, bytes) => {
      bytes.fill(0xa5);
      for (let index = 0; index < 512; ++index) bytes[index] = index & 0xff;
      assert.equal(e.byte_memory_copy(pointer + 1024, pointer, 511), pointer + 1024);
      assert.deepEqual(bytes.subarray(1024, 1535), bytes.subarray(0, 511));
      assert.equal(bytes[1535], 0xa5);
      assert.equal(e.byte_memory_copy(pointer + 1024, pointer, 512), pointer + 1024);
      assert.deepEqual(bytes.subarray(1024, 1536), bytes.subarray(0, 512));
      assert.equal(e.byte_memory_compare(pointer, pointer + 1024, 512), 0);

      bytes.set([0, 1, 2, 3, 4, 5, 6, 7], 1600);
      assert.equal(e.byte_memory_move(pointer + 1601, pointer + 1600, 7), pointer + 1601);
      assert.deepEqual([...bytes.subarray(1600, 1608)], [0, 0, 1, 2, 3, 4, 5, 6]);
      assert.equal(e.byte_memory_move(pointer + 1600, pointer + 1601, 7), pointer + 1600);
      assert.deepEqual([...bytes.subarray(1600, 1608)], [0, 1, 2, 3, 4, 5, 6, 6]);
      assert.equal(e.byte_memory_fill(pointer + 1610, 0x123, 4), pointer + 1610);
      assert.deepEqual([...bytes.subarray(1610, 1614)], [0x23, 0x23, 0x23, 0x23]);
      assert.equal(e.byte_memory_find(pointer + 1600, 4, 8), pointer + 1604);
      assert.equal(e.byte_memory_find(pointer + 1600, 99, 8), 0);
      assert.equal(e.byte_memory_compare(pointer + 1600, pointer + 1601, 1), -1);

      assert.equal(e.byte_memory_copy(-1, -1, 0) >>> 0, 0xffffffff);
      assert.equal(e.byte_memory_move(-1, -1, 0) >>> 0, 0xffffffff);
      assert.equal(e.byte_memory_fill(-1, 0, 0) >>> 0, 0xffffffff);
      assert.equal(e.byte_memory_compare(-1, -1, 0), 0);
      assert.equal(e.byte_memory_find(-1, 0, 0), 0);
      assert.throws(() => e.byte_memory_copy(-1, pointer, 1), WebAssembly.RuntimeError);
      assert.throws(() => e.byte_memory_copy(-1, pointer, 512), WebAssembly.RuntimeError);
      assert.throws(() => e.byte_memory_fill(-1, 0, 1), WebAssembly.RuntimeError);
    });
  }
});

test('byte-memory string and UTF-8 boundaries retain sentinels and bounded reads', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    allocated(e, 128, (pointer, bytes) => {
      const view = new DataView(bytes.buffer);
      bytes.set(Buffer.from('Ab\0ignored'), 0);
      bytes.set(Buffer.from('aC\0ignored'), 32);
      assert.equal(e.byte_memory_string_length(pointer), 2);
      assert.equal(e.byte_memory_compare_strings(pointer, pointer + 32), 'A'.charCodeAt(0) - 'a'.charCodeAt(0));
      assert.equal(e.byte_memory_compare_strings_n(pointer, pointer + 32, 1), 'A'.charCodeAt(0) - 'a'.charCodeAt(0));
      assert.equal(e.byte_memory_compare_ascii_folded(pointer, pointer + 32), -1);
      assert.equal(e.byte_memory_compare_ascii_folded_n(pointer, pointer + 32, 1), 0);
      assert.equal(e.byte_memory_compare_strings_n(-1, -1, 0), 0);
      assert.equal(e.byte_memory_compare_ascii_folded_n(-1, -1, 0), 0);

      bytes.set([0xf0, 0x9f, 0x98, 0x80], 64);
      assert.equal(e.byte_memory_decode_utf8(pointer + 64, 4, pointer + 96), 4);
      assert.equal(view.getUint32(pointer + 96, true), 0x1f600);
      assert.equal(e.byte_memory_decode_utf8(pointer + 64, -1, pointer + 96), 4);
      assert.equal(e.byte_memory_decode_utf8(pointer + 64, 3, pointer + 96), -3);
      assert.equal(view.getUint32(pointer + 96, true), 0xffffffff);
      assert.equal(e.byte_memory_decode_utf8(-1, 0, pointer + 96), 0);
      assert.equal(view.getUint32(pointer + 96, true), 0xffffffff);
      bytes.set([0xed, 0xa0, 0x80], 64);
      assert.equal(e.byte_memory_decode_utf8(pointer + 64, 3, pointer + 96), -3);
      assert.equal(view.getUint32(pointer + 96, true), 0xffffffff);
      assert.throws(() => e.byte_memory_decode_utf8(pointer, 1, -1), WebAssembly.RuntimeError);
    });
  }
});

test('array operations retain forward word overlap and unaligned sequence order', () => {
  for (const candidate of Object.values(candidates)) {
    const e = candidate.exports;
    allocated(e, 128, (pointer, bytes) => {
      const view = new DataView(bytes.buffer);
      const start = pointer + 1;
      for (let index = 0; index < 4; ++index) view.setUint32(start + index * 4, index + 1, true);
      e.array_copy_words_forward(start + 4, start, 3);
      assert.deepEqual([0, 1, 2, 3].map(index => view.getUint32(start + index * 4, true)), [1, 1, 1, 1]);
      for (let index = 0; index < 4; ++index) view.setUint32(start + index * 4, index + 1, true);
      e.array_reverse_words(start, start + 16);
      assert.deepEqual([0, 1, 2, 3].map(index => view.getUint32(start + index * 4, true)), [4, 3, 2, 1]);
      bytes.set([1, 2, 3, 4, 5], 32);
      e.array_reverse_bytes(pointer + 32, pointer + 37);
      assert.deepEqual([...bytes.subarray(32, 37)], [5, 4, 3, 2, 1]);
      e.array_copy_words_forward(-1, -1, 0);
      e.array_reverse_bytes(-1, -1);
      e.array_reverse_words(-1, -1);
      assert.throws(() => e.array_reverse_words(start, start + 3), WebAssembly.RuntimeError);
      assert.throws(() => e.array_reverse_bytes(start + 1, start), WebAssembly.RuntimeError);
      assert.throws(() => e.array_copy_words_forward(-1, start, 1), WebAssembly.RuntimeError);
    });
  }
});
