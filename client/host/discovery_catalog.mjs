const isObject = value => value !== null &&
  typeof value === 'object' && !Array.isArray(value);

// Accept an already-decoded JSON value. Row order is not a selection policy.
export function parseDiscoveryCatalog(response) {
  if (!isObject(response) || !Object.hasOwn(response, 'servers') ||
      !isObject(response.servers)) return null;
  const rows = [];
  for (const [region, server] of Object.entries(response.servers)) {
    if (!isObject(server) ||
        !Object.hasOwn(server, 'id') || typeof server.id !== 'string' ||
        !Object.hasOwn(server, 'ipv4') || typeof server.ipv4 !== 'string') continue;
    rows.push(Object.freeze({
      id: server.id,
      ipv4: server.ipv4,
      ipv6: Object.hasOwn(server, 'ipv6') && typeof server.ipv6 === 'string'
        ? server.ipv6 : '',
      region,
    }));
  }
  return Object.freeze(rows);
}
