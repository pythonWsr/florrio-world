import assert from 'node:assert/strict';
import test from 'node:test';
import path from 'node:path';
import { mkdtemp, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { startWorldHost } from '../tools/client/serve.mjs';
import { accountFixture } from './account-fixture.mjs';
import { registrationCaptcha } from './registration-captcha.mjs';

test(
  'production account HTTP flow persists credentials and validates token links',
  { timeout: 30000 },
  async () => {
    const directory = await mkdtemp(path.join(tmpdir(), 'world-accounts-http-'));
    const database = path.join(directory, 'accounts.sqlite');
    let host;
    const post = (route, body, headers = {}) =>
      fetch(host.url + 'world/accounts/' + route, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json', ...headers },
        body: typeof body === 'string' ? body : JSON.stringify(body),
      });
    try {
      host = await startWorldHost({ database });
      for (const route of ['register', 'register/', 'register.html']) {
        const page = await fetch(host.url + route);
        assert.equal(page.status, 200);
        assert.equal(page.headers.get('referrer-policy'), 'no-referrer');
        assert.match(await page.text(), /id="account-form"/);
      }
      for (const route of ['register.css', 'register.js', 'bootstrap.js']) {
        assert.equal((await fetch(host.url + route)).status, 200);
      }
      const html = await (await fetch(host.url)).text();
      assert.ok(html.indexOf('/local.js') < html.indexOf('/bootstrap.js'));
      assert.equal((await fetch(host.url + 'world/accounts/register')).status, 405);
      assert.equal((await post('register', {})).status, 400);
      assert.equal((await post('register', '{')).status, 400);
      assert.equal((await post('register', {}, { 'Content-Type': 'text/plain' })).status, 415);
      assert.equal((await post('register', 'x'.repeat(4097))).status, 413);
      assert.equal((await post('register', 'x'.repeat(16384))).status, 413);
      const input = { username: 'HttpPetal', password: 'http-password' };
      assert.equal((await post('register', input)).status, 400);
      const captcha = await registrationCaptcha(host.url);
      const anotherCaptcha = await registrationCaptcha(host.url);
      const created = await post('register', { ...input, ...captcha });
      assert.equal(created.status, 201);
      assert.equal(created.headers.get('cache-control'), 'no-store');
      const account = await created.json();
      assert.equal(account.username, input.username);
      assert.match(account.token, /^[0-9a-f]{64}$/);
      assert.equal(account.url, '/?token=' + account.token);
      assert.equal((await post('verify', { token: account.token })).status, 204);
      assert.equal((await post('verify', { token: 'f'.repeat(64) })).status, 401);
      const replayed = await post('register', {
        ...input, ...captcha, username: 'AnotherPetal',
      });
      assert.equal(replayed.status, 400);
      assert.deepEqual(await replayed.json(), { error: 'invalid-captcha' });
      const another = await post('register', {
        ...input, ...anotherCaptcha, username: 'AnotherPetal',
      });
      assert.equal(another.status, 201, 'Registration must not impose an application IP cooldown');
      assert.equal((await fetch(host.url + 'world/accounts/captcha')).status, 200);
      const duplicateCaptcha = await registrationCaptcha(host.url);
      assert.equal((await post('register', {
        ...input, ...duplicateCaptcha, username: 'httpPETAL',
      })).status, 409);
      const wrong = await post('token', { ...input, password: 'wrong-password' });
      assert.equal(wrong.status, 401);
      assert.deepEqual(await wrong.json(), { error: 'invalid-credentials' });
      const recovered = await post('token', { ...input, username: 'HTTPPETAL' });
      assert.equal(recovered.status, 200);
      assert.deepEqual(await recovered.json(), account);
      const reset = { token: account.token, password: 'updated-password' };
      assert.equal((await post('reset-password', input)).status, 400);
      assert.equal((await post('reset-password', { ...reset, token: 'f'.repeat(64) })).status, 401);
      assert.equal((await post('reset-password', { ...reset, password: 'short' })).status, 400);
      assert.deepEqual(await (await post('token', input)).json(), account);
      const rotated = await (await post('reset-password', reset)).json();
      assert.equal(rotated.username, account.username);
      assert.match(rotated.token, /^[0-9a-f]{64}$/);
      assert.notEqual(rotated.token, account.token);
      assert.equal(rotated.url, '/?token=' + rotated.token);
      assert.equal((await post('verify', { token: account.token })).status, 401);
      assert.equal((await post('reset-password', reset)).status, 401);
      assert.equal((await post('verify', { token: rotated.token })).status, 204);
      assert.equal((await post('token', input)).status, 401);
      const raceCaptchas = await Promise.all([
        registrationCaptcha(host.url), registrationCaptcha(host.url),
      ]);
      const concurrent = await Promise.all([
        post('register', { ...input, ...raceCaptchas[0], username: 'RacePetal' }),
        post('register', { ...input, ...raceCaptchas[1], username: 'racepetal' }),
      ]);
      assert.deepEqual(concurrent.map((response) => response.status).sort(), [201, 409]);
      assert.equal((await fetch(host.url + 'world/health')).status, 200);
      await host.close();
      host = await startWorldHost({ database });
      const updated = { ...input, password: reset.password };
      assert.deepEqual(await (await post('token', updated)).json(), rotated);
      assert.equal((await post('verify', { token: rotated.token })).status, 204);
      assert.equal((await post('verify', { token: account.token })).status, 401);
    } finally {
      await host?.close();
      await rm(directory, { recursive: true, force: true });
    }
  },
);

test('registration CAPTCHA requires a fresh, single-use answer', async () => {
  const directory = await mkdtemp(path.join(tmpdir(), 'world-captcha-http-'));
  let host;
  try {
    host = await startWorldHost({ database: path.join(directory, 'accounts.sqlite') });
    const post = (captcha, username = 'CaptchaUser') => fetch(host.url + 'world/accounts/register', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ username, password: 'test-password', ...captcha }),
    });
    assert.equal((await post({})).status, 400);
    const captcha = await registrationCaptcha(host.url);
    const wrong = await post({ ...captcha, captchaAnswer: '00000' });
    assert.deepEqual(await wrong.json(), { error: 'invalid-captcha' });
    assert.equal((await post(captcha)).status, 400);
    const refreshed = await registrationCaptcha(host.url);
    const independent = await registrationCaptcha(host.url);
    const attempts = await Promise.all([
      post(refreshed),
      post(refreshed, 'ReplayedUser'),
      post(independent, 'Independent'),
    ]);
    assert.deepEqual(attempts.slice(0, 2).map((response) => response.status).sort(), [201, 400]);
    assert.equal(attempts[2].status, 201, 'Clients behind one proxy must not share CAPTCHA state');
    const failedRegistration = await registrationCaptcha(host.url);
    assert.equal((await post(failedRegistration, 'a!')).status, 400);
    assert.equal((await post(failedRegistration, 'ValidName')).status, 400,
      'A consumed CAPTCHA cannot be reused after account validation fails');
    assert.equal((await fetch(host.url + 'world/health')).status, 200);
    await accountFixture(path.join(directory, 'accounts.sqlite'), 'LoginUser');
    const login = await fetch(host.url + 'world/accounts/token', {
      method: 'POST', headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ username: 'LoginUser', password: 'test-password' }),
    });
    assert.equal(login.status, 200);
  } finally {
    await host?.close();
    await rm(directory, { recursive: true, force: true });
  }
});
