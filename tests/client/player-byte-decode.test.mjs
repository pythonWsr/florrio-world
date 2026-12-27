import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { after, before, test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { buildCandidate } from '../../tools/client/recovery/build.mjs';
import { openCandidate } from '../../tools/client/recovery/candidate-runner.mjs';
import { comparePlayerByteDecode, observePlayerByteDecode, playerByteReaderCases } from
  '../../tools/client/recovery/player-byte-decode-probe.mjs';

const root = fileURLToPath(new URL('../../', import.meta.url));
let directory, original;
const candidates = {};
before(async () => {
  directory = await fs.mkdtemp(path.join(os.tmpdir(), 'client-player-byte-decode-'));
  original = await observePlayerByteDecode();
  for (const config of ['diagnostic', 'release']) {
    candidates[config] = path.join(directory, config);
    await buildCandidate({ config, out: candidates[config] });
  }
});
after(async () => { if (directory) await fs.rm(directory, { recursive: true, force: true }); });

test('actual world decoder covers all bytes in full and sparse paths with adjacent and following-record sentinels', () => {
  assert.equal(original.result, 'observed-not-accepted');
  assert.equal(original.observations.length, 524);
  assert.equal(original.readerCases.length, 363);
  assert.equal(original.world.instrumentation.kind, 'exports-only');
  assert.equal(original.world.unchangedSections.length, 9);
  assert(original.reader.transformation.codeAndDataUnchanged);
  assert.deepEqual(original.reader.originFunction, { function: 1234, fileOffset: 947782,
    bytes: 722, sha256: 'b9451dd22216492a7c84b889d3a7394e96690cc24c2b7095900aefa5001ef3cc' });
  assert.deepEqual(original.world.readerFrame.stackPointerFunction, { function: 6870,
    fileOffset: 4887242, bytes: 4,
    sha256: '32f856496c21bbfeff773972a552ed1c9a8fbc44c7378fb1a330a907c9aa4666' });
  assert.equal(original.world.readerFrame.stackPointerExport, 'zg');
  assert.equal(original.world.readerFrame.stackPointerBodyHex, '0023000b');
  assert.equal(original.world.readerFrame.allocationBytesHex, '230041306b22032400');
  assert.equal(original.world.readerFrame.frameBytes, 48);
  assert.deepEqual(original.world.readerFrame.offsets, { data: 0, length: 4, cursor: 8, bitCursor: 12 });
  for (const family of ['full', 'sparse']) {
    const rows = original.observations.filter(row => row.name.startsWith(`${family}-byte-`));
    assert.equal(rows.length, 256);
    for (let value = 0; value < 256; ++value) {
      const row = rows[value], after = Buffer.from(row.after, 'hex');
      const sentinel = Buffer.from(row.sentinelAfter, 'hex');
      assert.equal(after[3], (value + 37) & 255, 'Preceding byte remains aligned');
      assert.equal(after[4], value);
      if (family === 'full') {
        assert.equal(after.readUInt16LE(), (value * 257) & 65535);
        assert.equal(after[2], (value * 129) & 255);
        assert.equal(after.readUInt32LE(8), (0xfedc0000 | value) >>> 0);
        assert.equal(sentinel[4], (value + 13) & 255);
      } else {
        assert.equal(after.readUInt32LE(8), (0x81234500 | value) >>> 0);
        assert.equal(sentinel[4], value ^ 255);
      }
      assert.equal(row.expectedConsumedBytes * 2, row.fieldsHex.length);
      assert(row.packetHex.length > row.fieldsHex.length + row.sentinelFieldsHex.length);
      assert.equal(row.packetReader.length, row.packetHex.length / 2);
      assert.equal(row.packetReader.cursor, row.packetReader.length - 1);
      assert.equal(row.packetReader.bitCursor, 0);
    }
  }
});

test('both compiled configurations match all field bytes and native reader state', async () => {
  for (const config of ['diagnostic', 'release']) {
    const comparison = await comparePlayerByteDecode(original, candidates[config]);
    assert.equal(comparison.candidateConfiguration, config);
    assert.equal(comparison.fieldCases, 524);
    assert.equal(comparison.readerCases, 363);
    assert.equal(comparison.bridgeCases, 1048);
    assert.equal(comparison.bridgeMode, 'explicit-observer-byte-to-f870');
    assert.deepEqual(comparison.differences, []);
    assert.equal(comparison.result, 'compared-not-accepted');
    assert(comparison.gaps.length > 0);
  }
});

test('explicit observer bridges independently decoded bytes into ready and unready f870 commands', () => {
  assert.equal(original.renderBridge.mode, 'explicit-observer-byte-to-f870');
  assert.equal(original.renderBridge.cases, 1048);
  assert(original.renderBridge.contract.includes('not the natural f2242 frame route'));
  assert(original.world.originFunctions.some(row => row.function === 870));
  for (const row of original.observations) {
    assert.equal(row.renderBridge.length, 2);
    for (const [index, rendered] of row.renderBridge.entries()) {
      assert.equal(rendered.input.value, Buffer.from(row.after, 'hex')[4]);
      assert.equal(rendered.input.position.ready, index === 0);
      assert.equal(rendered.trap, false);
      assert(rendered.commandBytes > 0);
      assert.equal(rendered.commandBytes * 2, rendered.commandsHex.length);
    }
  }
});

test('absence retains the previous byte and original pooled-pointer intake resets it', () => {
  for (const name of ['absent-field-7-retains', 'empty-field-list-retains']) {
    const row = original.observations.find(entry => entry.name === name);
    assert.equal(Buffer.from(row.after, 'hex')[4], Buffer.from(row.before, 'hex')[4]);
  }
  const pooled = original.observations.find(row => row.operation === 'reset');
  assert.equal(pooled.before, 'a5a5a5a5a5a5a5a5a5a5a5a5');
  assert.equal(pooled.after, '0100000000a5a5a500000000');
  assert(original.gaps.some(gap => gap.includes('does not execute original entity deletion')));
});

test('native reader records u32 wrapping, alignment, truncation, fifth-byte truncation and trap cursor', () => {
  assert.equal(playerByteReaderCases().length, 363);
  const result = name => original.readerCases.find(row => row.input.name === name).output;
  assert.deepEqual(result('cursor-u32-wrap'), { value: 42, trapped: false, cursor: 0, bitCursor: 0 });
  assert.deepEqual(result('aligned-cursor-wrap'), { value: 42, trapped: false, cursor: 1, bitCursor: 0 });
  assert.deepEqual(result('data-wrap'), { value: 0, trapped: false, cursor: 2, bitCursor: 0 });
  assert.deepEqual(result('data-oob'), { value: null, trapped: true, cursor: 2, bitCursor: 0 });
  assert.deepEqual(result('raw-ffffffff7f/bits-0/length-5'),
    { value: 0xffffffff, trapped: false, cursor: 5, bitCursor: 0 });
  assert.deepEqual(result('raw-808080808001/bits-0/length-6'),
    { value: 0, trapped: false, cursor: 5, bitCursor: 0 });
  assert.deepEqual(result('u32-4294967295/bits-0/length-2'),
    { value: 16383, trapped: false, cursor: 2, bitCursor: 0 });
});

test('unimplemented sparse fields return an explicit candidate-only boundary without consuming their payload', async () => {
  for (const config of ['diagnostic', 'release']) {
    const candidate = await openCandidate(candidates[config]);
    const { exports: e } = candidate, reader = e.Qf(16), component = e.Qf(408), input = e.Qf(3);
    const heap = new Uint8Array(e.Nf.buffer), view = new DataView(heap.buffer);
    heap.fill(0xa5, component, component + 408);
    heap.set([8, 173, 1], input); // (field 9 - field 0) xor 1
    view.setUint32(reader, input, true); view.setUint32(reader + 4, 3, true);
    view.setUint32(reader + 8, 0, true); view.setUint32(reader + 12, 0, true);
    assert.equal(e.player_byte_decode_sparse(reader, component), 9);
    assert.equal(view.getUint32(reader + 8, true), 1);
    assert.equal(heap[component + 16], 0xa5);
  }
});

test('changed payloads or reader states cannot pass byte comparisons and tampered source identity rejects', async () => {
  const source = original.observations.find(row => row.name === 'sparse-byte-9');
  const fields = Buffer.from(source.fieldsHex, 'hex');
  fields[3] = 10;
  const changed = { ...original, observations: [{ ...source, fieldsHex: fields.toString('hex') }] };
  for (const config of ['diagnostic', 'release']) {
    const comparison = await comparePlayerByteDecode(changed, candidates[config]);
    assert.equal(comparison.exact, false);
    assert.equal(comparison.differences[0].name, source.name);
    assert(comparison.differences.some(row => row.field === 'commandsHex'));
  }
  const readerSource = original.readerCases.find(row => row.input.name === 'u32-1/bits-0/length-0');
  const changedReader = { ...original, readerCases: [{ input: { ...readerSource.input,
    length: 1 }, output: readerSource.output }] };
  assert.equal((await comparePlayerByteDecode(changedReader, candidates.release)).exact, false);
  const changedIdentity = structuredClone(original);
  changedIdentity.reader.originFunction.sha256 = '0'.repeat(64);
  await assert.rejects(comparePlayerByteDecode(changedIdentity, candidates.release), /b9451dd/);
  await assert.rejects(comparePlayerByteDecode({ ...original, observations: [] }, candidates.release), /Empty evidence/);
});

test('three original processes emit identical bytes and the CLI rejects overwrite or unknown options', async () => {
  const reports = [];
  for (let index = 0; index < 3; ++index) {
    const out = path.join(directory, `original-${index}`);
    const child = spawnSync(process.execPath,
      ['tools/client/recovery/player-byte-decode-probe.mjs', '--out', out],
      { cwd: root, encoding: 'utf8', timeout: 60000 });
    assert.equal(child.status, 0, child.stderr);
    reports.push(await fs.readFile(path.join(out, 'original.json'), 'utf8'));
  }
  assert.equal(reports[0], reports[1]);
  assert.equal(reports[0], reports[2]);
  const overwrite = spawnSync(process.execPath,
    ['tools/client/recovery/player-byte-decode-probe.mjs', '--out', path.join(directory, 'original-0')],
    { cwd: root, encoding: 'utf8' });
  assert.notEqual(overwrite.status, 0);
  assert.equal(await fs.readFile(path.join(directory, 'original-0/original.json'), 'utf8'), reports[0]);
  const unknown = spawnSync(process.execPath,
    ['tools/client/recovery/player-byte-decode-probe.mjs', '--accept-p2', 'true'],
    { cwd: root, encoding: 'utf8' });
  assert.notEqual(unknown.status, 0);
});
