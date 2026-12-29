import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { pathToFileURL } from 'node:url';
import { BUILD, ORIGINAL_SHA, JS_SHA, sha256 } from './fixture.mjs';
import { addFunctionExports } from './original-runner.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
let originalModule;

async function loadOriginal() {
  if (originalModule) return originalModule;
  const [wasm, js] = await Promise.all([
    fs.readFile(path.join(root, 'reference/52618cae/client.wasm')),
    fs.readFile(path.join(root, 'reference/52618cae/client.js')),
  ]);
  assert.equal(sha256(wasm), ORIGINAL_SHA);
  assert.equal(sha256(js), JS_SHA);
  const patched = addFunctionExports(wasm, {
    observe_localRecordStartup: 588,
    observe_localRecordSave: 7051,
  });
  originalModule = {
    module: await WebAssembly.compile(patched.bytes),
    transformation: patched.transformation,
  };
  return originalModule;
}

export async function observeSettingsLocalRecord({
  saved = null, unavailable = false, quality = null, scaleBits = null,
} = {}) {
  const { module, transformation } = await loadOriginal();
  let e;
  const storage = new Map(saved === null ? [] : [['florrio_settings', saved]]);
  const events = [];
  const bytes = () => new Uint8Array(e.Nf.buffer);
  const view = () => new DataView(e.Nf.buffer);
  const get = at => view().getUint32(at, true);
  const put = (at, value) => view().setUint32(at, value, true);
  const cstring = at => {
    const heap = bytes();
    let end = at;
    while (heap[end]) ++end;
    return Buffer.from(heap.subarray(at, end)).toString('utf8');
  };
  const allocateString = text => {
    const source = Buffer.from(`${text}\0`);
    const at = e.Qf(source.length);
    assert(at > 0);
    bytes().set(source, at);
    return at;
  };
  const stringBytes = at => {
    const heap = bytes(), allocated = heap[at + 11] & 128;
    const begin = allocated ? get(at) : at;
    const length = allocated ? get(at + 4) : heap[at + 11];
    return Buffer.from(heap.subarray(begin, begin + length));
  };
  const snapshot = () => {
    const favoritesHex = [];
    const controls = get(6245096), slots = get(6245100);
    const capacity = get(6245108);
    for (let index = 0; index < capacity; ++index) {
      if (bytes()[controls + index] < 128)
        favoritesHex.push(stringBytes(slots + index * 12).toString('hex'));
    }
    assert.equal(favoritesHex.length, get(6245104));
    return {
      quality: bytes()[6245088],
      scaleBits: get(6245092),
      favoritesHex,
      dirty: Boolean(bytes()[6245120]),
    };
  };
  const imports = {};
  for (const item of WebAssembly.Module.imports(module)) {
    assert.equal(item.kind, 'function');
    imports[item.module] ??= {};
    imports[item.module][item.name] = (...args) => {
      if (item.module === 'a' && item.name === 'Ka') {
        bytes().copyWithin(args[0], args[1], args[1] + args[2]);
        return 0;
      }
      if (item.module === 'a' && item.name === 'a') {
        const [selector, , descriptor] = args;
        if (selector === 4632807) {
          events.push({ operation: 'availability', unavailable });
          return Number(unavailable);
        }
        if (selector === 4625006) {
          const key = cstring(get(descriptor)), value = storage.get(key) || null;
          events.push({ operation: 'get', key, value });
          return value === null ? 0 : allocateString(value);
        }
        if (selector === 4624894) {
          const key = cstring(get(descriptor));
          const value = cstring(get(descriptor + 4));
          events.push({ operation: 'set', key, value });
          storage.set(key, value);
          return 0;
        }
      }
      throw new Error(`Undeclared original import ${item.module}.${item.name} ${JSON.stringify(args)}`);
    };
  }
  ({ exports: e } = await WebAssembly.instantiate(module, imports));
  e.observe_localRecordStartup();
  const initial = snapshot();
  if (quality !== null) bytes()[6245088] = quality;
  if (scaleBits !== null) put(6245092, scaleBits);
  bytes()[6245120] = 1;
  const functor = e.Qf(8);
  put(functor + 4, 6245088);
  try {
    e.observe_localRecordSave(functor);
  } finally {
    e.Pf(functor);
  }
  return {
    initial, after: snapshot(), encoded: storage.get('florrio_settings') ?? null,
    events, transformation,
  };
}

function variable(value) {
  const result = [];
  do {
    const byte = value & 127;
    value >>>= 7;
    result.push(byte | (value ? 128 : 0));
  } while (value);
  return result;
}

export function settingsLocalRecordBytes({
  quality = 2, qualityBytes = variable(quality), scaleBits = 0x3f800000,
  favorites = [''], countBytes = variable(favorites.length), suffix = [],
} = {}) {
  const scale = Buffer.alloc(4);
  scale.writeUInt32LE(scaleBits);
  return Buffer.concat([
    Buffer.from(qualityBytes), scale, Buffer.from(countBytes),
    ...favorites.map(value => Buffer.concat([
      Buffer.isBuffer(value) ? value : Buffer.from(value), Buffer.from([0]),
    ])),
    Buffer.from(suffix),
  ]);
}

export function settingsLocalRecordScenarios() {
  const cases = [
    { name: 'absent' }, { name: 'empty-storage', saved: '' },
    { name: 'unavailable', unavailable: true },
    { name: 'invalid-prefix', saved: '!' },
  ];
  const add = (name, bytes, extra = {}) =>
    cases.push({ name, saved: Buffer.from(bytes).toString('base64'), ...extra });
  for (const quality of [0, 1, 2, 3, 127, 128, 129, 254, 255, 256, 257, 16383, 0xffffffff])
    add(`quality-${quality}`, settingsLocalRecordBytes({ quality }));
  for (const qualityBytes of [
    [128], [255], [128, 128], [255, 255, 255],
    [128, 128, 128, 128, 128], [255, 255, 255, 255, 255, 7],
  ]) add(`quality-varint-${Buffer.from(qualityBytes).toString('hex')}`,
    settingsLocalRecordBytes({ qualityBytes }));
  for (const scaleBits of [
    0, 0x80000000, 1, 0x007fffff, 0x00800000, 0x80800000,
    0x3f000000, 0xbf800000, 0x7f7fffff, 0x7f800000, 0xff800000, 0x7fc12345,
  ]) add(`scale-${scaleBits.toString(16)}`, settingsLocalRecordBytes({ scaleBits }));
  for (let length = 0; length < 9; ++length)
    add(`truncated-${length}`, settingsLocalRecordBytes({ favorites: ['abc'] }).subarray(0, length));
  for (const favorites of [
    [], [''], ['', ''], ['a'], ['a', 'b'], ['b', 'a'], ['a', 'a', 'b'],
    ['a', 'b', 'c', 'd', 'e', 'f'], ['a', 'b', 'c', 'd', 'e', 'f', 'g'],
    [''], ['en_US', 'zh_CN', '日本語', 'A'.repeat(10), 'B'.repeat(11), 'C'.repeat(200)],
    Array.from({ length: 20 }, (_, index) => `favorite-${index}`),
    Array.from({ length: 127 }, (_, index) => `favorite-${index % 31}`),
    [Buffer.from([255, 254]), Buffer.from([0xc3, 0x28]), Buffer.from([0x61, 0x80])],
  ]) add(`favorites-${cases.length}`, settingsLocalRecordBytes({ favorites }));
  add('declared-extra-strings', settingsLocalRecordBytes({
    favorites: ['one', 'two'], countBytes: [7],
  }));
  add('truncated-final-string', settingsLocalRecordBytes({ favorites: ['abcdef'] }).subarray(0, 9));
  add('ignored-record-tail', settingsLocalRecordBytes({ favorites: ['one'], suffix: [1, 2, 3] }));
  const canonical = settingsLocalRecordBytes({ favorites: ['one', 'two'] }).toString('base64');
  for (const [name, saved] of [
    ['unpadded', canonical.replaceAll('=', '')],
    ['url-safe', settingsLocalRecordBytes({ scaleBits: 0x7f7fffff }).toString('base64')
      .replaceAll('+', '-').replaceAll('/', '_')],
    ['space-prefix', ` ${canonical}`],
    ['space-middle', `${canonical.slice(0, 8)} ${canonical.slice(8)}`],
    ['padding-prefix', `=${canonical}`],
    ['padding-tail', `${canonical}ignored`],
    ['nul-middle', `${canonical.slice(0, 8)}\0${canonical.slice(8)}`],
    ['single-sextet', 'A'], ['two-sextets', 'Ag'], ['three-sextets', 'AgA'],
  ]) cases.push({ name: `base64-${name}`, saved });
  add('quality-update-preserves-favorites',
    settingsLocalRecordBytes({ favorites: ['a', 'b', 'c', 'a', 'long-favorite-value'] }),
    { quality: 1 });
  for (let quality = 0; quality <= 255; ++quality)
    add(`quality-byte-${quality}`, settingsLocalRecordBytes({ quality }));
  for (const count of [1, 2, 3, 4, 5, 6, 7, 8, 9, 15, 16, 28, 29, 30, 31,
    32, 56, 57, 63, 64, 127, 128, 129, 255, 256, 257, 1024]) {
    const favorites = Array.from({ length: count }, (_, index) => `favorite-${index}`);
    add(`favorites-growth-${count}`, settingsLocalRecordBytes({ favorites }));
    add(`favorites-reversed-${count}`, settingsLocalRecordBytes({
      favorites: [...favorites].reverse(),
    }));
  }
  for (const count of [6, 7, 8, 15, 16, 31, 127, 128, 255, 1024])
    add(`favorites-declared-missing-${count}`, settingsLocalRecordBytes({
      favorites: ['one', 'two'], countBytes: variable(count),
    }));
  for (let length = 1; length < canonical.length; ++length)
    cases.push({ name: `base64-prefix-${length}`, saved: canonical.slice(0, length) });
  for (const scaleBits of [0x80000000, 1, 0x7f800000, 0x7fc12345])
    add(`save-retains-scale-bits-${scaleBits.toString(16)}`,
      settingsLocalRecordBytes(), { scaleBits });
  for (const countBytes of [
    [128], [135], [128, 0], [135, 128, 128, 128, 0],
    [135, 128, 128, 128, 16], [135, 128, 128, 128, 128],
    [128, 128, 128, 128, 240],
  ]) add(`count-varint-${Buffer.from(countBytes).toString('hex')}`,
    settingsLocalRecordBytes({ countBytes, favorites: [] }));
  for (const count of [4096, 65536])
    add(`favorites-declared-missing-${count}`, settingsLocalRecordBytes({
      favorites: ['one', 'two'], countBytes: variable(count),
    }));
  add('favorites-growth-4096', settingsLocalRecordBytes({
    favorites: Array.from({ length: 4096 }, (_, index) => `favorite-${index}`),
  }));
  for (const length of [10, 11, 15, 16, 63, 64, 65, 255, 256, 257, 4096])
    add(`favorite-length-${length}`, settingsLocalRecordBytes({
      favorites: ['a'.repeat(length), 'b'.repeat(length), 'a'.repeat(length)],
    }));
  for (let character = 0; character <= 255; ++character)
    cases.push({
      name: `base64-insert-character-${character}`,
      saved: `${canonical.slice(0, 8)}${String.fromCharCode(character)}${canonical.slice(8)}`,
    });
  for (let exponent = 0; exponent <= 255; ++exponent)
    for (const sign of [0, 0x80000000]) {
      const scaleBits = ((exponent << 23) | sign | 0x512345) >>> 0;
      add(`scale-exponent-${exponent}-sign-${sign >>> 31}`,
        settingsLocalRecordBytes({ scaleBits }));
    }
  return cases;
}

export const settingsLocalRecordIdentity = { BUILD, ORIGINAL_SHA, JS_SHA };

export const settingsLocalRecordSources = [
  'client/ui/settings_local_record.cpp',
  'client/net/packet_reader.cpp',
  'client/net/packet_writer.cpp',
];

function execute(command, args, input, env = process.env) {
  const result = spawnSync(command, args, {
    cwd: root, input, encoding: 'utf8', env, maxBuffer: 32 * 1024 * 1024,
  });
  assert.equal(result.status, 0,
    `${command} ${args.join(' ')}\n${result.error ?? ''}\n${result.stderr}\n${result.stdout}`);
  return result.stdout;
}

function candidateInput(item) {
  const present = !item.unavailable && Boolean(item.saved);
  return [
    Number(present), present ? Buffer.from(item.saved).toString('hex') : '-',
    item.quality ?? -1, Number(item.scaleBits !== undefined), item.scaleBits ?? 0,
  ].join(' ');
}

function semanticSnapshot(snapshot) {
  return { ...snapshot, favoritesHex: [...snapshot.favoritesHex].sort() };
}

const same = (left, right) => JSON.stringify(left) === JSON.stringify(right);

export async function probeSettingsLocalRecord({ sdk = null } = {}) {
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-settings-local-record-'));
  const driver = 'tests/client/settings-local-record-probe-driver.cpp';
  try {
    const executable = path.join(temporary, sdk ? 'candidate.mjs' : 'candidate');
    const options = [
      '-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-fast-math', '-ffp-contract=off', '-Iclient',
      driver, ...settingsLocalRecordSources, '-o', executable,
    ];
    const compiler = sdk ?? process.env.CXX ?? 'c++';
    const env = { ...process.env };
    if (sdk) {
      env.EM_CACHE ??= path.join(root, 'build/client/emscripten-cache');
      env.EM_FROZEN_CACHE ??= '1';
      options.push('-fno-exceptions', '-fno-rtti', '-sENVIRONMENT=node',
        '-sSTACK_SIZE=1048576', '-sSTACK_OVERFLOW_CHECK=2',
        '-sINITIAL_MEMORY=16777216', '-sALLOW_MEMORY_GROWTH=1');
    }
    const compilerVersion = execute(compiler, ['--version'], undefined, env).trim();
    execute(compiler, options, undefined, env);
    const cases = settingsLocalRecordScenarios();
    const input = `${cases.map(candidateInput).join('\n')}\n`;
    const output = sdk
      ? execute(process.execPath, ['--input-type=module', '-e',
        `import Module from ${JSON.stringify(pathToFileURL(executable).href)}; await Module();`], input)
      : execute(executable, [], input);
    const candidate = output.trimEnd().split('\n').map(line => JSON.parse(line));
    assert.equal(candidate.length, cases.length);
    const observations = [];
    let transformation;
    for (const [index, item] of cases.entries()) {
      const expected = await observeSettingsLocalRecord(item);
      transformation ??= expected.transformation;
      const actual = candidate[index];
      const originalAcceptance = await observeSettingsLocalRecord({ saved: actual.encoded });
      const acceptsSavedValues = same(semanticSnapshot(originalAcceptance.initial), {
        ...semanticSnapshot(actual.after),
        scaleBits: normalizedScaleBits(actual.after.scaleBits),
      });
      const stateMatches = sdk
        ? same(actual.initial, expected.initial) && same(actual.after, expected.after)
        : same(semanticSnapshot(actual.initial), semanticSnapshot(expected.initial))
          && same(semanticSnapshot(actual.after), semanticSnapshot(expected.after));
      const encodedMatches = expected.encoded === null || actual.encoded === expected.encoded;
      const matches = stateMatches && acceptsSavedValues && (!sdk || encodedMatches);
      observations.push({
        name: item.name, input: item, expected: {
          initial: expected.initial, after: expected.after, encoded: expected.encoded,
        }, candidate: actual, originalAcceptance: originalAcceptance.initial,
        stateMatches, acceptsSavedValues, encodedMatches, matches,
      });
    }
    const mismatches = observations.filter(item => !item.matches);
    const sourcePaths = [
      driver, 'client/ui/settings_local_record.hpp', ...settingsLocalRecordSources,
      ...['phmap.h', 'phmap_fwd_decl.h', 'phmap_utils.h', 'phmap_base.h',
        'phmap_bits.h', 'phmap_config.h', 'LICENSE']
        .map(name => `client/third_party/parallel_hashmap/${name}`),
    ];
    return {
      schema: 'client.settings-local-record-candidate-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA, jsSha256: JS_SHA,
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      target: sdk ? 'emscripten-wasm32' : 'native-value-semantics',
      compilerVersion,
      candidateSources: await Promise.all(sourcePaths.map(async source => ({
        path: source, sha256: sha256(await fs.readFile(path.join(root, source))),
      }))),
      transformation, scenarios: cases.length, observations, mismatches,
      result: mismatches.length ? 'different'
        : sdk ? 'bounded-exact' : 'bounded-value-semantics',
      limitations: [
        'Original bodies and data are unchanged; only startup/save function exports are appended.',
        'Host storage capability is a declared offline fixture; codec validation does not exercise a browser.',
        'Exact iteration and saved-byte equality are claimed only for the tested Emscripten wasm32 target.',
        'The largest tested declared favorite count is 65536, the largest unique count is 4096, and the largest individual favorite is 4096 bytes; allocation exhaustion, oversized lengths and still larger count work are not equivalent-behavior claims.',
        'Favorite mutation and normalized lookup outside local-record loading are not recovered by this owner.',
        'No Ready action, gameplay entry, credential operation or cryptographic analysis is invoked.',
      ],
    };
  } finally {
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

function normalizedScaleBits(bits) {
  const exponent = (bits >>> 23) & 255;
  return exponent === 0 || exponent === 255 ? 0 : bits;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const sdkOption = process.argv.indexOf('--sdk');
  const outputOption = process.argv.indexOf('--output');
  const report = await probeSettingsLocalRecord({
    sdk: sdkOption < 0 ? null : process.argv[sdkOption + 1],
  });
  const encoded = `${JSON.stringify(report, null, 2)}\n`;
  if (outputOption < 0) process.stdout.write(encoded);
  else {
    const destination = path.resolve(process.argv[outputOption + 1]);
    await fs.mkdir(path.dirname(destination), { recursive: true });
    await fs.writeFile(destination, encoded, { flag: 'wx' });
    process.stdout.write(`${JSON.stringify({
      output: destination, sha256: sha256(encoded),
      scenarios: report.scenarios, mismatches: report.mismatches.length,
      result: report.result,
    })}\n`);
  }
}
