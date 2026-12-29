# Socket Host Evidence

This adapter restores the five original browser WebSocket host operations
without claiming a game handshake, codec, authentication flow, reconnect policy,
or homepage behavior. It carries raw physical bytes only.

The source selectors are the frozen `reference/52618cae/client.js` host entries
at lines 78-80, SHA-256
`bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`:

- `4612512`: create a WebSocket, compare requested and actual hostnames, set
  `binaryType = "arraybuffer"`, install queueing handlers, and reuse the first
  null slot.
- `4613265`: replace handlers, free queued payload ownership, close, and clear
  the slot.
- `4613491`: report `readyState === 1`.
- `4613535`: send only while open and return zero when the browser send throws.
- `4613672`: dequeue one event and transfer its payload pointer and byte length.

## Semantic Boundary

`client/host/socket_runtime.cpp` provides the Emscripten exports:

```text
_client_socket_open(address_ptr, address_length) -> handle
_client_socket_dispose(handle)
_client_socket_is_open(handle) -> 0|1
_client_socket_send(handle, data_ptr, data_length) -> 0|1
_client_socket_poll(handle, output_ptr, output_length_ptr) -> event
```

The JavaScript factory in `client/host/socket_runtime.mjs` is
`bindSocketRuntime(runtime, { wake, hostnameMismatch, WebSocketConstructor })`.
It checks the generated runtime and complete `HEAPU8` view, marshals URL and
payload spans through `_malloc`/`_free`, copies a dequeued message out of Wasm
memory, then frees the transferred payload pointer. Its public `poll()` returns
`{ type, bytes }` or `null`; event values are `message: 1`, `open: 2`,
`error: 3`, and `close: 4`.

The C++ host creates no loading/error DOM and never guesses a replacement UI.
When the requested URL hostname differs from the constructed socket's URL
hostname it calls the required `hostnameMismatch(requestedUrl, actualUrl)`
callback. The caller owns the original application's error effects boundary.
The `wake` callback is invoked after each event has been appended to the queue.
Both callbacks are required by the factory and the underlying open export.

For a message, the host allocates a Wasm payload immediately on receipt and
copies the raw `ArrayBuffer` bytes before waking the caller. `poll()` removes
the event and transfers that allocation to the JavaScript factory, which copies
and frees it. `dispose()` frees every still-queued payload before closing and
nulling the slot. No payload survives a disposed socket.
Empty messages retain the original `_malloc(0)` receipt call and still enqueue
a message event. An empty poll leaves both output words untouched. The factory
copies output words using `DataView`; no public `HEAPU32` export is required.

Callers must dispose their handles before `unbind()`, which restores the
previous host callbacks and constructor. It is not an implicit socket close,
reconnect, or runtime reset operation. Invalid memory spans are rejected before
dequeueing or passing a view to the browser; these checked API boundaries are
additional adapter validation, not new discovery or transport policy.

## Local Semantic Test

Run the configuration-specific test:

```sh
node --test tests/client/socket-runtime.test.mjs
```

The test builds temporary diagnostic and release browser candidates when
`CLIENT_BROWSER_DIAGNOSTIC_DIRECTORY` and `CLIENT_BROWSER_RELEASE_DIRECTORY` are
not supplied. The semantic runner can supply existing candidate directories
instead to avoid redundant builds.

The test injects a fake WebSocket constructor, so it never opens a network
connection. It checks:

- first handle `0` and first-null slot reuse;
- exact `open -> message -> error -> close` queue values and queue-before-wake;
- binaryType `arraybuffer`, byte-for-byte payload transfer, and no text codec;
- allocation on receipt, including empty messages, and independent poll copies;
- send rejection before open and caught send errors while open;
- exact subarray/DataView byte spans and empty sends;
- explicit hostname mismatch values with no DOM side effect;
- exactly-once disposal of all queued ownership, including zero pointers;
- disabled callbacks after disposal and restored callbacks after unbinding;
- checked input/output spans without discarding the queued event;
- empty polls that preserve existing output words.

On December 28, 2026, a preliminary minimal generated Emscripten module passed
the focused suite. The subsequent complete subsystem browser candidates also
passed independently: socket cases `2/2`, plus discovery parser cases `8/8`,
with no failed or skipped tests:

```sh
CLIENT_BROWSER_DIAGNOSTIC_DIRECTORY=/private/tmp/florr-client-home-session-diagnostic-20261228 \
CLIENT_BROWSER_RELEASE_DIRECTORY=/private/tmp/florr-client-home-session-release-20261228 \
node --test tests/client/socket-runtime.test.mjs tests/client/discovery-catalog.test.mjs
```

The retained full-candidate artifact identities were:

| Configuration | Artifact | SHA-256 |
| --- | --- | --- |
| diagnostic | `client.mjs` | `ded39b8d09fc5b1bc1ffba806a440067bb75c94530ef7ddb37bbfc12c5f04924` |
| diagnostic | `client.wasm` | `67cd39e84597b8f4fb17c99b4f3db059c45d40efd47319bab8784b5c4d9104e1` |
| release | `client.mjs` | `cd1708f9cec36372190a88781d2fc9d649964eb868d66010feeb18474964d06d` |
| release | `client.wasm` | `ab0c1241cab8d4a3d47849381a9ae91e42759754ea09b06d477d388724b95616` |

Both candidates package the byte-identical `socket-runtime.mjs` bridge,
SHA-256 `55fed8d69071cbb3bdc7ea4f299ab25f7b6a36ee759e3ab510e513b2b7be0d3b`.
The restored C++ host source SHA-256 is
`3782b3128336a472ff9fa57c59015f9c481d60eecc0fe4a61d0e2f87d97399af`.

This test is intentionally local and does not establish server account
authorization or a production transport route. A browser localhost fixture can
be added later without changing the raw-byte contract.
