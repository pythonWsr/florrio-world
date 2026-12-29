const eventNames = Object.freeze({
  message: 1,
  open: 2,
  error: 3,
  close: 4,
});

const asBytes = value => {
  if (value instanceof Uint8Array) return value;
  if (value instanceof ArrayBuffer) return new Uint8Array(value);
  if (ArrayBuffer.isView(value)) {
    return new Uint8Array(value.buffer, value.byteOffset, value.byteLength);
  }
  throw new TypeError('Socket payload must be an ArrayBuffer or byte view');
};

export function bindSocketRuntime(runtime, {
  wake,
  hostnameMismatch,
  WebSocketConstructor,
} = {}) {
  for (const name of [
    '_malloc', '_free', '_client_socket_open', '_client_socket_dispose',
    '_client_socket_is_open', '_client_socket_send', '_client_socket_poll',
  ]) {
    if (typeof runtime?.[name] !== 'function') {
      throw new TypeError(`Missing socket runtime API: ${name}`);
    }
  }
  if (!(runtime?.HEAPU8 instanceof Uint8Array) ||
      runtime.HEAPU8.byteOffset !== 0) {
    throw new TypeError('Socket runtime requires the complete Emscripten heap view');
  }
  if (typeof wake !== 'function') throw new TypeError('Missing socket wake callback');
  if (typeof hostnameMismatch !== 'function') {
    throw new TypeError('Missing socket hostname mismatch callback');
  }
  if (WebSocketConstructor !== undefined && typeof WebSocketConstructor !== 'function') {
    throw new TypeError('Invalid WebSocket constructor');
  }
  const previous = {
    wake: runtime.clientSocketWake,
    mismatch: runtime.clientSocketHostnameMismatch,
    constructor: runtime.clientSocketWebSocketConstructor,
  };
  runtime.clientSocketWake = wake;
  runtime.clientSocketHostnameMismatch = hostnameMismatch;
  if (WebSocketConstructor !== undefined) {
    runtime.clientSocketWebSocketConstructor = WebSocketConstructor;
  }

  const encoder = new TextEncoder();
  const view = () => new DataView(runtime.HEAPU8.buffer);
  const readU32 = pointer => view().getUint32(pointer, true);
  const withBytes = (bytes, use) => {
    const pointer = runtime._malloc(Math.max(1, bytes.length));
    if (!pointer) throw new Error('Socket runtime allocation failed');
    try {
      runtime.HEAPU8.set(bytes, pointer);
      return use(pointer, bytes.length);
    } finally {
      runtime._free(pointer);
    }
  };
  const withText = (text, use) => {
    if (typeof text !== 'string') throw new TypeError('Socket URL must be a string');
    return withBytes(encoder.encode(text), use);
  };
  const open = address => withText(address, (pointer, length) =>
    runtime._client_socket_open(pointer, length));
  const dispose = handle => runtime._client_socket_dispose(handle);
  const isOpen = handle => Boolean(runtime._client_socket_is_open(handle));
  const send = (handle, payload) => {
    const bytes = asBytes(payload);
    return Boolean(withBytes(bytes, (pointer, length) =>
      runtime._client_socket_send(handle, pointer, length)));
  };
  const poll = handle => {
    const output = runtime._malloc(8);
    if (!output) throw new Error('Socket runtime allocation failed');
    try {
      const type = runtime._client_socket_poll(handle, output, output + 4);
      if (!type) return null;
      const pointer = readU32(output);
      const length = readU32(output + 4);
      try {
        if (type === eventNames.message) {
          if (!pointer && length) throw new Error('Socket message has no payload pointer');
          if (pointer > runtime.HEAPU8.length - length) {
            throw new RangeError('Socket message payload is outside Emscripten memory');
          }
        }
        const bytes = pointer || length
          ? runtime.HEAPU8.slice(pointer, pointer + length)
          : new Uint8Array(0);
        return Object.freeze({ type, bytes });
      } finally {
        if (pointer) runtime._free(pointer);
      }
    } finally {
      runtime._free(output);
    }
  };
  const unbind = () => {
    runtime.clientSocketWake = previous.wake;
    runtime.clientSocketHostnameMismatch = previous.mismatch;
    runtime.clientSocketWebSocketConstructor = previous.constructor;
  };

  return Object.freeze({
    events: eventNames,
    open,
    dispose,
    isOpen,
    send,
    poll,
    unbind,
  });
}
