const noToken = 0xffffffff;

export function createHomeSessionPackets(runtime) {
  for (const name of ['_malloc', '_free', '_home_hello_size', '_home_hello_write',
    '_home_connection_token_size', '_home_connection_token_copy']) {
    if (typeof runtime?.[name] !== 'function') {
      throw new TypeError(`Missing home session API: ${name}`);
    }
  }
  if (!(runtime?.HEAPU8 instanceof Uint8Array) ||
      runtime.HEAPU8.byteOffset !== 0) {
    throw new TypeError('Home session packets require the complete Emscripten heap view');
  }
  const encoder = new TextEncoder();
  const asBytes = value => {
    if (typeof value === 'string') return encoder.encode(value);
    if (value instanceof ArrayBuffer) return new Uint8Array(value);
    if (ArrayBuffer.isView(value)) {
      return new Uint8Array(value.buffer, value.byteOffset, value.byteLength);
    }
    throw new TypeError('Home session input must be text or bytes');
  };
  const withBytes = (value, use) => {
    const bytes = asBytes(value);
    const pointer = runtime._malloc(Math.max(bytes.length, 1));
    if (!pointer) throw new Error('Home session packet allocation failed');
    try {
      runtime.HEAPU8.set(bytes, pointer);
      return use(pointer, bytes.length);
    } finally {
      runtime._free(pointer);
    }
  };
  const withOutput = (length, use) => {
    const pointer = runtime._malloc(Math.max(length, 1));
    if (!pointer) throw new Error('Home session output allocation failed');
    try {
      use(pointer);
      return runtime.HEAPU8.slice(pointer, pointer + length);
    } finally {
      runtime._free(pointer);
    }
  };

  const encodeHello = ({ connectionToken = '', accountToken = '' } = {}) =>
    withBytes(connectionToken, (connection, connectionLength) =>
      withBytes(accountToken, (account, accountLength) => {
        const size = runtime._home_hello_size(
          connection, connectionLength, account, accountLength);
        if (!size) throw new RangeError('Home hello is too large');
        return withOutput(size, destination => {
          const written = runtime._home_hello_write(connection, connectionLength,
            account, accountLength, destination, size);
          if (written !== size) throw new Error('Home hello serialization failed');
        });
      }));

  const readConnectionToken = packet =>
    withBytes(packet, (pointer, length) => {
      const size = runtime._home_connection_token_size(pointer, length) >>> 0;
      if (size === noToken) return null;
      return withOutput(size, destination => {
        const written = runtime._home_connection_token_copy(
          pointer, length, destination, size) >>> 0;
        if (written !== size) throw new Error('Home connection token copy failed');
      });
    });

  return Object.freeze({ encodeHello, readConnectionToken });
}
