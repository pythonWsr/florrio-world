import assert from 'node:assert/strict';
import fs from 'node:fs/promises';
import path from 'node:path';
import test from 'node:test';
import { pathToFileURL } from 'node:url';

import {
  assertLegacyBrowserTarget,
  legacyBrowserTarget,
} from './legacy-browser-target.mjs';
import {
  AuthorizationPhase,
  createAccountAuthorization,
} from '../../client/host/account_authorization.mjs';

for (const config of ['diagnostic', 'release']) {
  const { directory, options } = legacyBrowserTarget(config);
  await test(`legacy ${config} account authorization keeps HTTP and profile gates separate`, options, async () => {
      await assertLegacyBrowserTarget(directory, config);
      const createClient =
        (await import(pathToFileURL(path.join(directory, 'client.mjs')).href)).default;
      const runtime = await createClient({
        wasmBinary: await fs.readFile(path.join(directory, 'client.wasm')),
      });
      const token = 'a'.repeat(64);
      const calls = [];
      const local = new Map();
      let href = 'http://localhost/?token=' + token;
      const response = (status, body = {}) => ({
        status,
        ok: status >= 200 && status < 300,
        async json() { return body; },
      });
      const fetch = async (route, options = {}) => {
        calls.push({ route, options });
        if (route.endsWith('/policy')) return response(200, { allowGuests: true });
        assert.equal(options.body, JSON.stringify({ token }));
        return response(204);
      };
      const authorization = createAccountAuthorization(runtime, {
        fetch,
        getUrl: () => href,
        replaceUrl: value => { href = new URL(value, href).href; },
        getStorage: () => ({
          getItem: key => local.get(key) ?? null,
          setItem: (key, value) => local.set(key, value),
        }),
      });
      const state = await authorization.start();
      assert.equal(state.authorizationReady, true);
      assert.equal(state.profileReady, false);
      assert.equal(authorization.sessionCredential(), token);
      assert.equal(local.get('cp6_player_id'), token);
      assert.equal(new URL(href).search, '');
      assert.deepEqual(calls.map(call => call.route), [
        '/world/accounts/policy', '/world/accounts/verify',
      ]);
      assert.equal(calls[0].options.credentials, 'omit');
      assert.equal(calls[0].options.referrerPolicy, 'no-referrer');
      assert.equal(calls[1].options.credentials, 'omit');
      assert.equal(calls[1].options.referrerPolicy, 'no-referrer');

      let stalePolicy;
      let policyRequests = 0;
      const restarted = createAccountAuthorization(runtime, {
        fetch: async () => {
          if (++policyRequests === 1)
            return new Promise(resolve => { stalePolicy = resolve; });
          return response(200, { allowGuests: false });
        },
        getUrl: () => 'http://localhost/',
        getStorage: () => ({ getItem: () => null }),
      });
      const firstStart = restarted.start();
      const firstGeneration = restarted.state().generation;
      const secondState = await restarted.start();
      assert.equal(secondState.phase, AuthorizationPhase.loginRequired);
      assert.notEqual(secondState.generation, firstGeneration);
      stalePolicy(response(200, { allowGuests: true }));
      const staleState = await firstStart;
      assert.deepEqual(staleState, secondState);
      assert.equal(restarted.sessionCredential(), null);

      let cancelledPolicy;
      let requestSignal;
      const cancelled = createAccountAuthorization(runtime, {
        fetch: async (_route, options) => {
          requestSignal = options.signal;
          return new Promise(resolve => { cancelledPolicy = resolve; });
        },
        getUrl: () => 'http://localhost/',
      });
      const pending = cancelled.start();
      cancelled.cancel();
      assert.equal(requestSignal.aborted, true);
      cancelledPolicy(response(200, { allowGuests: true }));
      const cancelledState = await pending;
      assert.equal(cancelledState.phase, AuthorizationPhase.cancelled);
      assert.equal(cancelledState.authorizationReady, false);
      assert.equal(cancelled.sessionCredential(), null);

      const rejected = createAccountAuthorization(runtime, {
        fetch: async route => route.endsWith('/policy')
          ? response(200, { allowGuests: true }) : response(401),
        getUrl: () => 'http://localhost/',
        getStorage: () => ({ getItem: () => token }),
      });
      const rejectedState = await rejected.start();
      assert.equal(rejectedState.phase, AuthorizationPhase.loginRequired);
      assert.equal(rejectedState.authorizationReady, false);
      assert.equal(rejected.sessionCredential(), null);
      assert.equal(rejected.useGuest(), true);
      assert.equal(rejected.state().authorizationReady, true);
      assert.equal(rejected.state().bearerVerified, false);
      assert.equal(rejected.sessionCredential(), '');

      const riftToken = 'b'.repeat(64);
      const riftCalls = [];
      let riftUrl = 'http://localhost/?token=' + token + '&room=1#home';
      const rift = createAccountAuthorization(runtime, {
        fetch: async route => {
          riftCalls.push(route);
          return response(200, { allowGuests: true, rift: true });
        },
        getUrl: () => riftUrl,
        replaceUrl: value => { riftUrl = new URL(value, riftUrl).href; },
        getStorage: scope => {
          assert.equal(scope, 'session');
          return {
            getItem: key => {
              assert.equal(key, 'world_rift_player_id');
              return riftToken;
            },
          };
        },
      });
      const riftState = await rift.start();
      assert.equal(riftState.phase, AuthorizationPhase.anonymousAvailable);
      assert.equal(riftState.authorizationReady, true);
      assert.equal(riftState.bearerVerified, false);
      assert.equal(riftState.profileReady, false);
      assert.equal(rift.sessionCredential(), riftToken);
      assert.deepEqual(riftCalls, ['/world/accounts/policy']);
      assert.equal(new URL(riftUrl).search, '?room=1');
      assert.equal(new URL(riftUrl).hash, '#home');
  });
}
