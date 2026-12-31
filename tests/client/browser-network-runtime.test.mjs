import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import test from 'node:test';
import { pathToFileURL } from 'node:url';

import { buildCandidate } from '../../tools/client/recovery/build.mjs';

const build = '52618caec8c835bda88ce34c17aa6214ef3f7f84';
const accountToken = 'a'.repeat(64);
const connectionPhase = { inactive: 0, connecting: 1, open: 2 };
const receiveStatus = { malformed: 2, disconnected: 4 };

for (const configuration of ['diagnostic', 'release']) {
  await test(`${configuration} typed session and authorization keep profile readiness server-owned`, async () => {
    let directory = process.env[`CLIENT_BROWSER_${configuration.toUpperCase()}_DIRECTORY`];
    let temporary;
    if (!directory) {
      temporary = await fs.mkdtemp(path.join(os.tmpdir(), 'florr-browser-network-'));
      directory = path.join(temporary, configuration);
      await buildCandidate({ config: configuration, runtime: 'browser', out: directory });
    }
    try {
      const createRuntime = (await import(
        pathToFileURL(path.join(directory, 'client.mjs')).href)).default;
      const runtime = await createRuntime({
        wasmBinary: await fs.readFile(path.join(directory, 'client.wasm')),
      });
      const authorization = new runtime.HomeAuthorization();
      const first = runtime.createHomeApplication(() => {});
      const second = runtime.createHomeApplication(() => {});
      try {
        for (const policy of [null, undefined, [], {}, true, 'policy',
          { allowGuests: 1 }, { allowGuests: 'true' },
          { allowGuests: true, rift: null },
          { allowGuests: true, rift: 1 }]) {
          const invalid = authorization.begin('', 0);
          assert.equal(authorization.policyResponse(invalid, 200, policy), true);
          const rejected = authorization.snapshot();
          assert.equal(rejected.action, 0);
          assert.equal(rejected.error, 3);
          assert.equal(rejected.canStartSession, false);
          assert.equal(rejected.bearerVerified, false);
          assert.equal(authorization.credential(), '');
        }
        const rift = authorization.begin('', 0);
        assert.equal(authorization.policyResponse(rift, 200,
          { allowGuests: false, rift: true }), true);
        assert.equal(authorization.snapshot().sessionStorage, true);
        assert.equal(authorization.snapshot().canStartSession, false);

        const anonymous = authorization.begin('', 0);
        assert.equal(authorization.snapshot().canStartSession, false);
        assert.equal(authorization.policyResponse(anonymous, 200,
          { allowGuests: true }), true);
        assert.equal(authorization.snapshot().sessionStorage, false);
        assert.equal(authorization.storageResponse(anonymous, true, ''), true);
        assert.equal(authorization.snapshot().canStartSession, true);
        assert.equal(authorization.snapshot().bearerVerified, false);
        assert.equal(authorization.snapshot().profileReady, false);
        assert.equal(authorization.credential(), '');

        const stored = authorization.begin('', 0);
        assert.notEqual(stored, anonymous);
        assert.equal(authorization.policyResponse(anonymous, 200,
          { allowGuests: true, rift: false }), false);
        assert.equal(authorization.policyResponse(stored, 200,
          { allowGuests: true, rift: false }), true);
        assert.equal(authorization.storageResponse(stored, true, accountToken), true);
        assert.equal(authorization.snapshot().canStartSession, false);
        assert.equal(authorization.verificationResponse(stored, 204), true);
        assert.equal(authorization.snapshot().canStartSession, true);
        assert.equal(authorization.snapshot().bearerVerified, true);
        assert.equal(authorization.snapshot().profileReady, false);
        assert.equal(authorization.credential(), accountToken);
        assert.equal(JSON.stringify(authorization.snapshot()).includes(accountToken), false);

        assert.equal(first.snapshot().socketPhase, connectionPhase.inactive);
        assert.equal(first.socketOpened(), false);
        assert.equal(first.setNetworkHost(undefined), false);
        assert.equal(first.setNetworkSocketHost(undefined, () => true), false);
        assert.equal(first.setNetworkSocketHost(() => true, undefined), false);
        const sent = [];
        assert.equal(first.setNetworkHost(bytes => {
          assert(bytes instanceof Uint8Array);
          assert.equal(first.snapshot().socketPhase, connectionPhase.connecting);
          sent.push(bytes.slice());
          return true;
        }), true);
        const storedCredentials = new Map();
        const credentialReads = [];
        assert(first.setSettingsPreferencesHost(
          () => true,
          key => {
            credentialReads.push(key);
            return storedCredentials.get(key) ?? null;
          },
          (key, value) => storedCredentials.set(key, value),
          key => storedCredentials.delete(key), () => {}));
        assert(first.setNetworkSocketHost(() => true, () => {
          assert.equal(first.snapshot().socketPhase, connectionPhase.connecting);
          return true;
        }));
        first.beginNativeSession('stale-preflight-credential', '');
        storedCredentials.set('cp6_player_id', authorization.credential());
        assert.equal(first.snapshot().socketPhase, connectionPhase.connecting);
        assert.equal(first.socketOpened(), true);
        assert.equal(credentialReads.filter(key => key === 'cp6_player_id').length, 1);
        assert.deepEqual(sent, [
          new TextEncoder().encode(`0${build}\0${accountToken}\0${build}\0`),
        ]);
        const retainedHello = sent[0].slice();
        const connected = first.snapshot();
        assert.equal(connected.socketPhase, connectionPhase.open);
        assert.equal(connected.hasAccountData, false);
        assert.equal(connected.profileReady, false);
        assert.equal(connected.initializeReceived, false);
        assert.equal(connected.hasConnectionToken, false);
        assert.equal(connected.pendingRequests, 0);
        assert.equal(connected.nativeEpoch, 0);
        assert.equal(connected.nativeTick, 0);
        assert.equal(Object.hasOwn(connected, 'accountToken'), false);
        assert.equal(Object.hasOwn(connected, 'connectionToken'), false);
        assert.equal(JSON.stringify(connected).includes(accountToken), false);
        assert.equal(first.socketMessage(new Uint8Array()), receiveStatus.malformed);
        assert.equal(first.snapshot().profileReady, false);

        const otherSent = [];
        assert.equal(second.setNetworkHost(bytes => {
          otherSent.push(bytes.slice());
          return true;
        }), true);
        assert(second.setNetworkSocketHost(() => true, () => true));
        assert(second.setSettingsPreferencesHost(
          () => false, () => assert.fail('Unavailable storage must not read'),
          () => {}, () => {}, () => {}));
        second.beginNativeSession('', '');
        assert.equal(second.socketOpened(), true);
        assert.deepEqual(otherSent, [
          new TextEncoder().encode(`0${build}\0\0${build}\0`),
        ]);
        second.socketClosed();
        assert.equal(second.snapshot().socketPhase, connectionPhase.inactive);
        assert.equal(first.snapshot().socketPhase, connectionPhase.open);
        assert.deepEqual(sent, [retainedHello]);
        first.socketClosed();
        assert.equal(first.snapshot().socketPhase, connectionPhase.inactive);
        assert.equal(first.snapshot().profileReady, false);

        assert.equal(authorization.cancel(stored), true);
        assert.equal(authorization.credential(), '');
        assert.equal(authorization.snapshot().canStartSession, false);
        first.dispose();
        assert.equal(first.setNetworkHost(() => true), false);
        assert.equal(first.socketOpened(), false);
        assert.equal(first.socketMessage(new Uint8Array()), receiveStatus.disconnected);
      } finally {
        first.dispose();
        second.dispose();
        first.delete();
        second.delete();
        authorization.delete();
      }
    } finally {
      if (temporary) await fs.rm(temporary, { recursive: true, force: true });
    }
  });
}
