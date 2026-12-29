#!/usr/bin/env node

import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { BUILD, JS_SHA, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports, root } from './original-runner.mjs';

// These locations describe only the frozen original, never the typed parser.
const original = Object.freeze({
  profilePresent: 5662544,
  tag1: 5655584,
  gallery: 5655600,
  tag3: 5661137,
  tag5: 5661144,
  tag6: 5661164,
  tag7: 5661168,
  tag8: 5661176,
  tag9: 5661200,
  shop: 5661224,
  tag11: 5661256,
  tag12: 5661280,
  tag13: 5661288,
  tag14: 5661312,
  tag14Present: 5661328,
  tag16: 5662320,
  tag16Present: 5662336,
});
const byte = value => Buffer.from([value]);
const unsigned = value => {
  value = BigInt(value);
  const bytes = [];
  do {
    const part = Number(value & 127n);
    value >>= 7n;
    bytes.push(part | (value ? 128 : 0));
  } while (value);
  return Buffer.from(bytes);
};
const signed = value => unsigned(BigInt.asUintN(64, (value << 1n) ^ (value >> 63n)));
const finite = (value, present = true) => {
  const bytes = Buffer.alloc(9);
  bytes[0] = present ? 255 : 254;
  bytes.writeDoubleLE(value, 1);
  return bytes;
};
const fixed = Buffer.concat([Buffer.from([12, 104, 0, 112, 0, 110, 0, 2, 0, 0]),
  Buffer.alloc(1190 + 142 + 3)]);
const rows = entries => {
  let previous = 0;
  const result = [];
  for (const [tag, payload] of entries) {
    if (tag === previous) {
      result.push(unsigned((((-previous) >>> 0) ^ 1) >>> 0));
      previous = 0;
    }
    result.push(unsigned((((tag - previous) >>> 0) ^ 1) >>> 0));
    if (payload !== null) result.push(unsigned(payload.length), payload);
    previous = tag;
  }
  return Buffer.concat([...result, byte(1)]);
};
const descriptorCounters = (counter = 1234, selectors = [1, 2, 0, 3]) =>
  Buffer.concat([unsigned(0xffffffff), unsigned(counter),
    ...selectors.flatMap((selector, index) => selector === 1 || selector === 2
      ? [unsigned(selector), unsigned(index ? 1 : 84), byte(index ? 0 : 9)]
      : [unsigned(selector)])]);
const shop = (selector = 1, base = 1) => Buffer.concat([unsigned(selector),
  ...(selector === 1 ? Array.from({ length: 10 }, (_, index) =>
    Buffer.concat([unsigned(base + index), byte(index), unsigned(0x1234 + index)])) : [])]);
const gallery = () => {
  const mask = Buffer.alloc(85);
  mask[0] = 1; mask[1] = 2; mask[84] = 128;
  return Buffer.concat([unsigned(mask.length), mask, unsigned(0xffffffffffffffffn),
    unsigned(0x10000000000n), unsigned(9876)]);
};

export async function probeHomeProfileTail() {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_home_profile: 2545,
    observe_profile_descriptor_union: 1280,
  });
  const module = await WebAssembly.compile(patched.bytes);
  const imports = {}, hostCalls = new Map();
  let exports;
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      const name = `${entry.module}.${entry.name}`;
      hostCalls.set(name, (hostCalls.get(name) ?? 0) + 1);
      assert.equal(name, 'a.Ka', `Undeclared profile-tail import ${name}`);
      const [destination, source, length] = args;
      const bytes = new Uint8Array(exports.Nf.buffer);
      assert(destination >= 0 && source >= 0 && length >= 0);
      assert(destination + length <= bytes.length && source + length <= bytes.length);
      bytes.copyWithin(destination, source, source + length);
      return 0;
    };
  }
  exports = (await WebAssembly.instantiate(module, imports)).exports;
  const bytes = new Uint8Array(exports.Nf.buffer), view = new DataView(bytes.buffer);
  const allocate = size => {
    const pointer = exports.Qf(Math.max(size, 16));
    assert(pointer > 0 && pointer + size <= bytes.length);
    bytes.fill(0, pointer, pointer + size);
    return pointer;
  };
  const makeReader = input => {
    const source = allocate(input.length), reader = allocate(16);
    bytes.set(input, source);
    view.setUint32(reader, source, true);
    view.setUint32(reader + 4, input.length, true);
    return { reader, source };
  };
  const releaseReader = ({ reader, source }) => {
    exports.Pf(reader);
    exports.Pf(source);
  };
  const optionalFloat = pointer => bytes[pointer + 8]
    ? view.getFloat64(pointer, true) : null;
  const descriptors = pointer => ({
    counter: view.getUint32(pointer, true),
    descriptors: Array.from({ length: 4 }, (_, index) => {
      const at = pointer + 4 + index * 3, selector = bytes[at + 2];
      return selector ? { selector, type: bytes[at], rarity: bytes[at + 1] }
        : { selector: 0 };
    }),
  });
  const shopValue = pointer => bytes[pointer + 30] === 1
    ? Array.from({ length: 10 }, (_, index) => {
      const at = pointer + index * 3;
      return { type: bytes[at], rarity: bytes[at + 1], quantity: bytes[at + 2] };
    }) : null;
  const galleryValue = pointer => ({
    maskHex: Buffer.from(bytes.subarray(pointer, pointer + 85)).toString('hex'),
    counts: Array.from({ length: 680 }, (_, index) =>
      view.getBigUint64(pointer + 88 + index * 8, true).toString()),
  });
  const snapshot = () => ({
    tag1: Buffer.from(bytes.subarray(original.tag1, original.tag1 + 14)).toString('hex'),
    gallery: galleryValue(original.gallery),
    tag3: bytes[original.tag3] !== 0,
    tag5: descriptors(original.tag5),
    tag6: view.getUint16(original.tag6, true),
    tag7: view.getUint32(original.tag7, true),
    tag8: optionalFloat(original.tag8),
    tag9: optionalFloat(original.tag9),
    shop: shopValue(original.shop),
    tag11: optionalFloat(original.tag11),
    tag12: view.getUint32(original.tag12, true),
    tag13: optionalFloat(original.tag13),
    tag14: bytes[original.tag14Present]
      ? { counter: view.getBigUint64(original.tag14, true).toString(),
        value: view.getUint32(original.tag14 + 8, true) } : null,
    tag16: bytes[original.tag16Present]
      ? { value: view.getFloat64(original.tag16, true),
        counter: view.getBigInt64(original.tag16 + 8, true).toString() } : null,
  });
  const observations = [];
  const profile = (name, tail, check, expectedCursor) => {
    const input = Buffer.concat([fixed, tail]);
    const memory = makeReader(input);
    exports.observe_home_profile(memory.reader);
    assert(bytes[original.profilePresent], name);
    const actual = snapshot();
    check(actual);
    const cursor = view.getUint32(memory.reader + 8, true);
    assert.equal(cursor, expectedCursor ?? input.length, name);
    assert.equal(view.getUint32(memory.reader + 12, true), 0, name);
    observations.push({ name, inputBytes: input.length, inputSha256: sha256(input),
      cursor, projectionSha256: sha256(Buffer.from(JSON.stringify(actual))) });
    releaseReader(memory);
    return actual;
  };
  const one = (name, tag, payload, check) =>
    profile(name, rows([[tag, payload]]), check);

  const full = profile('complete-typed-tail', rows([
    [1, Buffer.from(Array.from({ length: 19 }, (_, index) => index * 13 + 7))],
    [2, gallery()], [3, Buffer.from([255, 170])], [4, Buffer.from([128, 129])],
    [5, descriptorCounters()], [6, Buffer.from([0x34, 0x12, 0xff])],
    [7, unsigned(0xffffffff)], [8, finite(-12.5)], [9, finite(0)],
    [10, shop()], [11, finite(1.25)], [12, unsigned(16384)], [13, finite(99.5)],
    [14, Buffer.concat([byte(1), unsigned(0xffffffffffffffffn), unsigned(0xffffffff)])],
    [16, Buffer.concat([finite(-7.25), signed(0x7fffffffffffffffn)])],
  ]), actual => {
    assert.equal(actual.tag1, '0714212e3b4855626f7c8996a3b0');
    assert.equal(actual.gallery.counts[0], '18446744073709551615');
    assert.equal(actual.gallery.counts[9], '1099511627776');
    assert.equal(actual.gallery.counts[679], '9876');
    assert.equal(actual.tag3, true);
    assert.equal(actual.tag5.counter, 1234);
    assert.deepEqual(actual.tag5.descriptors,
      [{ selector: 1, type: 84, rarity: 9 }, { selector: 2, type: 1, rarity: 0 },
        { selector: 0 }, { selector: 0 }]);
    assert.equal(actual.tag6, 0x1234);
    assert.equal(actual.tag7, 0xffffffff);
    assert.equal(actual.tag8, -12.5);
    assert.equal(actual.tag9, 0);
    assert.equal(actual.shop?.length, 10);
    assert.deepEqual(actual.shop[9], { type: 10, rarity: 9, quantity: 0x3d });
    assert.equal(actual.tag11, 1.25);
    assert.equal(actual.tag12, 16384);
    assert.equal(actual.tag13, 99.5);
    assert.deepEqual(actual.tag14, { counter: '18446744073709551615', value: 0xffffffff });
    assert.deepEqual(actual.tag16, { value: -7.25, counter: '9223372036854775807' });
  });
  profile('duplicate-replacement-and-shop-retention', rows([
    [1, Buffer.from([255, 238])], [1, byte(3)],
    [2, Buffer.from([1, 3, 7, 8])], [2, Buffer.from([1, 2, 9])],
    [3, byte(1)], [3, Buffer.alloc(0)], [4, byte(255)], [4, Buffer.alloc(0)],
    [5, descriptorCounters()], [5, Buffer.from([0, 7, 3, 3, 3, 3])],
    [6, Buffer.from([0x12, 0x34])], [6, byte(0x56)],
    [7, unsigned(1000)], [7, Buffer.alloc(0)],
    [8, finite(5)], [8, byte(0)], [9, byte(0)], [9, finite(-0)],
    [10, shop()], [10, byte(2)], [11, finite(6)], [11, finite(7)],
    [12, unsigned(777)], [12, unsigned(888)], [13, finite(8)], [13, Buffer.alloc(0)],
    [14, Buffer.from([1, 127, 126])], [14, byte(0)],
    [16, Buffer.concat([finite(9), signed(-65n)])], [16, byte(0)],
  ]), actual => {
    assert.equal(actual.tag1, '0300000000000000000000000000');
    assert.equal(actual.gallery.maskHex.slice(0, 2), '02');
    assert.equal(actual.gallery.counts[0], '0');
    assert.equal(actual.gallery.counts[1], '9');
    assert.equal(actual.tag3, false);
    assert.deepEqual(actual.tag5, { counter: 7,
      descriptors: Array.from({ length: 4 }, () => ({ selector: 0 })) });
    assert.equal(actual.tag6, 0x56);
    assert.equal(actual.tag7, 0);
    assert.equal(actual.tag8, null);
    assert(Object.is(actual.tag9, 0));
    assert.deepEqual(actual.shop, full.shop);
    assert.equal(actual.tag11, 7);
    assert.equal(actual.tag12, 888);
    assert.equal(actual.tag13, null);
    assert.equal(actual.tag14, null);
    assert.equal(actual.tag16, null);
  });
  for (const tag of [8, 9, 11, 13]) {
    for (const [name, value] of [['negative', -123.5], ['nan', NaN],
      ['positive-infinity', Infinity], ['negative-infinity', -Infinity],
      ['negative-zero', -0], ['subnormal', Number.MIN_VALUE],
      ['negative-subnormal', -Number.MIN_VALUE], ['minimum-normal', 2 ** -1022]]) {
      one(`tag-${tag}-${name}`, tag, finite(value), actual =>
        assert.equal(actual[`tag${tag}`],
          Number.isFinite(value) && Math.abs(value) >= 2 ** -1022 ? value : 0));
    }
    for (let count = 0; count < 9; ++count) {
      one(`tag-${tag}-short-${count}`, tag, finite(123).subarray(0, count),
        actual => assert.equal(actual[`tag${tag}`], count ? 0 : null));
    }
  }
  one('short-gallery-u64-counts', 2, Buffer.from([1, 3, 255, 129]), actual => {
    assert.equal(actual.gallery.counts[0], '255');
    assert.equal(actual.gallery.counts[1], '0');
  });
  one('tag14-unsigned-partial', 14, Buffer.from([1, 255, 129]), actual =>
    assert.deepEqual(actual.tag14, { counter: '255', value: 0 }));
  one('tag16-short-present-signed', 16, Buffer.from([1, 129, 1]), actual =>
    assert.deepEqual(actual.tag16, { value: 0, counter: '-65' }));
  for (const value of [-9223372036854775808n, -1n, 0n, 9223372036854775807n]) {
    one(`tag16-signed-${value}`, 16, Buffer.concat([finite(NaN), signed(value)]),
      actual => assert.deepEqual(actual.tag16, { value: 0, counter: String(value) }));
  }
  profile('shop-replace-then-clear', rows([[10, shop()], [10, shop(1, 21)], [10, byte(0)]]),
    actual => assert.equal(actual.shop, null));
  one('shop-oversized-quantity-is-low-byte', 10,
    Buffer.from([1, 1, 0, 255, 255, 255, 255, 127, 2, 1, 3]), actual => {
      assert.equal(actual.shop[0].quantity, 255);
      assert.deepEqual(actual.shop[1], { type: 2, rarity: 1, quantity: 3 });
    });
  one('shop-fifth-type-byte-is-discarded', 10,
    Buffer.from([1, 129, 128, 128, 128, 255, 9, 4]), actual =>
      assert.deepEqual(actual.shop[0], { type: 1, rarity: 9, quantity: 4 }));
  for (const value of [-Number.MIN_VALUE, -0, 2 ** -1022]) {
    one(`tag16-normalization-${value}`, 16, Buffer.concat([finite(value), signed(-65n)]),
      actual => assert.deepEqual(actual.tag16,
        { value: Math.abs(value) >= 2 ** -1022 ? value : 0, counter: '-65' }));
  }
  const unknown = Buffer.from([16, 1, 127, 126]);
  profile('unknown-tag-has-no-generic-payload-skip', unknown,
    actual => assert.equal(actual.tag7, 0), fixed.length + 2);
  for (const tag of [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16]) {
    const tail = Buffer.concat([unsigned(tag ^ 1), unsigned(0xffffffff), Buffer.from([255, 129])]);
    profile(`declared-length-truncated-${tag}`, tail, () => {});
  }
  one('tag15-owned-wire-boundary-only', 15, Buffer.from([1, 2, 3]), () => {});

  const descriptor = allocate(3);
  bytes.set([84, 9, 2], descriptor);
  for (const [name, input, expected] of [
    ['retains-on-unknown-selector', byte(3), [84, 9, 2]],
    ['clears-on-zero-selector', byte(0), [84, 9, 0]],
    ['mob-descriptor-replaces-selector-one', Buffer.from([1, 84, 9]), [84, 9, 1]],
    ['mob-type-85-is-invalid', Buffer.from([2, 85, 0]), [0, 0, 2]],
  ]) {
    const memory = makeReader(input);
    exports.observe_profile_descriptor_union(memory.reader, descriptor);
    assert.deepEqual(Array.from(bytes.subarray(descriptor, descriptor + 3)), expected, name);
    observations.push({ name, inputBytes: input.length, inputSha256: sha256(input),
      cursor: view.getUint32(memory.reader + 8, true), output: expected });
    releaseReader(memory);
  }
  exports.Pf(descriptor);
  return {
    schema: 'world.client-home-profile-tail-observation/1',
    build: BUILD,
    originalSha256: sha256(wasm),
    jsSha256: sha256(js),
    transformation: patched.transformation,
    declaredHostImports: { 'a.Ka': 'original complete-memory copyWithin' },
    hostCalls: Object.fromEntries(hostCalls),
    caseCount: observations.length,
    observations,
    limits: [
      'Original f2545/helper execution only, not browser startup or account authorization.',
      'Original memory locations are observation-only; typed runtime uses owned domain fields.',
      'Tag 15 asserts framing only. Its 967-byte decoded settings object is not a wire format.',
      'Neutral extension names do not claim recovered UI consumers or profile readiness.',
    ],
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const args = process.argv.slice(2);
  assert(args.length === 0 || (args.length === 2 && args[0] === '--out' && args[1]),
    'Usage: node tools/client/recovery/home-profile-tail-probe.mjs [--out report.json]');
  const text = `${JSON.stringify(await probeHomeProfileTail(), null, 2)}\n`;
  if (args.length) {
    const output = path.resolve(args[1]);
    await fs.mkdir(path.dirname(output), { recursive: true });
    await fs.writeFile(output, text);
    console.log(output);
  } else {
    process.stdout.write(text);
  }
}
