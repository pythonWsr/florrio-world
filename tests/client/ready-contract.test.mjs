import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { after, before, test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { observeReadyContract } from '../../tools/client/recovery/ready-contract-probe.mjs';

const root = fileURLToPath(new URL('../../', import.meta.url));
let original, directory;
before(async () => {
  original = await observeReadyContract();
  directory = await fs.mkdtemp(path.join(os.tmpdir(), 'client-ready-contract-'));
});
after(async () => { if (directory) await fs.rm(directory, { recursive: true, force: true }); });
const result = (operation, inputHex) => original.observations.find(
  row => row.operation === operation && row.inputHex === inputHex);

test('ready input observations bind unchanged original parser bodies', () => {
  assert.equal(original.result, 'observed-not-accepted');
  assert.equal(original.observations.length, 12);
  assert(original.transformation.codeAndDataUnchanged);
  assert.deepEqual(original.originFunctions.map(row => [row.function, row.sha256]), [
    [1281, '2b71a368bf6d8dc3975ea15959fa1508f22a915a443bea89aebe8d2c6707291a'],
    [2418, '8886b98de37156fa5b143a0e1f514146f2a2877f96c7dd12a8e8e279231b4bd1'],
    [2545, '092f7df43e76554923b9d33c6ae0955afd3e89515e6e9d981a1e7106791adb28'],
  ]);
  assert(original.gaps.some(gap => gap.includes('not natural browser initialization')));
});

test('original command 90 consumes minimal input and naturally initializes settings', () => {
  for (const inputHex of ['5a00', '5a020101']) {
    const row = result('dispatch', inputHex);
    assert.equal(row.failure, null);
    assert.equal(row.reader.cursor, inputHex.length / 2);
    assert.equal(row.reader.bitCursor, 0);
    assert.deepEqual(row.flags, { accountData: 0, profileReady: 0, settingsInitialized: 1 });
    assert(row.hostCalls.every(call => call.name === 'a.Ka'));
  }
  assert.equal(result('settings', '0101').settingsPrefix, '01000000000000000000000000000000');
  assert.equal(result('settings', '').settingsPrefix, '00000000000000000000000000000000');
});

test('profile parser requires version twelve and a terminated name before setting its data flag', () => {
  for (const inputHex of ['0c00', '0c4100']) {
    const row = result('profile', inputHex);
    assert.equal(row.failure, null);
    assert.equal(row.reader.cursor, inputHex.length / 2);
    assert.equal(row.flags.accountData, 1);
    assert.equal(row.flags.profileReady, 0);
    assert(row.hostCalls.every(call => call.name === 'a.Ka'));
  }
  for (const inputHex of ['', '0c', '0b00']) assert.equal(result('profile', inputHex).flags.accountData, 0);
});

test('profile dispatch stops at real storage import instead of replacing browser initialization', () => {
  const row = result('dispatch', '48020c00');
  assert.deepEqual(row.failure, { name: 'Error', message: 'Undeclared import a.a' });
  assert.equal(row.hostCalls[0].name, 'a.a');
  assert.equal(row.hostCalls[0].args[0], 4632807);
  assert.deepEqual(row.flags, { accountData: 0, profileReady: 0, settingsInitialized: 0 });
});

test('original processes are byte-stable and CLI report overwrite or extra options reject', async () => {
  const reports = [];
  for (let index = 0; index < 3; ++index) {
    const out = path.join(directory, `original-${index}`);
    const child = spawnSync(process.execPath,
      ['tools/client/recovery/ready-contract-probe.mjs', '--out', out],
      { cwd: root, encoding: 'utf8', timeout: 60000 });
    assert.equal(child.status, 0, child.stderr);
    reports.push(await fs.readFile(path.join(out, 'original.json'), 'utf8'));
  }
  assert.equal(reports[0], reports[1]);
  assert.equal(reports[0], reports[2]);
  const overwrite = spawnSync(process.execPath,
    ['tools/client/recovery/ready-contract-probe.mjs', '--out', path.join(directory, 'original-0')],
    { cwd: root, encoding: 'utf8' });
  assert.notEqual(overwrite.status, 0);
  assert.equal(await fs.readFile(path.join(directory, 'original-0/original.json'), 'utf8'), reports[0]);
  const unknown = spawnSync(process.execPath,
    ['tools/client/recovery/ready-contract-probe.mjs', '--out', path.join(directory, 'unknown'), '--ready', 'true'],
    { cwd: root, encoding: 'utf8' });
  assert.notEqual(unknown.status, 0);
});
