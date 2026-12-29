import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { mkdtemp, readFile, rm } from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { test } from 'node:test';
import {
  openHomeNicknamePromptOriginal,
} from '../../tools/client/recovery/home-nickname-prompt-probe.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '../..');

function run(command, args, options = {}) {
  const result = spawnSync(command, args, {
    cwd: root, encoding: 'utf8', maxBuffer: 8 * 1024 * 1024,
    env: {
      ...process.env,
      EM_CACHE: process.env.EM_CACHE ?? path.join(root, 'build/client/emscripten-cache'),
    },
    ...options,
  });
  if (result.error) throw result.error;
  assert.equal(result.status, 0, `${command}: ${result.stderr}\n${result.stdout}`);
  return result.stdout;
}

function validationCases() {
  const cases = new Set([
    '', 'ab', 'abc', 'AbC_123', 'a--bc', 'a_-bc', 'a__bc', 'a-_bc',
    'ab_c', '_abc', 'abc-', 'a_b_c', '1234567890123', '12345678901234',
    'xtrader', 'TRADERX', 'a b', 'abc!', 'a_b', '_ab', '___', 'abc\u00e9',
    'abc\u0000', 'Sh_it', 'xxShitxx', 'fuuck', 'cass', 'class',
  ]);
  const seeds = [
    'trader', 'gambler', 'oracle', 'asshole', 'bitch', 'cock', 'cumming',
    'cunt', 'dick', 'dumbass', 'fag', 'fuck', 'gay', 'hentai', 'hitler',
    'hornex', 'kys', 'n1ga', 'niglet', 'negro', 'nipple', 'penis',
    'pussy', 'rapist', 'retard', 'rimjob', 'sex', 'shit', 'slut', 'stfu',
    'tits', 'vagina', 'vibrator', 'whore', 'zorr',
  ];
  for (const seed of seeds) {
    cases.add(seed);
    cases.add(seed.toUpperCase());
    cases.add(`x${seed}x`);
    cases.add(`_${seed}_`);
    cases.add(`${seed[0]}_${seed.slice(1)}`);
  }
  const alphabet = 'aAZz09_- !\t';
  let state = 0x1234abcd;
  for (let index = 0; index < 128; ++index) {
    state = (Math.imul(state, 1664525) + 1013904223) >>> 0;
    const length = state % 16;
    let value = '';
    for (let at = 0; at < length; ++at) {
      state = (Math.imul(state, 1664525) + 1013904223) >>> 0;
      value += alphabet[state % alphabet.length];
    }
    cases.add(value);
  }
  return [...cases];
}

test('SDK and native regex preserve the original nickname acceptance gate',
  async () => {
    const original = await openHomeNicknamePromptOriginal();
    const observations = validationCases().map(nickname => original.draw({ nickname }));
    const expected = observations.map(observation => {
      const rectangles = observation.drawCommands
        .filter(command => command.kind === 'rounded_rect');
      assert.equal(rectangles.length, 2);
      const color = rectangles[1].color;
      assert(color.join(',') === '90,159,219' || color.join(',') === '119,119,119');
      return color[0] === 90;
    });
    // The original native-input poll can adopt/truncate the DOM value first.
    const input = observations.map(observation =>
      Buffer.from(observation.input).toString('hex')).join('\n') + '\n';
    const filterBytes = Buffer.from(original.bannedWords.bytesHex, 'hex');
    assert.equal(filterBytes.length, 290);
    assert.equal(createHash('sha256').update(filterBytes).digest('hex'),
      '198fcaa8a10c805c86328b4df8e8f228d9af187259f2a5caa50fba886aa0944c');

    const directory = await mkdtemp(path.join(os.tmpdir(), 'florr-nickname-validation-'));
    const flags = ['-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-fno-exceptions', '-fno-rtti', '-fno-fast-math', '-ffp-contract=off',
      '-Iclient', 'tests/client/nickname-validation-driver.cpp',
      'client/core/nickname_validation.cpp'];
    try {
      const lock = JSON.parse(await readFile(path.join(root, 'client/toolchain-lock.json'), 'utf8'));
      assert(run('em++', ['--version']).split('\n')[0].includes(lock.emccVersion));
      const native = path.join(directory, 'native');
      const wasm = path.join(directory, 'candidate.cjs');
      run('c++', [...flags, '-o', native]);
      run('em++', [...flags, '-sENVIRONMENT=node', '-sMODULARIZE=0',
        '-sWASM_ASYNC_COMPILATION=0', '-sEXIT_RUNTIME=1', '-sFILESYSTEM=1',
        '-sSTACK_SIZE=1048576', '-o', wasm]);
      for (const [command, prefix] of [[native, []], [process.execPath, [wasm]]]) {
        const filter = run(command, [...prefix, 'filter']).trim();
        assert.equal(filter, original.bannedWords.bytesHex);
        const actual = run(command, prefix, { input }).trim().split('\n')
          .map(line => Number(line) === 0);
        assert.deepEqual(actual, expected);
      }
      assert(original.transformation.originalFunctionBodiesUnchanged);
      assert(observations.length >= 300);
    } finally {
      await rm(directory, { recursive: true, force: true });
    }
  });
