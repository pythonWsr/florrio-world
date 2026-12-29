import assert from 'node:assert/strict';
import test from 'node:test';

import { parseDiscoveryCatalog } from '../../client/host/discovery_catalog.mjs';

test('discovery rejects a nonobject root or servers value', () => {
  for (const response of [
    undefined, null, true, false, 0, 1, '', 'json', [], [1], {},
    { servers: undefined }, { servers: null }, { servers: true },
    { servers: 0 }, { servers: '' }, { servers: [] },
  ]) {
    assert.equal(parseDiscoveryCatalog(response), null);
  }
});

test('a valid empty discovery object differs from an invalid response', () => {
  const rows = parseDiscoveryCatalog(JSON.parse('{"servers":{}}'));
  assert.deepEqual(rows, []);
  assert.equal(Object.isFrozen(rows), true);
});

test('discovery skips invalid rows without rejecting valid neighbors', () => {
  const response = JSON.parse(`{
    "servers": {
      "eu": {"id":"alpha","ipv4":"192.0.2.1","ipv6":"2001:db8::1","extra":true},
      "notObject": null,
      "array": [{"id":"x","ipv4":"y"}],
      "missingId": {"ipv4":"192.0.2.2"},
      "numericId": {"id":1,"ipv4":"192.0.2.3"},
      "missingIpv4": {"id":"beta"},
      "numericIpv4": {"id":"beta","ipv4":4},
      "us": {"id":"beta","ipv4":"192.0.2.4"},
      "empty": {"id":"","ipv4":"","ipv6":""},
      "unicode": {"id":"\\u82b1","ipv4":"literal host","ipv6":"literal ipv6"}
    }
  }`);
  const byRegion = new Map(parseDiscoveryCatalog(response)
    .map(row => [row.region, row]));
  assert.deepEqual(byRegion, new Map([
    ['eu', { id: 'alpha', ipv4: '192.0.2.1', ipv6: '2001:db8::1', region: 'eu' }],
    ['us', { id: 'beta', ipv4: '192.0.2.4', ipv6: '', region: 'us' }],
    ['empty', { id: '', ipv4: '', ipv6: '', region: 'empty' }],
    ['unicode', {
      id: '\u82b1', ipv4: 'literal host', ipv6: 'literal ipv6', region: 'unicode',
    }],
  ]));
});

test('optional IPv6 is copied only when its value is a string', () => {
  for (const ipv6 of [undefined, null, false, 6, [], {}, new String('::1')]) {
    assert.deepEqual(parseDiscoveryCatalog({
      servers: { eu: { id: 'a', ipv4: '192.0.2.1', ipv6 } },
    }), [{ id: 'a', ipv4: '192.0.2.1', ipv6: '', region: 'eu' }]);
  }
});

test('an object containing only invalid rows still returns an empty catalog', () => {
  assert.deepEqual(parseDiscoveryCatalog({
    servers: { eu: null, us: {}, asia: { id: 'x', ipv4: false } },
  }), []);
});

test('discovery does not accept inherited JSON fields', () => {
  assert.equal(parseDiscoveryCatalog(Object.create({
    servers: { eu: { id: 'x', ipv4: 'y' } },
  })), null);
  const servers = Object.create({
    inheritedRegion: { id: 'inherited', ipv4: 'ignored' },
  });
  servers.inheritedId = Object.assign(Object.create({ id: 'x' }), { ipv4: 'y' });
  servers.inheritedIpv4 = Object.assign(Object.create({ ipv4: 'y' }), { id: 'x' });
  servers.inheritedIpv6 = Object.assign(Object.create({ ipv6: 'ignored' }), {
    id: 'x', ipv4: 'y',
  });
  assert.deepEqual(parseDiscoveryCatalog({ servers }), [{
    id: 'x', ipv4: 'y', ipv6: '', region: 'inheritedIpv6',
  }]);
});

test('JSON object keys remain literal region strings', () => {
  const response = JSON.parse(`{
    "servers": {
      "__proto__": {"id":"proto","ipv4":"a"},
      "constructor": {"id":"constructor","ipv4":"b"},
      "": {"id":"empty-region","ipv4":"c"}
    }
  }`);
  const rows = parseDiscoveryCatalog(response);
  assert.deepEqual(new Map(rows.map(row => [row.region, row.id])), new Map([
    ['__proto__', 'proto'], ['constructor', 'constructor'], ['', 'empty-region'],
  ]));
  assert.equal(Object.hasOwn(response.servers, '__proto__'), true);
  assert.equal(Object.getPrototypeOf(response.servers), Object.prototype);
});

test('catalog rows are independent immutable values without input mutation', () => {
  const server = Object.freeze({ id: 'a', ipv4: 'b', ipv6: 'c' });
  const response = Object.freeze({
    servers: Object.freeze({ eu: server }),
  });
  const rows = parseDiscoveryCatalog(response);
  assert.equal(Object.isFrozen(rows[0]), true);
  assert.deepEqual(rows[0], { id: 'a', ipv4: 'b', ipv6: 'c', region: 'eu' });
  assert.deepEqual(Object.keys(server), ['id', 'ipv4', 'ipv6']);
  assert.throws(() => { rows[0].id = 'changed'; }, TypeError);
  assert.throws(() => { rows.push(rows[0]); }, TypeError);
});
