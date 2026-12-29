import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { addFunctionExports } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const original = Object.freeze({
  accountPresent: 5662544,
  subsystemInitialized: 5662552,
  dataInitialized: 5662553,
  profileReady: 5662554,
  storageUnavailable: 4632807,
  writeStorage: 4624894,
});
const byte = value => Buffer.from([value]);
const unsigned = value => {
  value = BigInt(value);
  const result = [];
  do {
    const low = Number(value & 127n);
    value >>= 7n;
    result.push(low | (value ? 128 : 0));
  } while (value);
  return Buffer.from(result);
};
const signed = value => unsigned(BigInt.asUintN(64, (value << 1n) ^ (value >> 63n)));
const string = value => Buffer.concat([Buffer.from(value), byte(0)]);
const number = value => {
  const result = Buffer.alloc(8);
  result.writeDoubleLE(value);
  return result;
};
const fields = rows => {
  let previous = 0;
  const result = [];
  for (const [tag, payload] of rows) {
    if (tag <= previous) {
      result.push(unsigned((((-previous) >>> 0) ^ 1) >>> 0));
      previous = 0;
    }
    result.push(unsigned(((tag - previous) >>> 0) ^ 1),
      unsigned(payload.length), payload);
    previous = tag;
  }
  return Buffer.concat([...result, byte(1)]);
};
const fixed = ({
  handle = '', pin = '', nickname = '', ban = null, flag = false,
  counter = 0n, experience = 0n, inventory = null, progress = null,
  packed = 0, after = 0n, discarded = 0,
} = {}) => Buffer.concat([
  byte(12), string(handle), string(pin), string(nickname),
  ...(ban === null ? [byte(flag ? 2 : 0)]
    : [byte(1), unsigned(ban), byte(flag ? 1 : 0)]),
  signed(counter), signed(experience),
  inventory ? Buffer.concat(inventory.map(unsigned)) : Buffer.alloc(1190),
  progress ?? Buffer.alloc(142), byte(packed), signed(after), unsigned(discarded),
]);
const profile = (rows = [], options) => Buffer.concat([fixed(options), fields(rows)]);
const optionalNumber = (value, present = true) =>
  present ? Buffer.concat([byte(255), number(value)]) : byte(254);

export function homeProfileSnapshotCases() {
  const cases = [];
  const add = (name, input) => cases.push({ name, input });
  add('minimal-installed-fallbacks', Buffer.from([12, 0]));
  add('complete-defaults', profile());
  for (const length of [0, 10, 11, 32, 256]) {
    add(`owned-strings-${length}`, profile([], {
      handle: 'h'.repeat(length), pin: 'p'.repeat(length),
      nickname: 'n'.repeat(length),
    }));
  }
  add('raw-non-utf8-strings', profile([], {
    handle: Buffer.from([255, 128, 65]), pin: Buffer.from([254, 129]),
    nickname: Buffer.from([253, 130]),
  }));
  for (const ban of [null, 0n, 127n, 128n, (1n << 64n) - 1n]) {
    for (const flag of [false, true]) {
      add(`ban-${ban}-${flag}`, profile([], { ban, flag }));
    }
  }
  for (const counter of [0n, -1n, 1n, -(1n << 63n), (1n << 63n) - 1n]) {
    add(`signed-${counter}`, profile([], {
      counter, experience: counter, after: counter,
    }));
  }
  add('all-inventory-u32-widths-and-progress', profile([], {
    inventory: Array.from({ length: 1190 }, (_, index) =>
      [0, 127, 128, 16383, 16384, 0x0fffffff, 0xffffffff][index % 7]),
    progress: Buffer.from(Array.from({ length: 142 }, (_, index) => index * 71 + 19)),
    packed: 255, discarded: 0xffffffff,
  }));
  for (let flags = 0; flags < 16; ++flags) {
    add(`packed-${flags}`, profile([], { packed: flags }));
  }
  const allMask = Buffer.alloc(85, 255);
  const allCounts = Array.from({ length: 680 }, (_, index) =>
    unsigned([0n, 127n, 128n, (1n << 64n) - 1n][index % 4]));
  const gallery = Buffer.concat([unsigned(85), allMask, ...allCounts]);
  const descriptor = (selector, type = 84, rarity = 9) =>
    Buffer.concat([unsigned(selector),
      ...(selector === 1 || selector === 2
        ? [unsigned(type), ...(type ? [byte(rarity)] : [])] : [])]);
  const descriptors = Buffer.concat([unsigned(0xffffffff), unsigned(0xffffffff),
    descriptor(0), descriptor(1), descriptor(2, 1, 0), descriptor(1, 256, 255)]);
  const shop = Buffer.concat([byte(1),
    ...Array.from({ length: 10 }, (_, index) => Buffer.concat([
      unsigned(index ? 118 : 0), ...(index ? [byte(index)] : []),
      unsigned(index * 39 + 127),
    ]))]);
  const fullRows = [
    [1, Buffer.from(Array.from({ length: 19 }, (_, index) => index * 43 + 9))],
    [2, gallery], [3, byte(255)], [4, Buffer.from('ignored')],
    [5, descriptors], [6, Buffer.from([255, 128, 77])],
    [7, unsigned(0xffffffff)], [8, optionalNumber(123.5)],
    [9, optionalNumber(-456.75)], [10, shop],
    [11, optionalNumber(Number.MAX_VALUE)], [12, unsigned(0xffffffff)],
    [13, optionalNumber(-Number.MAX_VALUE)],
    [14, Buffer.concat([byte(1), unsigned((1n << 64n) - 1n), unsigned(0xffffffff)])],
    [15, Buffer.from([1, 1, 0, 255, 1, 0])],
    [16, Buffer.concat([byte(1), number(987.25), signed(-(1n << 63n))])],
  ];
  add('complete-populated-profile', profile(fullRows));
  for (const [tag, payload] of fullRows) {
    add(`tag-${tag}-populated`, profile([[tag, payload]]));
    add(`tag-${tag}-empty`, profile([[tag, Buffer.alloc(0)]]));
    add(`tag-${tag}-replaced`, profile([[tag, payload], [tag, Buffer.alloc(0)]]));
  }
  for (const value of [0, -0, Number.MIN_VALUE, -Number.MIN_VALUE,
    2 ** -1022, -(2 ** -1022), Infinity, -Infinity, NaN]) {
    const payload = optionalNumber(value);
    add(`float-${number(value).toString('hex')}`, profile([
      [8, payload], [9, payload], [11, payload], [13, payload],
      [16, Buffer.concat([payload, signed(123n)])],
    ]));
  }
  for (const selector of [0, 1, 2, 3, 255, 0xffffffff]) {
    add(`descriptor-selectors-${selector}`, profile([[5,
      Buffer.concat([byte(12), unsigned(987),
        ...Array.from({ length: 4 }, () => descriptor(selector))])]]));
  }
  const source = profile(fullRows, {
    handle: 'a-owned-handle', pin: 'support-pin', nickname: 'nickname',
    ban: (1n << 64n) - 1n, flag: true, counter: -(1n << 63n),
    experience: (1n << 63n) - 1n, after: -8192n,
  });
  for (const length of [2, 3, 8, 20, 30, 64, 127, 1024, 1348,
    ...Array.from({ length: 40 }, (_, index) => source.length - 40 + index)]) {
    if (length > source.indexOf(0, 1)) {
      add(`populated-prefix-${length}`, source.subarray(0, length));
    }
  }
  return cases;
}

function canonicalBoundary(snapshot) {
  let cursor = 0;
  const variable = () => {
    let value = 0n;
    for (let shift = 0n; shift <= 63n; shift += 7n) {
      assert(cursor < snapshot.length);
      const valueByte = snapshot[cursor++];
      value |= BigInt(valueByte & 127) << shift;
      if (!(valueByte & 128)) return value;
    }
    assert.fail('Oversized canonical unsigned value');
  };
  const terminated = () => {
    const end = snapshot.indexOf(0, cursor);
    assert(end >= cursor);
    cursor = end + 1;
  };
  terminated();
  assert.equal(snapshot.subarray(0, cursor - 1).toString('ascii'), BUILD);
  assert.equal(variable(), 12n);
  for (let count = 0; count < 3; ++count) terminated();
  const ban = snapshot[cursor++] & 1;
  if (ban) { variable(); ++cursor; }
  variable(); variable();
  for (let count = 0; count < 1190; ++count) variable();
  cursor += 142 + 1;
  variable();
  assert.equal(variable(), 0n);
  const observedTags = [];
  let tag = 0;
  while (true) {
    const delta = Number(variable()) ^ 1;
    if (!delta) break;
    tag += delta;
    observedTags.push(tag);
    const length = Number(variable());
    assert(cursor + length <= snapshot.length);
    cursor += length;
  }
  assert.deepEqual(observedTags, [1, 2, 5, 6, 7, 8, 9, 10, 11, 12, 13, 16]);
  const payloadBytes = cursor;
  variable(); variable();
  assert.equal(cursor, snapshot.length, 'Separate trailer has exactly two unsigned values');
  return payloadBytes;
}

async function originalSnapshots(cases) {
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  assert(js.includes('4624894:(a,b)=>{window.localStorage[y(a)]=y(b)}'));
  assert(js.includes('4632807:()=>{try{return window.localStorage,!1}catch(a){return!0}}'));
  const patched = addFunctionExports(wasm, { observe_dispatch: 2418 });
  const module = await WebAssembly.compile(patched.bytes);
  let exports, bytes, view;
  let snapshot = null, copies = 0, accesses = 0, writes = 0;
  const text = pointer => {
    const end = bytes.indexOf(0, pointer);
    assert(end >= pointer && pointer > 0);
    return Buffer.from(bytes.subarray(pointer, end)).toString('utf8');
  };
  const imports = {};
  for (const entry of WebAssembly.Module.imports(module)) {
    assert.equal(entry.kind, 'function');
    imports[entry.module] ??= {};
    imports[entry.module][entry.name] = (...args) => {
      const name = `${entry.module}.${entry.name}`;
      if (name === 'a.Ka') {
        const [destination, source, length] = args;
        assert(destination >= 0 && source >= 0 && length >= 0);
        assert(destination + length <= bytes.length && source + length <= bytes.length);
        bytes.copyWithin(destination, source, source + length);
        ++copies;
        return 0;
      }
      assert.equal(name, 'a.a', `Undeclared canonical-profile import ${name}`);
      const [operation, , argumentsPointer] = args;
      if (operation === original.storageUnavailable) {
        ++accesses;
        return 0;
      }
      assert.equal(operation, original.writeStorage);
      assert.equal(text(view.getUint32(argumentsPointer, true)), 'cached_account_data');
      assert(bytes[original.accountPresent] && bytes[original.profileReady]);
      snapshot = Buffer.from(text(view.getUint32(argumentsPointer + 4, true)), 'base64');
      ++writes;
      return 0;
    };
  }
  exports = (await WebAssembly.instantiate(module, imports)).exports;
  bytes = new Uint8Array(exports.Nf.buffer);
  view = new DataView(bytes.buffer);
  const allocate = size => {
    const result = exports.Qf(size);
    assert(result > 0 && result + size <= bytes.length);
    bytes.fill(0, result, result + size);
    return result;
  };
  const capacity = Math.max(...cases.map(row => row.input.length)) + 16;
  const input = allocate(capacity), reader = allocate(16), owner = allocate(65536);
  bytes[original.subsystemInitialized] = 1;
  bytes[original.dataInitialized] = 1;
  const results = [];
  for (const row of cases) {
    const envelope = Buffer.concat([byte(72), unsigned(row.input.length), row.input]);
    assert(envelope.length <= capacity);
    bytes.set(envelope, input);
    view.setUint32(reader, input, true);
    view.setUint32(reader + 4, envelope.length, true);
    view.setUint32(reader + 8, 0, true);
    view.setUint32(reader + 12, 0, true);
    exports.observe_dispatch(owner, reader, 0);
    assert.equal(view.getUint32(reader + 8, true), envelope.length, row.name);
    assert(bytes[original.accountPresent], `${row.name}: installed profile`);
    assert(snapshot, row.name);
    const payloadBytes = canonicalBoundary(snapshot);
    results.push({ bytes: snapshot.subarray(0, payloadBytes),
      snapshotBytes: snapshot.length, snapshotSha256: sha256(snapshot),
      payloadBytes });
  }
  assert.equal(accesses, 1);
  return { results, transformation: patched.transformation, copies, accesses, writes };
}

async function candidateSnapshots(cases) {
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-profile-snapshot-'));
  try {
    const executable = path.join(temporary, 'candidate');
    const command = process.env.CXX ?? 'c++';
    const arguments_ = ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
      '-Iclient', 'tests/client/home-profile-snapshot-driver.cpp',
      'client/net/home_profile_snapshot.cpp', 'client/net/home_profile.cpp',
      'client/net/packet_reader.cpp', 'client/net/packet_writer.cpp',
      '-o', executable];
    const compilation = spawnSync(command, arguments_, { cwd: root, encoding: 'utf8' });
    assert.equal(compilation.status, 0, compilation.stderr || compilation.error?.message);
    const result = spawnSync(executable, [], { cwd: root, encoding: 'utf8',
      input: cases.map(row => row.input.toString('hex')).join('\n') + '\n',
      maxBuffer: 32 * 1024 * 1024 });
    assert.equal(result.status, 0, result.stderr || result.error?.message);
    const rows = result.stdout.trim().split('\n');
    assert.equal(rows.length, cases.length);
    return { results: rows.map(row => Buffer.from(row, 'hex')),
      compiler: command, arguments: arguments_.slice(0, -2) };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

export async function probeHomeProfileSnapshot() {
  const cases = homeProfileSnapshotCases();
  const originalResults = await originalSnapshots(cases);
  const candidateResults = await candidateSnapshots(cases);
  const observations = cases.map((row, index) => {
    const reference = originalResults.results[index];
    const candidate = candidateResults.results[index];
    assert.deepEqual(candidate, reference.bytes, row.name);
    return { name: row.name, inputBytes: row.input.length,
      inputSha256: sha256(row.input), payloadBytes: candidate.length,
      payloadSha256: sha256(candidate), snapshotBytes: reference.snapshotBytes,
      snapshotSha256: reference.snapshotSha256 };
  });
  return {
    schema: 'client.home-profile-snapshot-observation/1',
    build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
    transformation: originalResults.transformation,
    driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
    canonicalTags: [1, 2, 5, 6, 7, 8, 9, 10, 11, 12, 13, 16],
    imports: { completeMemoryCopies: originalResults.copies,
      storageAccesses: originalResults.accesses,
      storageWrites: originalResults.writes },
    candidate: { compiler: candidateResults.compiler,
      arguments: candidateResults.arguments },
    observations,
    result: 'canonical-payload-observed-not-homepage-accepted',
    limitations: [
      'Only the canonical build/profile payload through its terminator is recovered.',
      'The separate two-value integrity trailer is not reconstructed or verified.',
      'Standard Base64 decoding observes original output; no replacement text codec is introduced.',
      'The original dispatcher uses explicit subsystem guards, not natural browser startup.',
      'This probe neither establishes successful browser persistence nor complete homepage acceptance.',
    ],
  };
}

async function main() {
  assert.equal(process.argv.length, 4, 'Expected --out <new-file>');
  assert.equal(process.argv[2], '--out');
  const destination = path.resolve(process.argv[3]);
  const result = await probeHomeProfileSnapshot();
  await fs.mkdir(path.dirname(destination), { recursive: true });
  await fs.writeFile(destination, `${JSON.stringify(result, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${result.observations.length} canonical profile payloads.`);
}

if (process.argv[1] &&
    await fs.realpath(path.resolve(process.argv[1])).catch(() => undefined) === fileURLToPath(import.meta.url)) {
  await main();
}
