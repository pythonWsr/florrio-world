#if defined(CLIENT_BROWSER_RUNTIME)

#include <emscripten/emscripten.h>

#include <cstdint>

// The generated Module owns the host callbacks. This adapter deliberately does
// not reproduce the original loading/error DOM mutations; callers receive the
// hostname mismatch at an explicit boundary instead.
EM_JS(std::uint32_t, socket_open_host,
      (const char* address, std::uint32_t length), {
  const checkedSpan = (pointer, count, alignment = 1) => {
    if (!Number.isSafeInteger(pointer) || !Number.isSafeInteger(count) ||
        pointer < 0 || count < 0 || pointer % alignment !== 0 ||
        pointer > HEAPU8.length - count) {
      throw new RangeError('Socket host span is outside Emscripten memory');
    }
  };
  checkedSpan(address, length);
  if (typeof Module.clientSocketWake !== 'function') {
    throw new TypeError('Missing socket wake callback');
  }
  if (typeof Module.clientSocketHostnameMismatch !== 'function') {
    throw new TypeError('Missing socket hostname mismatch callback');
  }
  const state = Module.__clientSocketState ||
    (Module.__clientSocketState = { sockets: [], decoder: new TextDecoder('utf-8') });
  const value = state.decoder.decode(HEAPU8.subarray(address, address + length));
  const Constructor = Module.clientSocketWebSocketConstructor || globalThis.WebSocket;
  if (typeof Constructor !== 'function') throw new TypeError('WebSocket constructor unavailable');
  const socket = new Constructor(value);
  const mismatch = new URL(value).hostname !== new URL(socket.url).hostname;
  if (mismatch) {
    Module.clientSocketHostnameMismatch(value, String(socket.url));
  }
  socket.binaryType = 'arraybuffer';
  socket.zh = [];
  const wake = () => Module.clientSocketWake();
  const enqueue = (type, pointer = 0, count = 0) => {
    socket.zh.push([type, pointer, count]);
    wake();
  };
  socket.onopen = () => enqueue(2);
  socket.onerror = () => enqueue(3);
  socket.onclose = () => enqueue(4);
  socket.onmessage = event => {
    const bytes = new Uint8Array(event.data);
    const pointer = Module._malloc(bytes.byteLength);
    if (!pointer && bytes.byteLength) throw new Error('Socket message allocation failed');
    HEAPU8.set(bytes, pointer);
    enqueue(1, pointer, bytes.byteLength);
  };
  const index = state.sockets.findIndex(entry => entry === null);
  if (index >= 0) {
    state.sockets[index] = socket;
    return index;
  }
  state.sockets.push(socket);
  return state.sockets.length - 1;
});

EM_JS(void, socket_dispose_host, (std::uint32_t handle), {
  const state = Module.__clientSocketState;
  const socket = state?.sockets?.[handle];
  if (!socket) return;
  socket.onopen = socket.onclose = socket.onmessage = socket.onerror = () => {};
  if (Array.isArray(socket.zh)) {
    for (const event of socket.zh) Module._free(event[1]);
    socket.zh = null;
  }
  try { socket.close(); } catch {}
  state.sockets[handle] = null;
});

EM_JS(int, socket_is_open_host, (std::uint32_t handle), {
  const socket = Module.__clientSocketState?.sockets?.[handle];
  return socket?.readyState === 1 ? 1 : 0;
});

EM_JS(int, socket_send_host,
      (std::uint32_t handle, const std::uint8_t* data, std::uint32_t length), {
  const checkedSpan = (pointer, count) => {
    if (!Number.isSafeInteger(pointer) || !Number.isSafeInteger(count) ||
        pointer < 0 || count < 0 || pointer > HEAPU8.length - count) {
      throw new RangeError('Socket send span is outside Emscripten memory');
    }
  };
  checkedSpan(data, length);
  const socket = Module.__clientSocketState?.sockets?.[handle];
  if (!socket || socket.readyState !== 1) return 0;
  try {
    socket.send(HEAPU8.subarray(data, data + length));
  } catch {
    return 0;
  }
  return 1;
});

EM_JS(int, socket_poll_host,
      (std::uint32_t handle, std::uint32_t* output_pointer,
       std::uint32_t* output_length), {
  const checkedWord = pointer => {
    if (!Number.isSafeInteger(pointer) || pointer < 0 ||
        pointer % 4 !== 0 || pointer > HEAPU8.length - 4) {
      throw new RangeError('Socket poll output is outside Emscripten memory');
    }
  };
  checkedWord(output_pointer);
  checkedWord(output_length);
  const socket = Module.__clientSocketState?.sockets?.[handle];
  if (!socket || !Array.isArray(socket.zh) || socket.zh.length === 0) return 0;
  const event = socket.zh.shift();
  HEAPU32[output_pointer >>> 2] = event[1] >>> 0;
  HEAPU32[output_length >>> 2] = event[2] >>> 0;
  return event[0];
});

extern "C" {

EMSCRIPTEN_KEEPALIVE std::uint32_t client_socket_open(const char* address,
                                                      std::uint32_t length) {
  return socket_open_host(address, length);
}

EMSCRIPTEN_KEEPALIVE void client_socket_dispose(std::uint32_t handle) {
  socket_dispose_host(handle);
}

EMSCRIPTEN_KEEPALIVE std::uint32_t client_socket_is_open(std::uint32_t handle) {
  return static_cast<std::uint32_t>(socket_is_open_host(handle));
}

EMSCRIPTEN_KEEPALIVE std::uint32_t client_socket_send(std::uint32_t handle,
                                                      const std::uint8_t* data,
                                                      std::uint32_t length) {
  return static_cast<std::uint32_t>(socket_send_host(handle, data, length));
}

EMSCRIPTEN_KEEPALIVE std::uint32_t client_socket_poll(std::uint32_t handle,
                                                      std::uint32_t* output_pointer,
                                                      std::uint32_t* output_length) {
  return static_cast<std::uint32_t>(
      socket_poll_host(handle, output_pointer, output_length));
}

}  // extern "C"

#endif
