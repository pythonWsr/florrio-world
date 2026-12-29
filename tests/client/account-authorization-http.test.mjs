import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { mkdtemp, rm } from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import test from 'node:test';

const root = path.resolve(new URL('../..', import.meta.url).pathname);

async function startNativeHost(database) {
  const binary = path.join(root, 'build/world/native/world_host');
  const child = spawn(binary, [
    '--host', '127.0.0.1', '--port', '0', '--database', database,
    '--data', path.join(root, 'data'), '--origin', 'http://localhost',
  ], { cwd: root, stdio: ['ignore', 'pipe', 'pipe'] });
  let log = '';
  let settled = false;
  let resolveStart;
  let rejectStart;
  const started = new Promise((resolve, reject) => {
    resolveStart = resolve;
    rejectStart = reject;
  });
  const consume = chunk => {
    log = (log + chunk.toString()).slice(-1024 * 1024);
    for (const line of log.split('\n').slice(0, -1)) {
      try {
        const event = JSON.parse(line);
        if (event.event === 'listening' && Number.isInteger(event.port)) {
          if (!settled) {
            settled = true;
            resolveStart(`http://127.0.0.1:${event.port}/`);
          }
        }
      } catch {}
    }
    const lastNewline = log.lastIndexOf('\n');
    if (lastNewline >= 0) log = log.slice(lastNewline + 1);
  };
  child.stdout.on('data', consume);
  child.stderr.on('data', chunk => {
    log = (log + chunk.toString()).slice(-1024 * 1024);
  });
  child.once('error', error => {
    if (!settled) {
      settled = true;
      rejectStart(error);
    }
  });
  child.once('exit', (code, signal) => {
    if (!settled) {
      settled = true;
      rejectStart(new Error(`world_host exited ${code ?? 'null'} ${signal ?? ''}: ${log}`));
    }
  });
  const timer = setTimeout(() => {
    if (!settled) {
      settled = true;
      rejectStart(new Error(`world_host startup timeout: ${log}`));
    }
  }, 15000);
  try {
    const url = await started;
    return {
      url,
      async close() {
        clearTimeout(timer);
        if (child.exitCode !== null) return;
        child.kill('SIGTERM');
        await new Promise(resolve => child.once('exit', resolve));
      },
    };
  } catch (error) {
    clearTimeout(timer);
    child.kill('SIGTERM');
    throw error;
  }
}

test('candidate authorization contracts interoperate with the native policy and verify routes', {
  timeout: 30000,
}, async () => {
  const directory = await mkdtemp(path.join(os.tmpdir(), 'florr-account-auth-http-'));
  const database = path.join(directory, 'accounts.sqlite');
  let host;
  try {
    host = await startNativeHost(database);
    const policy = await fetch(host.url + 'world/accounts/policy', {
      cache: 'no-store',
    });
    assert.equal(policy.status, 200);
    const policyValue = await policy.json();
    assert.equal(typeof policyValue.allowGuests, 'boolean');
    assert.equal(policyValue.rift ?? false, false);

    const username = 'AuthBridge_1';
    const registration = await fetch(host.url + 'world/accounts/register', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ username, password: 'auth-bridge-password' }),
    });
    assert.equal(registration.status, 201);
    const account = await registration.json();
    assert.match(account.token, /^[0-9a-f]{64}$/);

    const verified = await fetch(host.url + 'world/accounts/verify', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ token: account.token }),
    });
    assert.equal(verified.status, 204);
    assert.equal(verified.headers.get('content-length'), '0');

    const stale = await fetch(host.url + 'world/accounts/verify', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ token: 'f'.repeat(64) }),
    });
    assert.equal(stale.status, 401);

    // HTTP authorization carries no profile payload and cannot satisfy the
    // candidate's profileReady gate.
    assert.equal(Object.hasOwn(account, 'experience'), false);
    assert.equal(Object.hasOwn(account, 'inventory'), false);
  } finally {
    await host?.close();
    await rm(directory, { recursive: true, force: true });
  }
});
