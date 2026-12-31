import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { after, before, test } from 'node:test';

const root = path.resolve(import.meta.dirname, '../..');
const sources = [
  'tests/client/home-browser-wire-fixture.cpp',
  'client/net/settings_profile.cpp',
  'client/net/packet_reader.cpp',
  'client/net/packet_writer.cpp',
];
let temporary;
let binary;

before(async () => {
  temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-home-wire-independent-'));
  binary = path.join(temporary, 'fixture');
  const flags = ['-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror', '-Iclient'];
  const compiled = spawnSync('c++', [...flags, ...sources, '-o', binary],
    { cwd: root, encoding: 'utf8' });
  assert.equal(compiled.status, 0, compiled.stdout + compiled.stderr);
  const dependencies = spawnSync('c++', [...flags, '-MM', ...sources],
    { cwd: root, encoding: 'utf8' });
  assert.equal(dependencies.status, 0, dependencies.stderr);
  assert.doesNotMatch(dependencies.stdout, /(?:^|\s)(?:\S*\/)?server\//);
});

after(async () => {
  if (temporary) await fs.rm(temporary, { recursive: true, force: true });
});

function execute(commands) {
  const result = spawnSync(binary, [], {
    input: `${commands.join('\n')}\n`, encoding: 'utf8',
  });
  assert.equal(result.status, 0, result.stderr);
  return result.stdout.trim().split('\n');
}

test('client-only browser wire fixture preserves retained operation bytes', () => {
  const commands = [
    'reset', 'notice 7 1', 'empty 7 1 0',
    ...[0, 2, 4, 6, 255].flatMap(flags =>
      [`snapshot 7 2 1 ${flags}`, `unknown 8 3 2 ${flags}`]),
    ...[0, 1, 2, 255].flatMap(flags => [0, 1].flatMap(cached => [
      `profile 7 1 ${flags} 0 ${cached}`,
      `profile 8 2 ${flags} 9223372036854775807 ${cached} Fixture_Name`,
      `profile 7 3 ${flags} -9223372036854775808 ${cached} Fixture_Name`,
    ])),
    ...[0, 1].flatMap(equip => [0, 1].flatMap(shake =>
      [`settings 7 3 ${equip} ${shake}`, `update 8 4 ${equip} ${shake}`])),
    'command 7 1 6004007f80ff', 'command 8 2 52',
    'invalid 8 3 -', 'invalid 8 4 0b00',
  ];
  const output = execute(commands);
  assert.equal(output.length, 49);
  assert.equal(output.every(line => !JSON.parse(line).error), true);
  // Retained from the previous fixture executable before removing server headers.
  const digest = createHash('sha256').update(output.join('\n')).digest('hex');
  assert.equal(digest, '3764847aac607467ebdfa4c2247b709b59b2b326f1b1f8c3118f81237b2b9163');
  assert.equal(output[1], '{"frame":"450306e849a21b9cfb99b5f29a59cf"}');
});

test('wire fixture rejects oversized payloads without writing past its bound', () => {
  const [output] = execute([`command 7 1 ${'00'.repeat(8193)}`]);
  assert.deepEqual(JSON.parse(output), { error: 'fixture failure' });
});
