import assert from 'node:assert/strict';
import { after, before, test } from 'node:test';
import {
  buildOAuth2HostFixture, oauth2HostFixture,
} from '../../tools/client/recovery/oauth2-host-fixture.mjs';

let built;
before(async () => { built = await buildOAuth2HostFixture(); });
after(async () => { await built?.dispose(); });

const bytes = text => [...Buffer.from(text)];
const decode = value => value === null ? null : Buffer.from(value).toString('utf8');
const callback = (provider = 'discord', code = 'fixture-code', state = 'fixture-state') =>
  `https://florr.io/?oauth2=${provider}&state=${state}&code=${code}&keep=1#hash`;

test('typed OAuth host requires complete effects and releases callback ownership', () => {
  const app = new built.runtime.OAuth2HostDriver();
  const read = () => 'value';
  try {
    assert.equal(app.setStorageHost(() => true, () => null, () => {}, null), false);
    assert.equal(app.setStorageHost(() => true, () => null, () => {}, () => {}), true);
    assert.equal(app.setStorageHost(() => true, () => null, () => {}, () => {}), false);
    assert.equal(app.ready(), false);
    assert.equal(app.setHost(read, () => true, () => {}, () => '', null), false);
    assert.equal(app.ready(), false);
    assert.equal(app.setHost(read, () => true, () => {}, () => '', () => {}), true);
    assert.equal(app.setHost(read, () => true, () => {}, () => '', () => {}), false);
    assert.deepEqual(app.readQuery(false), bytes('value'));
    app.clear();
    assert.equal(app.ready(), false);
    assert.equal(app.setHost(() => 'new', () => false, () => {}, () => '', () => {}), true);
    assert.deepEqual(app.readQuery(true), bytes('new'));
  } finally { app.delete(); }
});

test('SDK string conversion and browser encoding retain Unicode and C-string prefixes', () => {
  const state = oauth2HostFixture(built.runtime);
  try {
    for (const text of [
      '', 'abcAZ09-_.!~*\'()', 'a b+c&?=/#', '\u72b6\u6001',
      '\ud83d\ude00', 'first\0ignored', '\0ignored',
      'x'.repeat(16), 'x'.repeat(17), '\ufeffshort',
      `${'x'.repeat(17)}\ufefflong`, '\u00e9'.repeat(4096),
    ]) {
      const prefix = text.split('\0')[0];
      assert.deepEqual(state.app.encode(text), bytes(encodeURIComponent(prefix)));
      assert.deepEqual(state.events.at(-1), ['encode', prefix]);
    }
    state.app.clear();
    assert.equal(state.bind({ encode: () => 'one\0discarded' }), true);
    assert.deepEqual(state.app.encode('argument'), bytes('one'));
  } finally { state.dispose(); }
});

test('query values distinguish absent, present-empty and owned NUL-prefix results', () => {
  const state = oauth2HostFixture(built.runtime);
  try {
    assert.equal(state.app.readQuery(false), null);
    state.environment.location = 'https://florr.io/?state=&code=%00ignored';
    assert.deepEqual(state.app.readQuery(false), []);
    assert.deepEqual(state.app.readQuery(true), []);
    state.environment.location = 'https://florr.io/?state=first&state=second&code=%E7%AC%A6%F0%9F%98%80';
    const owned = state.app.readQuery(true);
    assert.deepEqual(state.app.readQuery(false), bytes('first'));
    assert.deepEqual(owned, bytes('\u7b26\ud83d\ude00'));
    owned.fill(0);
    assert.deepEqual(state.app.readQuery(true), bytes('\u7b26\ud83d\ude00'));
    assert.equal(state.app.contains('https://different.invalid/path?state=second\0discarded'), true);
    state.app.clear();
    assert.equal(state.bind({ read: () => 0 }), true);
    assert.equal(state.app.readQuery(false), null);
  } finally { state.dispose(); }
});

test('startup callbacks use shared native storage before URL reads and pending ownership', () => {
  const state = oauth2HostFixture(built.runtime, {
    location: callback(), stored: { cp6_oauth2_state: 'fixture-state' },
  });
  try {
    state.app.writeStorage('other-consumer', 'owned');
    state.values['other-consumer'] = 'external';
    assert.deepEqual(state.app.readStorage('other-consumer'), bytes('owned'));
    state.events.length = 0;
    assert.equal(state.app.consume(), true);
    assert.deepEqual(state.events, [
      ['storage'], ['read', 'cp6_oauth2_state'],
      ['query', 'state'], ['query', 'code'],
      ['contains', 'https://florr.io/?oauth2=discord'],
      ['cleanup'], ['history', {}, 'OAuth fixture', 'https://florr.io/?keep=1#hash'],
    ]);
    assert.deepEqual(Object.fromEntries(Object.entries(state.app.pending())
      .map(([key, value]) => [key, decode(value)])), {
      provider: 'discord', code: 'fixture-code',
      redirect: 'https://florr.io/?oauth2=discord', additional: '',
    });
    state.values.cp6_oauth2_state = 'external';
    assert.deepEqual(state.app.readStorage('cp6_oauth2_state'), bytes('fixture-state'));
    state.events.length = 0;
    assert.equal(state.app.consume(), false);
    assert.equal(decode(state.app.pending().code), 'fixture-code');
    assert.deepEqual(state.events, [
      ['query', 'state'], ['query', 'code'],
      ['query', 'state'], ['query', 'code'],
    ]);
  } finally { state.dispose(); }
});

test('Apple validates the primary callback while the pending bundle owns the alternate', () => {
  const state = oauth2HostFixture(built.runtime, {
    location: callback('appleid', ''), stored: { cp6_oauth2_state: 'fixture-state' },
  });
  try {
    assert.equal(state.app.consume(), true);
    assert.deepEqual(state.events.filter(event => event[0] === 'contains'), [
      ['contains', 'https://florr.io/?oauth2=discord'],
      ['contains', 'https://florr.io/?oauth2=appleid'],
    ]);
    assert.equal(state.events.filter(event => event[0] === 'read').length, 1);
    assert.equal(state.events.filter(event => event[0] === 'storage').length, 2);
    assert.equal(decode(state.app.pending().provider), 'appleid');
    assert.deepEqual(state.app.pending().code, []);
    assert.equal(decode(state.app.pending().redirect),
      'https://oauth2.florr.io/callback?oauth2=appleid');
  } finally { state.dispose(); }
});

test('failed validation is cached independently for each provider', () => {
  const state = oauth2HostFixture(built.runtime, {
    location: callback(), stored: { cp6_oauth2_state: 'wrong' },
  });
  try {
    assert.equal(state.app.consume(), false);
    assert.equal(state.app.pending(), null);
    assert.equal(state.events.some(event => event[0] === 'cleanup'), false);
    state.app.writeStorage('cp6_oauth2_state', 'fixture-state');
    const previous = structuredClone(state.events);
    assert.equal(state.app.consume(), false);
    assert.deepEqual(state.events, previous);
  } finally { state.dispose(); }
});

test('unavailable storage shares one capability check but preserves provider URL-read order', () => {
  const state = oauth2HostFixture(built.runtime, {
    location: callback(), storageUnavailable: true,
  });
  try {
    assert.equal(state.app.consume(), false);
    assert.deepEqual(state.events, [
      ['storage'], ['query', 'state'], ['query', 'code'],
      ['query', 'state'], ['query', 'code'],
    ]);
    assert.equal(state.app.pending(), null);
  } finally { state.dispose(); }
});

test('caught history failure preserves cleanup-before-replacement and pending copies', () => {
  const state = oauth2HostFixture(built.runtime, {
    location: callback(), stored: { cp6_oauth2_state: 'fixture-state' },
    historyFailure: true,
  });
  try {
    assert.equal(state.app.consume(), true);
    assert.deepEqual(state.events.slice(-2), [
      ['history', {}, 'OAuth fixture', 'https://florr.io/?keep=1#hash'],
      ['error', 'Error', 'fixture history failure'],
    ]);
    state.app.clear();
    let duringCleanup;
    assert.equal(state.bind({ remove() {
      duringCleanup = state.app.pending();
      state.host.remove();
    } }), true);
    state.environment.location = callback('discord', 'replacement');
    assert.equal(state.app.consume(), true);
    assert.equal(decode(duringCleanup.code), 'fixture-code');
    assert.equal(decode(state.app.pending().code), 'replacement');
  } finally { state.dispose(); }
});

test('uncaught query, containment and encoding faults retain native retry boundaries', () => {
  for (const effect of ['read', 'contains', 'encode']) {
    const state = oauth2HostFixture(built.runtime, {
      location: callback(), stored: { cp6_oauth2_state: 'fixture-state' },
    });
    try {
      const error = new Error(`declared ${effect} failure`);
      state.app.clear();
      assert.equal(state.bind({ [effect]() { throw error; } }), true);
      const operation = effect === 'encode' ? () => state.app.encode('value')
        : () => state.app.consume();
      assert.throws(operation, value => value === error);
      assert.equal(state.app.pending(), null);
      state.app.clear();
      assert.equal(state.bind(), true);
      if (effect === 'encode') assert.deepEqual(operation(), bytes('value'));
      else {
        assert.equal(operation(), true);
        assert.equal(state.events.filter(event => event[0] === 'read').length, 1);
      }
    } finally { state.dispose(); }
  }
});

test('navigation uses the native C-string prefix and catches the original browser failure', () => {
  const state = oauth2HostFixture(built.runtime, { navigationFailure: true });
  try {
    state.app.navigate('https://provider.invalid/?fixture=only\0discarded');
    assert.deepEqual(state.events, [
      ['navigate', 'https://provider.invalid/?fixture=only'],
      ['error', 'Error', 'fixture navigation failure'],
    ]);
  } finally { state.dispose(); }
});
