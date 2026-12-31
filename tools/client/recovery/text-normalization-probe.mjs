import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

import { openOriginal } from './original-runner.mjs';
import { BUILD, ORIGINAL_SHA, sha256 } from './fixture.mjs';
import { verifyProbeSdk } from './probe-sdk.mjs';

const root = fileURLToPath(new URL('../../../', import.meta.url));
const library = 'client/third_party/utf8proc/';
const sources = [
  'tests/client/text-normalization-probe-driver.cpp',
  'client/core/text_normalization.cpp',
];

function execute(command, args, input, env = process.env) {
  const result = spawnSync(command, args, {
    cwd: root, input, env, encoding: 'utf8', maxBuffer: 128 * 1024 * 1024,
  });
  assert.equal(result.status, 0, result.stderr || result.error?.message);
  assert.equal(result.stderr, '');
  return result.stdout;
}

export async function verifyUtf8procSources() {
  const manifest = JSON.parse(await fs.readFile(path.join(root, library, 'vendor.json')));
  for (const [file, digest] of Object.entries(manifest.files))
    assert.equal(sha256(await fs.readFile(path.join(root, library, file))), digest,
      `Vendored utf8proc drift: ${file}`);
  return manifest;
}

function sequenceCases() {
  const rows = [];
  const add = (name, bytes) => rows.push({ name, bytes: Buffer.from(bytes) });
  for (const text of ['', 'Cr\u00e8me-\u00c4', '\uff21\uff22\uff23', '\u00df',
    '\u212b', 'A\0B', '\u200b\u00ad\u200d', '\u2014\u2215\u2018',
    '\u1c90\u10d0', '\u32ff', '\u1f88\u0345', 'a\u0301\u0327',
    'a\u0327\u0301', '\ud83d\ude00\ufe0f', '\u1100\u1161\u11a8',
    '\uac00\u11a8', '\u1100\u0301\u1161', '\r\n\t \v\f'])
    add(`text-${rows.length}`, Buffer.from(text));
  for (let first = 0; first < 256; ++first) {
    add(`one-byte-${first}`, [first]);
    for (let second = 0; second < 256; ++second)
      add(`two-bytes-${first}-${second}`, [first, second]);
  }
  for (const bytes of [[0xed, 0xa0, 0x80], [0xed, 0xbf, 0xbf],
    [0xf4, 0x90, 0x80, 0x80], [0xf5, 0x80, 0x80, 0x80],
    [0xe2, 0x82], [0xf0, 0x90, 0x80], [0x61, 0x80, 0x62],
    [0xef, 0xbb, 0xbf], [0xe0, 0x80, 0x80], [0xf0, 0x80, 0x80, 0x80]])
    add(`edge-bytes-${bytes.join('-')}`, bytes);
  for (let leading = 0; leading < 19; ++leading)
    for (let vowel = 0; vowel < 21; ++vowel)
      for (let trailing = 0; trailing < 28; ++trailing) {
        const codepoints = [0x1100 + leading, 0x1161 + vowel];
        if (trailing) codepoints.push(0x11a7 + trailing);
        add(`hangul-${leading}-${vowel}-${trailing}`,
          Buffer.from(String.fromCodePoint(...codepoints)));
      }
  let seed = 0x52618cae;
  const random = () => (seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0);
  for (let sample = 0; sample < 2048; ++sample) {
    const points = Array.from({ length: random() % 24 }, () => {
      const value = random() % 0x110000;
      return value >= 0xd800 && value <= 0xdfff ? 0x301 : value;
    });
    add(`mixed-scalars-${sample}`, Buffer.from(String.fromCodePoint(...points)));
  }
  for (const base of [0x41, 0x61, 0x391, 0x3b1, 0x410, 0x430])
    for (let mark = 0x300; mark <= 0x36f; ++mark)
      add(`marks-${base}-${mark}`, Buffer.from(String.fromCodePoint(base, mark, 0x327)));
  return rows;
}

export async function probeTextNormalization({ sdk = null, sanitize = false,
  scalars = true } = {}) {
  assert(!(sdk && sanitize));
  const vendor = await verifyUtf8procSources();
  const original = await openOriginal({ normalize_text: 760 });
  const exports = original.instance.exports;
  const heap = new Uint8Array(exports.Nf.buffer);
  const view = new DataView(heap.buffer);
  const inputPointer = exports.Qf(256);
  const outputPointer = exports.Qf(4);
  const observe = bytes => {
    assert(bytes.length <= 256);
    heap.set(bytes, inputPointer);
    view.setUint32(outputPointer, 0, true);
    const length = exports.normalize_text(inputPointer, bytes.length, outputPointer);
    const pointer = view.getUint32(outputPointer, true);
    if (length < 0) {
      assert.equal(pointer, 0);
      return `${length}:`;
    }
    assert(pointer > 0 && pointer + length < heap.length);
    assert.equal(heap[pointer + length], 0);
    const line = `0:${Buffer.from(heap.subarray(pointer, pointer + length)).toString('hex')}`;
    exports.Pf(pointer);
    return line;
  };
  const temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-text-normalization-'));
  try {
    const executable = path.join(temporary, sdk ? 'candidate.mjs' : 'candidate');
    const object = path.join(temporary, 'utf8proc.o');
    const compiler = sdk ?? process.env.CXX ?? 'c++';
    const cCompiler = sdk ?? process.env.CC ?? 'cc';
    const env = { ...process.env };
    if (sdk) {
      env.EM_CACHE ??= path.join(root, 'build/client/emscripten-cache');
      env.EM_FROZEN_CACHE ??= '1';
    }
    const compilerVersion = execute(compiler, ['--version'], undefined, env).trim();
    const toolchain = sdk ? await verifyProbeSdk(compiler, compilerVersion, env) : null;
    const sanitizer = sanitize
      ? ['-fsanitize=address,undefined', '-fno-omit-frame-pointer'] : [];
    execute(cCompiler, ['-x', 'c', '-std=c99', '-O1', '-Wall', '-Wextra', '-Werror',
      '-DUTF8PROC_STATIC', ...sanitizer,
      // Upstream 2.2's sizing pass forms unused pointers relative to NULL.
      // Retain its source verbatim and scope this exception to the C library.
      ...(sanitize ? ['-fno-sanitize=pointer-overflow'] : []),
      '-c', `${library}utf8proc.c`, '-o', object],
    undefined, env);
    execute(compiler, ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror',
      '-DUTF8PROC_STATIC', '-fno-exceptions', '-fno-rtti',
      '-Iclient', ...sources, object, ...sanitizer,
      ...(sdk ? ['-sENVIRONMENT=node', '-sSTACK_SIZE=1048576',
        '-sSTACK_OVERFLOW_CHECK=2', '-sINITIAL_MEMORY=16777216',
        '-sALLOW_MEMORY_GROWTH=1'] : []), '-o', executable], undefined, env);
    const cases = sequenceCases();
    const input = `${scalars ? 'S 0 1114111\n' : ''}${cases.map(item =>
      `H ${item.bytes.toString('hex') || '-'}`).join('\n')}\n`;
    const output = sdk
      ? execute(process.execPath, ['--input-type=module', '-e',
        `import {writeSync} from 'node:fs'; import Module from ${
          JSON.stringify(pathToFileURL(executable).href)};
        await Module({print:text=>writeSync(1,text+'\\n')});`],
      input, env)
      : execute(executable, [], input, env);
    const lines = output.trimEnd().split('\n');
    const scalarCount = scalars ? 0x110000 - 0x800 : 0;
    assert.equal(lines.length, scalarCount + cases.length);
    const expectedDigest = createHash('sha256');
    const mismatches = [];
    let mismatchCount = 0;
    let ordinal = 0;
    const compare = (name, bytes) => {
      const expected = observe(bytes);
      expectedDigest.update(`${expected}\n`);
      const candidate = lines[ordinal++];
      if (candidate !== expected) {
        ++mismatchCount;
        if (mismatches.length < 32)
          mismatches.push({ name, inputHex: bytes.toString('hex'), expected, candidate });
      }
      return expected;
    };
    if (scalars)
      for (let point = 0; point <= 0x10ffff; ++point) {
        if (point >= 0xd800 && point <= 0xdfff) continue;
        compare(`scalar-${point}`, Buffer.from(String.fromCodePoint(point)));
      }
    const observations = [];
    for (const item of cases) {
      const expected = compare(item.name, item.bytes);
      if (observations.length < 18)
        observations.push({ name: item.name, inputHex: item.bytes.toString('hex'),
          expected, candidate: lines[ordinal - 1] });
    }
    assert.deepEqual(original.hostCalls, []);
    const originalOutputSha256 = expectedDigest.digest('hex');
    return {
      schema: 'client.text-normalization-differential/1',
      build: BUILD, originalSha256: ORIGINAL_SHA,
      target: sdk ? 'emscripten-wasm32' : sanitize ? 'native-address-undefined-sanitizers' : 'native',
      compilerVersion, toolchain, vendor,
      sanitizerPolicy: sanitize ? {
        wrapper: 'address,undefined',
        upstreamC: 'address,undefined except pointer-overflow',
        reason: 'Unmodified upstream sizing pass forms unused pointers relative to NULL.',
      } : null,
      transformation: original.transformation,
      options: ['STABLE', 'COMPAT', 'COMPOSE', 'IGNORE', 'CASEFOLD', 'LUMP', 'STRIPMARK'],
      comparisons: scalarCount + cases.length, scalarCount, sequenceCount: cases.length,
      originalOutputSha256, candidateOutputSha256: sha256(Buffer.from(output)),
      inputsSha256: sha256(Buffer.from(input)),
      driverSha256: sha256(await fs.readFile(fileURLToPath(import.meta.url))),
      candidateSources: await Promise.all([
        ...sources, 'client/core/text_normalization.hpp', `${library}utf8proc.c`,
        `${library}utf8proc.h`, `${library}utf8proc_data.c`,
      ].map(async source => ({ path: source,
        sha256: sha256(await fs.readFile(path.join(root, source))) }))),
      observations, mismatchCount, mismatches,
      result: mismatchCount ? 'mismatched' : 'differential-passed',
      limitations: [
        'Every Unicode scalar is executed, but not every possible multi-codepoint string.',
        'Allocation failure and impractically large input overflow are not fault-injected.',
        'No claim about the original library release label, page rendering or authorization.',
      ],
    };
  } finally {
    exports.Pf(outputPointer);
    exports.Pf(inputPointer);
    await fs.rm(temporary, { recursive: true, force: true });
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  let output, sdk = null, sanitize = false;
  const args = process.argv.slice(2);
  for (let index = 0; index < args.length; ++index) {
    if (args[index] === '--out') output = args[++index];
    else if (args[index] === '--sdk') sdk = args[++index];
    else if (args[index] === '--sanitize') sanitize = true;
    else assert.fail(`Unknown option ${args[index]}`);
  }
  assert(output, 'Expected --out <new-file> [--sdk <em++> | --sanitize]');
  const result = await probeTextNormalization({ sdk, sanitize });
  await fs.mkdir(path.dirname(path.resolve(output)), { recursive: true });
  await fs.writeFile(path.resolve(output), `${JSON.stringify(result, null, 2)}\n`, { flag: 'wx' });
  console.log(`Compared ${result.comparisons} normalization cases; ${result.mismatchCount} mismatches.`);
  if (result.mismatchCount) process.exitCode = 1;
}
