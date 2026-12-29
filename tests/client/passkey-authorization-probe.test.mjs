import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { test } from 'node:test';

import {
  passkeyWireCases, passkeyWireInputLine, probePasskeyAuthorization,
} from '../../tools/client/recovery/passkey-authorization-probe.mjs';

test('typed command writers match every unchanged-original Passkey callback packet', async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-passkey-diff-'));
  const binary = path.join(directory, 'passkey-core');
  try {
    execFileSync('c++', ['-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-Iclient', 'tests/client/passkey-authorization-core.test.cpp',
      'client/core/passkey_authorization.cpp', 'client/net/passkey_request.cpp',
      'client/net/identity_operation.cpp', 'client/net/packet_reader.cpp',
      'client/net/packet_writer.cpp', '-o', binary]);
    const original = await probePasskeyAuthorization();
    const fixtures = passkeyWireCases();
    const input = `${fixtures.map(passkeyWireInputLine).join('\n')}\n`;
    const output = execFileSync(binary, ['--observe-wire'], {
      input, encoding: 'utf8', maxBuffer: 2 ** 22,
    }).trimEnd().split('\n');
    assert.equal(output.length, fixtures.length);
    assert.equal(original.wireCaseCount, fixtures.length);
    original.wire.forEach((observed, index) => {
      assert.equal(output[index], observed.packetHex, observed.name);
    });
    assert.equal(original.lifecycleCaseCount, 30);
    assert.equal(original.registryCaseCount, 16);
    assert.equal(original.serverCaseCount, 9);
    assert.equal(original.transformation.codeAndDataUnchanged, true);
  } finally {
    await fs.rm(directory, { recursive: true, force: true });
  }
});
