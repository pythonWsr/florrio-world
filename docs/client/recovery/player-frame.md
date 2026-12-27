# Player Byte Internal Frame Comparison

This is bounded runtime evidence for the frozen
`52618caec8c835bda88ce34c17aa6214ef3f7f84` client, not complete P2 acceptance.
It assigns no gameplay name to player sparse field 7.

## Original Path

`tools/client/recovery/player-frame-probe.mjs` independently encodes raw
world packets and invokes the original `f1568` decoder. The original
80,007-byte `f2242` body remains byte-identical. Its seven direct calls to
`f870` are observed through a read-only prefix and suffix added to `f870`,
with a separately allocated bounded capture buffer. Original instructions
and all unrelated sections remain intact.

The capture records the real call arguments, drawing context, scale, RGB,
pre/post world position and exact command-buffer begin/end range. Only
commands inside that invocation's range are decoded. The observer does not
read the player byte and then call the original renderer.

The original experiment has explicit internal preconditions:

- Native world/map/view objects bind the seven source-bound references.
- The active minimap handle and original `pyramid` map identifier are set.
- A fixed original millisecond clock and an 800 by 600 viewport are supplied.
- Original Ubuntu-B.ttf Chromium widths are provided for `Pyramid` at 14px
  and `?` at 24px; unexpected text requests fail.
- The optional TextMetrics descent extension follows its original fallback.

These inputs do not establish application startup, browser input reachability,
natural entity reference registration, or a complete minimap implementation.

## Candidate Contract

`player_frame_render(descriptor, rgb)` in `client/render/player_byte.cpp`
implements the bounded seven-consumer selection path. The descriptor extends
the isolated renderer layout with a session pointer at byte 8. The session
points to a world using the recovered collection, handle, selected-reference
and entity layouts.

The candidate independently decodes each field group through
`player_byte_decode_sparse`, follows its own pointers and loads its own
`component+16` before calling its own renderer. No original Wasm or commands
are invoked or replayed by the candidate.

The outer original `f2242` context, scale, RGB and resolved world position are
explicit environmental inputs to this bounded candidate. Transform readiness
is set after supplying that resolved position. This does not reconstruct
the wider `f452/f2548` root/view/list-binding transform or whole minimap.
The fixture contains one active map and uses the first collection, group and
selected object, matching the examined local consumers rather than general
multi-map frame control flow.
The selected-array contract is bounded to 4,096 entities; exceeding it traps.
The command buffer remains bounded to 1 MiB.

The experiment checks all 256 raw bytes on all seven routes, first-five-path
duplicate suppression, local count/null/bit/generation guards, absent updates
and frames without a packet.

## Native Lifecycle

The original decoder executes real entity deletion and recreation, rather
than feeding a constructed pointer to the component free pool:

- Deleting handle 32769 clears `E+68` and changes its stored handle to 1.
- Recreating handle 65537 reuses the same entity slot and player component.
- An update omitting field 7 leaves its reinitialized byte at zero.
- A later field-7 update stores 10 and retains it through an unrelated packet.
- Old-generation handle references no longer render the replacement.

The externally supplied selected-object references are deliberately also
observed stale. The original last two paths lack the component-null guard and
still call `f870` with byte zero through the null component after deletion.
That observation is retained in the original report, not silently removed.
It is excluded from candidate equivalence: the safe bounded candidate
requires external selected references to be detached before rendering a
removed entity. Harness-applied candidate removal/recreation is not a
candidate packet-level entity lifecycle implementation.

## Verification

```sh
node --test tests/client/player-frame.test.mjs
node tools/client/recovery/player-frame-probe.mjs \
  --candidate build/client/post-review-diagnostic-20261227 \
  --out reports/local/client/player-frame-post-review-diagnostic-20261227
node tools/client/recovery/player-frame-probe.mjs \
  --candidate build/client/post-review-release-20261227 \
  --out reports/local/client/player-frame-post-review-release-20261227
```

Output directories must be new. The report binds the frozen original Wasm
and JS, original function bodies, preserved sections, exact instrumentation,
driver/dependency hashes, runtime environment, case order, field groups and
complete packet envelopes. Tests require independent-process byte stability,
reject identity/packet mutations, and verify byte/context/scale/RGB/position
changes produce output differences.

The post-review reports contain 1,792 byte frames, 63 local guard cases and
1,901 supported candidate frame comparisons per configuration, with zero
differences. Two original stale-selected-reference observations remain
outside the supported candidate contract as described above.

Diagnostic candidate SHA-256:
`99a07b633622998a07cbc3479a1c815432b9f108d7f62fc0ef09bfed94db30bd`.
Release candidate SHA-256:
`cc795e0fb3e6f6cf635da64413472813e9a83f923a2e6df1cc93abee48a52fe7`.

Other post-review evidence remains separate:

| Report Directory Under `reports/local/client/` | Compared Per Configuration |
| --- | ---: |
| `player-render-post-review-diagnostic-20261227` and release counterpart | 3,182 isolated renderer cases |
| `player-decode-post-review-diagnostic-20261227` and release counterpart | 524 field, 363 reader, 1,048 explicit bridge cases |
| `native-path-post-review-20261227` | 128 total path comparisons across two configurations and two flattening modes |
| `native-path-boundaries-post-review-20261227` | 172 total boundary comparisons across two configurations and two flattening modes |

The native-path suite has three byte-identical original runs and 32 input
paths, plus a separate 43-case boundary corpus. Its tested bounded scope is
separate from this frame selector and does not establish general stroke or
raster equivalence. `native-path-known-gap-post-review-20261227` deliberately
retains the four near-collinear comparisons with three field differences
each; see [native-path.md](native-path.md).

Natural self/other/followed viewpoint lifecycle, whole-client startup,
complete frame commands, original JS interpretation and rendered pixels
remain outside this evidence.
