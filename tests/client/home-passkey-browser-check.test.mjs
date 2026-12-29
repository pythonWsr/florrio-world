import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { DatabaseSync } from 'node:sqlite';
import test from 'node:test';

import {
  clickHomeLabel, publicHomeSessions, publicHomeSnapshot, summarizePasskeyStore,
} from '../../tools/client/recovery/home-passkey-browser-check.mjs';

test('Passkey browser reports admit only public numeric and boolean diagnostics', () => {
  const credential = 'private-fixture-never-report';
  const snapshot = publicHomeSnapshot({
    titleStage: 6, passkeyInFlight: true, passkeyChallengeBytes: 32,
    accountToken: credential, connectionToken: credential, privateKey: credential,
    disconnectReason: credential,
    network: { receiveStatus: 0, authorization: { phase: 6,
      bearerVerified: false, token: credential } },
  });
  assert.deepEqual(snapshot, {
    titleStage: 6, passkeyInFlight: true, passkeyChallengeBytes: 32,
    network: { authorization: { phase: 6, bearerVerified: false }, receiveStatus: 0 },
  });
  assert.equal(publicHomeSnapshot(null), null);
  assert.deepEqual(publicHomeSessions([
    { id: 1, kind: 'latency', session: {} },
    { id: 2, kind: 'game', session: { group: 3, playing: false, acceptedRequests: 2,
      lastUnsupportedPayload: credential, identity: credential, accountToken: credential } },
  ]), [{ id: 2, session: { group: 3, acceptedRequests: 2, playing: false } }]);
  assert(!JSON.stringify(snapshot).includes(credential));
});

test('Passkey fixture store report contains aggregates without account or credential material', async t => {
  const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-passkey-report-test-'));
  t.after(() => fs.rm(directory, { recursive: true, force: true }));
  const database = path.join(directory, 'store.sqlite');
  const store = new DatabaseSync(database);
  try {
    store.exec(`
      CREATE TABLE profiles(account TEXT, name TEXT, experience INTEGER, version INTEGER);
      CREATE TABLE passkeys(credential_id TEXT, account TEXT, public_key TEXT,
        algorithm INTEGER, sign_count INTEGER);
      CREATE TABLE inventory(account TEXT, count INTEGER);
      INSERT INTO profiles VALUES('secret-account','Passkey_Home',1234,7);
      INSERT INTO profiles VALUES('other-account','',999999,20);
      INSERT INTO passkeys VALUES('secret-id','secret-account','secret-key',-7,2);
      INSERT INTO inventory VALUES('secret-account',4);
      INSERT INTO inventory VALUES('other-account',100);
    `);
  } finally {
    store.close();
  }
  const summary = summarizePasskeyStore(database);
  assert.deepEqual(summary, {
    profile: { profiles: 2, fixtureNames: 1, experience: 1234, version: 7 },
    passkeys: { count: 1, minimumCounter: 2, maximumCounter: 2, es256: 1 },
    inventory: { rows: 1, total: 4 },
  });
  assert(!JSON.stringify(summary).includes('secret'));
});

test('homepage Passkey checker refuses Ready before performing any browser action', async () => {
  let called = false;
  const page = { evaluate() { called = true; throw new Error('No browser access expected'); } };
  await assert.rejects(clickHomeLabel(page, 'Ready'), /must never enter gameplay/);
  assert.equal(called, false);
});
