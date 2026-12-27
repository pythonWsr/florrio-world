import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { after, before, test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { comparePlayerRender, playerRenderCases, probePlayerRender } from '../../tools/client/recovery/player-render-probe.mjs';

const root = fileURLToPath(new URL('../../', import.meta.url));
let directory, original;
const candidates = {};
before(async () => {
  directory = await fs.mkdtemp(path.join(os.tmpdir(), 'client-player-render-'));
  original = await probePlayerRender();
  for (const config of ['diagnostic', 'release']) {
    candidates[config] = path.join(directory, config);
    await buildCandidate({ config, out: candidates[config] });
  }
});
after(async () => { if (directory) await fs.rm(directory, { recursive: true, force: true }); });

function decode(hex) {
  const bytes = Buffer.from(hex, 'hex'), result = [];
  for (let offset = 0; offset < bytes.length;) {
    const opcode = bytes[offset++], context = bytes.readUInt32LE(offset);
    offset += 4;
    const command = { opcode, context };
    if (opcode === 31) {
      command.floatBits = Array.from({ length: 5 }, (_, index) => bytes.readUInt32LE(offset + index * 4));
      command.floats = Array.from({ length: 5 }, (_, index) => bytes.readFloatLE(offset + index * 4));
      offset += 20;
      command.counterclockwise = bytes[offset++];
    } else if (opcode === 6) {
      command.matrix = Array.from({ length: 6 }, (_, index) => bytes.readUInt32LE(offset + index * 4));
      offset += 24;
    } else if (opcode === 21) {
      command.rgb = [...bytes.subarray(offset, offset + 3)];
      offset += 3;
    } else assert([8, 14].includes(opcode), `Unexpected opcode ${opcode}`);
    assert(offset <= bytes.length, 'Incomplete native command');
    result.push(command);
  }
  return result;
}

const floatBits = value => { const b = Buffer.alloc(4); b.writeFloatLE(value); return b.readUInt32LE(); };

test('actual f870 covers every u8 and ready/unready scale/matrix cross-product', () => {
  assert.equal(original.result, 'observed-not-accepted');
  assert.equal(original.observations.length, 3182);
  assert.equal(original.originFunctions.length, 11);
  assert.equal(original.transformation.preservedSections.length, 9);
  assert(original.transformation.codeAndDataUnchanged);
  assert.deepEqual(original.hostCalls, []);
  assert(original.gaps.length > 0);
  const domain = original.observations.filter(row => row.name.startsWith('u8-'));
  assert.equal(domain.length, 3072);
  assert.equal(new Set(domain.map(row => row.input.value)).size, 256);
  for (const row of domain) {
    assert.equal(row.trap, false);
    const commands = decode(row.commandsHex);
    const arcs = commands.filter(command => command.opcode === 31);
    assert.equal(arcs.length, 2);
    assert(commands.every(command => command.context === row.input.context.id));
    for (const arc of arcs) {
      const byte = row.input.value & 255;
      const start = byte === 9 ? 0x3fc90fdb : byte === 10 ? 0xbfc90fdb : 0;
      const end = byte === 9 ? 0x4096cbe4 : byte === 10 ? 0x3fc90fdb : 0x40c90fdb;
      assert.equal(arc.floatBits[3], start);
      assert.equal(arc.floatBits[4], end);
      assert.equal(arc.counterclockwise, 0);
    }
    const scale = Buffer.from(row.input.scale, 'hex').readFloatLE();
    assert.equal(arcs[0].floatBits[2], floatBits(3.5999999999999996 / scale));
    assert.equal(arcs[1].floatBits[2], floatBits(3 / scale));
    assert.equal(row.state.ready, 1);
    if (row.input.context.compose) {
      assert.deepEqual(commands.map(command => command.opcode), [14, 6, 31, 21, 8, 14, 31, 21, 8]);
    } else {
      assert.deepEqual(commands.map(command => command.opcode), [14, 31, 21, 8, 14, 31, 21, 8]);
      assert.deepEqual(commands[2].rgb, [0, 0, 0]);
      assert.deepEqual(commands[6].rgb, row.input.rgb);
    }
  }
});

test('both independently compiled configurations match all original command bytes and touched state', async () => {
  for (const config of ['diagnostic', 'release']) {
    const comparison = await comparePlayerRender({ candidateDirectory: candidates[config], original });
    assert.equal(comparison.configuration, config);
    assert.equal(comparison.compared, 3182);
    assert.deepEqual(comparison.mismatches, []);
    assert.equal(comparison.result, 'compared-not-accepted');
    assert(comparison.gaps.length > 0);
  }
});

test('original failure cases trap after the expected native-command prefix', () => {
  const failures = original.observations.filter(row => row.input.failure);
  assert.equal(failures.length, 12);
  const expected = { descriptor: 0, holder: 0, context: 0, scale: 5, transform: 5, rgb: 75 };
  for (const row of failures) {
    assert.equal(row.trap, true, row.name);
    assert.equal(row.commandBytes, expected[row.input.failure.split('-')[0]], row.name);
    assert.equal(row.commandsHex.length, row.commandBytes * 2);
    assert.equal(createHash('sha256').update(Buffer.from(row.commandsHex, 'hex')).digest('hex'),
      row.commandSha256);
  }
});

test('repeated calls preserve appended commands and clear the native matrix dirty flag once', () => {
  const repeated = original.observations.filter(row => row.name.startsWith('repeated-'));
  assert.equal(repeated.length, 3);
  for (const row of repeated) {
    const commands = decode(row.commandsHex);
    assert.equal(commands.filter(command => command.opcode === 31).length, row.input.repeat * 2);
    assert.equal(commands.filter(command => command.opcode === 6).length, Number(row.input.context.dirty));
    assert.equal(row.commandBytes, row.input.repeat * 88 + Number(row.input.context.dirty) * 29);
    assert.equal(row.state.matrixDirty, 0);
  }
});

test('byte, scale, RGB and transform mutations cannot pass the original-byte comparison', async () => {
  const source = original.observations.find(row =>
    row.name === 'u8-9/ready-true/scale-1/composed-false');
  const changed = [
    { ...source.input, value: 11 },
    { ...source.input, scale: '0100803f' },
    { ...source.input, rgb: [...source.input.rgb].reverse() },
    { ...source.input, position: { ...source.input.position,
      world: ['0000000000003440', ...source.input.position.world.slice(1)] } },
  ];
  for (const input of changed) {
    const expected = { ...original, observations: [{ ...source, input }] };
    for (const config of ['diagnostic', 'release']) {
      const comparison = await comparePlayerRender({ candidateDirectory: candidates[config], original: expected });
      assert.equal(comparison.result, 'different');
      assert(comparison.mismatches.some(item => item.field === 'commandsHex'));
    }
  }
});

test('raw numeric inputs and unknown failure modes reject rather than default', async () => {
  const [row] = playerRenderCases();
  await assert.rejects(probePlayerRender({ cases: [{ ...row, scale: 'NaN' }] }), /Malformed raw numeric/);
  await assert.rejects(probePlayerRender({ cases: [{ ...row, failure: 'skip-render' }] }), /Unknown failure/);
  await assert.rejects(probePlayerRender({ cases: [{ ...row, rgb: [0, 1, 256] }] }), /Invalid RGB/);
  await assert.rejects(probePlayerRender({ cases: [] }), /No render cases/);
});

test('three original processes are byte-stable and reports fail closed on overwrite or unknown options', async () => {
  const results = [];
  for (let index = 0; index < 3; ++index) {
    const out = path.join(directory, `original-${index}`);
    const child = spawnSync(process.execPath,
      ['tools/client/recovery/player-render-probe.mjs', '--out', out],
      { cwd: root, encoding: 'utf8', timeout: 60000 });
    assert.equal(child.status, 0, child.stderr);
    results.push(await fs.readFile(path.join(out, 'original.json'), 'utf8'));
  }
  assert.equal(results[0], results[1]);
  assert.equal(results[0], results[2]);
  const overwrite = spawnSync(process.execPath,
    ['tools/client/recovery/player-render-probe.mjs', '--out', path.join(directory, 'original-0')],
    { cwd: root, encoding: 'utf8' });
  assert.notEqual(overwrite.status, 0);
  assert.equal(await fs.readFile(path.join(directory, 'original-0/original.json'), 'utf8'), results[0]);
  const unknown = spawnSync(process.execPath,
    ['tools/client/recovery/player-render-probe.mjs', '--accept-p2', 'true'],
    { cwd: root, encoding: 'utf8' });
  assert.notEqual(unknown.status, 0);
});
