import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { test } from 'node:test';

test('typed Passkey lifecycle and bounded command writers preserve recovered behavior', async () => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-passkey-core-'));
  const binary = path.join(directory, 'passkey-core');
  try {
    execFileSync('c++', ['-std=c++20', '-O2', '-Wall', '-Wextra', '-Werror',
      '-Iclient', 'tests/client/passkey-authorization-core.test.cpp',
      'client/core/passkey_authorization.cpp', 'client/net/passkey_request.cpp',
      'client/net/identity_operation.cpp', 'client/net/packet_reader.cpp',
      'client/net/packet_writer.cpp', '-o', binary]);
    const output = execFileSync(binary, { encoding: 'utf8' });
    assert.match(output, /^passkey-core-checks=\d+\n$/);
    assert(Number(output.match(/\d+/)[0]) > 600);
  } finally {
    await fs.rm(directory, { recursive: true, force: true });
  }
});
