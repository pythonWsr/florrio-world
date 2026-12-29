# Canvas Element And Image Commands

This slice adds named command emitters only. It does not install a host,
create a new interpreter, start the application, or select the production
client.

## Source Identity

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JavaScript: `reference/52618cae/client.js`, SHA-256
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Decoded WAT SHA-256:
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
  The retained copy is `reference/52618cae/evidence/protocol/new.wat.gz`.
- `wasm-decompile` text SHA-256:
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- Existing REA artifact identity evidence:
  `ev_aed4149e93546e02b726159be70036f5d5b7382aa3af8838f47226d8a71048d2`,
  summarized in
  `reference/52618cae/evidence/client-update/rea-wasm-summary.json`.

The observations below come from static WAT, decompiled text, and the
original JavaScript. No frozen application execution was performed for this
slice. WAT and decompiled text are decoded representations, not original
source.

## Element Surfaces

Original function 2251 (`f_phc`, decompiled lines 385310-385390; WAT lines
1009849-1010091) takes an element ID and alpha byte. It obtains a handle
from the same LIFO free list and counter as the ordinary offscreen surface
allocator, function 1301. Its exact command payload is:

| Field | Encoding |
| --- | --- |
| Opcode | byte `53` |
| Surface handle | little-endian `u32` |
| Element ID | UTF-8 bytes followed by one zero byte |
| Alpha | one byte |

The existing `CanvasCommands` allocator reserves handle zero and starts
automatically allocated surfaces at one. The new
`create_surface_from_element(element_id, alpha)` preserves that existing
candidate convention and shares the ordinary surface allocator and release
pool. Its caller must use the returned handle. This slice does not establish
that the original application's root surface is handle zero and does not add
an explicit-ID bypass.

Original `Hd`, `client.js` line 15, handles opcode 53 synchronously:
`document.getElementById(elementId)` must find an element or the host throws
`CanvasAllocFromElement: bad id ` plus that ID. It stores the result of
`getContext("2d", {alpha: !!alphaByte, willReadFrequently: false})` in the
surface table. Unlike opcode zero, this branch installs no
context-lost/context-restored handlers. The command emitter does not perform
the DOM lookup or manufacture any additional surface.

## Image Loading

Original function 2493 (`f_xqc`, decompiled lines 445591-445765; WAT lines
1221485-1222010) creates an image object and obtains an image handle from a
separate LIFO free list and counter. A `static/` source prefix causes the
original object constructor to look up embedded file bytes. Other sources
carry a zero-length payload. The exact emitted command is:

| Field | Encoding |
| --- | --- |
| Opcode | byte `71` |
| Image handle | little-endian `u32` |
| Source | UTF-8 bytes followed by one zero byte |
| Embedded byte length | little-endian `u32` |
| Embedded bytes | exactly that many bytes, with no terminator |

`load_image(source, embedded_bytes)` accepts already-resolved embedded bytes,
copies them into the owned command stream, and returns an opaque image
handle. It does not copy the original image object's bookkeeping or resource
lookup, and it does not fetch anything. Source and element-ID strings must
not contain embedded zero bytes; invalid strings trap instead of corrupting
the following command. Binary payloads may contain any byte, including zero.
Image handles are independent of surface handles and use the existing
`release_image` free pool. `clear()` preserves both allocators; `reset()`
resets them together with the command and resource state.

The original opcode-71 consumer in `client.js` lines 18-19 first reads the
entire payload, creates an `Image`, installs handlers, assigns `src`, and
stores the image in its image table. A `static/` source becomes a Blob URL:
payload byte 60 (`<`) selects `image/svg+xml`; all other first bytes select
`application/octet-binary`. A non-`static/` source is assigned directly to
`src`, although the declared payload is still consumed.

Completion is asynchronous. The original `onload` first calls `Ya()`, then
evaluates the original guard `wa[Ab] == r` before calling
`uc(Ab, r.width, r.height)`. `Ab` is a switch-scoped lexical binding, but
`r` is a function-scoped `var`: callbacks installed by multiple opcode-71
commands in one `Hd` invocation share that `r` slot. Consequently, the host
must not rewrite the code into independent per-image closures. The guard
usually rejects a released/replaced image, and also rejects an earlier image
when a later opcode-71 command in the same flush has replaced the shared
`r`. This is a static JavaScript scope observation, not a claim that the
original application emits such a batch. The command emitter neither
reports readiness nor invokes the callback. `onerror` only logs
`Failed to load image ` plus the source; it does not call `uc`.

Original opcode 72 revokes a `blob:` URL, clears both handlers, and nulls the
image-table entry. Original function 2494 and the existing
`release_image` emitter return the image handle to the image free pool.
Correct host integration must preserve that ordering and the original guard;
the C++ command tests alone do not establish browser load/error behavior.

## Command Boundary

Original `Hd` constructs a `DataView(P.buffer, pointer, byteLength)`.
Its embedded-byte view also addresses `P.buffer` directly. A synchronous
zero-copy bridge must therefore bind `P` and `X` to the complete current
Emscripten heap and pass the command pointer and length to `Hd`. Passing a
nonzero-offset `HEAPU8.subarray` while calling `Hd(0, length)` is not
equivalent.

The stream must remain alive until synchronous consumption returns. The host
has constructed its Blob before the image callback can occur; future image
completion uses the stored `Image` and semantic callback, not the candidate's
command-buffer address. Per-frame clearing must use `clear()`, not
`reset()`, so live surface/image handles are not reallocated.

## Verification

`tests/client/canvas-command-core.test.cpp` verifies exact opcode 53 and 71
bytes, UTF-8 preservation, zero-length strings/payloads, little-endian length,
opaque binary bytes including zero, caller-buffer copying, following-command
alignment, the shared surface allocator, independent image allocation,
release/reuse, and clear/reset behavior. It also fills the one-MiB stream
exactly with an image command.

These are candidate command-emission tests. Original-host callback tests and
browser integration are separate from this slice, and no complete homepage
or visual-equivalence claim is made.
