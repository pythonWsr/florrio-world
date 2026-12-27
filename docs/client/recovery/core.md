# Independently Compiled Client Subsystems

This is a C++20 subsystem build for frozen client
`52618caec8c835bda88ce34c17aa6214ef3f7f84`, not a complete client replacement.
Its build, runtime and tests do not read the historical planning directory.
The original Wasm is read only by the observation and differential-test tools,
never linked into or invoked by the candidate.

## Current Scope

| Area | Implemented and tested | Not accepted |
| --- | --- | --- |
| Host/build foundation | Pinned Emscripten build; fixed memory/table; allocation/free; an unchanged-JS-host string roundtrip; callback-table invocation and invalidated-entry trap | Complete original startup, all imports/exports, allocator equivalence and complete callback lifecycle |
| Numeric foundation | Independent rounding helper; explicit wrapped i64 arithmetic; strict floating-point compile flags; original/candidate bit comparison for XP powers | Complete original numeric library and full-domain libm equivalence |
| Experience | Original f2544 isolated state update, exact i64 totals/remainders, level thresholds and cap | All callers/consumers, natural browser flow, write-order observation and pilot acceptance |
| Web arrival | Original f1558 Web progress scalar, compared against actual original render-state updates | Entity decoder/rendering, pixels, deletion/reuse, arbitrary hidden/prior state and complete environment matrix |

Build manifests deliberately use `maturity: "subsystem-only"`. The presence of a
symbol mapping or a passing differential trace is not complete-function or
complete-client acceptance. In particular, f1558 is only partially mapped.

## Build

Install the toolchain specified by `client/toolchain-lock.json`, including its
Emscripten runtime cache. The build checks compiler executable hashes and
version. It defaults to `EM_FROZEN_CACHE=1`, so an unpopulated runtime cache
fails instead of silently changing the local toolchain.

```sh
node tools/client/recovery/build.mjs --config diagnostic --out build/client/cpp-diagnostic
node tools/client/recovery/build.mjs --config release --out build/client/cpp-release
```

Output directories must be new. Each build emits `client.wasm`, `manifest.json`,
`symbols.json`, `build.log`, and the CMake build directory. The manifest records
source files, compiler/system-header dependencies, linked runtime archives and
objects, build-driver/compiler hashes, imports/exports, and final Wasm identity.
Source/build paths in debug information are normalized; the test suite checks
both configurations produce identical Wasm bytes in different output directories.
It also copies only `client/` and the build driver into a fresh temporary root,
builds both configurations without any original/client-reference, server,
protocol or historical-plan tree, and requires byte-identical output.

The compiler uses no fast math, contraction or reassociation. Memory is fixed
at 4096 pages and the function table at 18302 slots. After compilation, only the
new module's table name and table min/max metadata are adapted to the unchanged
host's `yg`/18302 ABI. Candidate code and data are not rewritten.

The allocator is the pinned Emscripten dlmalloc. Its successful smoke tests do
not prove equivalence with the original allocator.

## ABI And Configurations

Both configurations export:

- `Nf`, `yg`, `Of`, `Qf`, `Pf`: memory, table, subsystem reset, allocation, free.
- `experience_update(i64)` and `experience_state()`: XP update and typed state.
- `web_arrival_step(f32, f32, u32, u32)`: progress, elapsed milliseconds,
  style-visible flag and arriving flag, returning f32 progress.

`Of` initializes the implemented XP state only; it is not an implementation of
the original full constructor sequence.

Diagnostic builds additionally export `experience_reset`, `experience_cost`,
`numeric_round`, `numeric_power`, `abi_format_year`, `abi_callback` and
`abi_identity`. Only this configuration imports the unchanged host's `a.Ha`
strftime binding for the string roundtrip. Release builds have none of these
diagnostic exports and no imports. Tests exercise both configurations.

The XP state is 24 bytes: signed i64 total at byte 0, u32 displayed level at byte
8, and signed i64 remainder at byte 16. The external diagnostic controller may
reset this candidate-owned state through the documented layout; no original
memory address is embedded in the candidate.

## Verification

```sh
node --test tests/client/core.test.mjs tests/client/experience.test.mjs \
  tests/client/world-probe.test.mjs tests/client/web-arrival.test.mjs
```

The default test path builds fresh diagnostic/release modules. Existing build
directories can be selected for core/XP tests with
`CLIENT_DIAGNOSTIC_DIRECTORY` and `CLIENT_RELEASE_DIRECTORY`; the Web test
always builds fresh modules.

The core tests check fixed memory/table limits, UTF-8 bytes, allocation/free,
the entire unchanged original JS in an external minimal host, actual
JS-Wasm-JS strftime, callback invocation/release, rounding bits, and XP powers.
They also check that an original f2544 call changes no memory outside the
three recovered state fields and invokes no host import.

The XP suite compares both configurations against the original for 822
ordered events, including 398 threshold boundaries, reset/equality/cap paths,
continuous state and signed-i64 limits. Another 512 fixed-seed arbitrary prior
state cases cover signed totals/remainders and levels 1 through 200. These
tests observe final state, not internal write order.

The XP post-review differential reports are
`reports/local/client/experience-post-review-diagnostic-20261227` and
`experience-post-review-release-20261227`, each with 822 matching events and
no first difference. They use the separately retained three-run stable
baseline `experience-unified-original-20261227`. Their current candidate
identities are diagnostic SHA-256
`99a07b633622998a07cbc3479a1c815432b9f108d7f62fc0ef09bfed94db30bd` and
release SHA-256
`cc795e0fb3e6f6cf635da64413472813e9a83f923a2e6df1cc93abee48a52fe7`.

The Web suite compares f32 state bits for 4320 original frames per
configuration. Original full/sparse records install Web values 0, 1 and 3,
with arrival on/off and six frame schedules. The original renderer executes
and its native command bytes are preserved, but candidate rendering, original
JS interpretation and pixel equivalence are not claimed.

The external original runners add observation exports only and verify all
other Wasm section payloads are unchanged. Original-host subsystem preconditions
and incomplete evidence are recorded in their reports rather than hidden.

## Player Byte Native Rendering

`client/render/player_byte.cpp` independently implements the command-generation
behavior of original f870 for the bounded context/transform states below. This
does not assign a gameplay name to sparse field 7, prove its complete consumer
closure, or accept P2.

Both configurations export:

- `player_byte_render(descriptor, transform, value, rgb)`: four u32 addresses
  or values, with the original `void(i32,i32,i32,i32)` calling convention.
- `player_render_reset()`: clear the candidate-owned command count.
- `player_render_commands()` and `player_render_command_bytes()`: obtain the
  original-format native command bytes.
- `player_render_set_clock(f64)`: set the subsystem millisecond clock.

The descriptor contains a pointer to a context-pointer holder at byte 0 and
a pointer to an f32 scale at byte 4. The drawing context retains the native
affine/cache layout, color filters and command context id at byte 228.
Transforms retain ready at byte 352 and f64 world coordinates at bytes 360
and 368. An unready transform resolves its local scalar interpolation and
optional linked-parent position. Dynamic root/view offsets and list binding
are explicitly unsupported and trap instead of silently producing a result.
The command buffer is bounded to 1 MiB; growth and original allocator
equivalence are outside this implementation.

Each ordinary call emits the original 88-byte sequence: begin path, arc,
fill color, fill, then a second begin/arc/color/fill. A changed dirty affine
matrix adds the original 29-byte matrix command. The original grayscale and
tint operations, cached matrix comparison, color-cache writes, f32 coordinate
conversion, and u8 masking are preserved. Byte values 9 and 10 choose the
two observed semicircles; all other u8 values choose the observed full circle.
Outer radius uses the exact original f64 constant
`0x1.cccccccccccccp+1` divided by the promoted scale before f32 conversion;
inner radius divides f32 `3.0f` by the f32 scale.

```sh
node --test tests/client/player-render.test.mjs
node tools/client/recovery/player-render-probe.mjs \
  --out build/client/player-render-original
node tools/client/recovery/player-render-probe.mjs \
  --candidate build/client/cpp-diagnostic \
  --out build/client/player-render-diagnostic
```

The probe adds only an export of actual original f870, verifies every
non-export section is unchanged, and binds its 468-byte body at original
file offset 630400 to SHA-256
`3ba4e3208cc019c87c894ab4b6a0942490e7d69825c764cf5f8388d7dce6fc2f`.
It also records the identities of ten relevant original helpers, original JS,
driver dependencies, Node/V8 and OS. All original imports throw; successful
cases require no mocked host call. The original clock is explicitly
initialized and overridden, and native descriptor/context/transform objects
and command-buffer capacity are external subsystem preconditions.

There are 3182 cases per configuration. The main 3072-case matrix covers every
u8, ready/unready positions, three scales and ordinary/composed affine contexts.
Additional cases exercise grayscale/tint boundaries, unaligned RGB,
interpolation/clamp and ready/unready linked parents, signed zero, subnormal,
maximum, infinity and NaN inputs, i32 byte masking, repeated calls, and dirty
cache clearing. Twelve invalid-pointer cases cover out-of-bounds and high-u32
effective-address overflow, including exact trap/output-prefix comparison.
The candidate explicitly range-checks native accesses before pointer addition
to retain the original Wasm effective-address behavior.

Both diagnostic and release compare the complete raw command bytes and
touched transform/color/matrix state. Byte, scale, RGB and coordinate
mutations must produce a difference. Three independent original processes
produce byte-identical reports; malformed raw inputs, unknown options and
report overwrites fail closed.

`reports/local/client/player-render-post-review-diagnostic-20261227` and
the release counterpart rebind all 3,182 cases to the post-review candidate
identities above, with zero differences.

This result remains isolated. A separate bounded
`f1568 -> f2242 -> f870` internal frame comparison is now described in
[player-frame.md](player-frame.md); it covers seven source-bound consumers,
later frames, local guards and native deletion/reuse with explicit reference
bindings. Natural viewpoint selection, reference registration/retirement,
the wider f452/f2548 mechanisms, complete frame command interpretation in
original JS and rendered pixels remain unverified. The static REA inspection used Evidence
`ev_178576987b27f2d239e8126ab747c1e9b764775257b0937c64c74115f9682ec7`;
the executable original-function traces above are separate runtime evidence.

## Player Byte Field Decoding

`client/net/player_byte_decode.cpp` independently implements the five base
player members and sparse fields 6, 7 and 8. The decoder does not invoke the
original Wasm, translate its instruction stream, or depend on server code.

Both configurations expose:

- `player_byte_decode_prefix(reader, component)`: read varuint to u16 at
  `+12`, varuint to u8 at `+14`, two u8 values at `+15` and `+16`, then
  varuint to u32 at `+20`.
- `player_byte_decode_sparse(reader, component)`: read cumulative field
  deltas encoded as `varuint xor 1`; zero terminates. Fields 6, 7 and 8
  write `+15`, `+16` and `+20`. An unsupported field returns its index
  before consuming its payload. That return boundary is candidate-only.
- `player_byte_reset_fields(component)`: initialize u32 at `+12` to one,
  u8 at `+16` to zero, and u32 at `+20` to zero. Bytes `+17..19` are retained.
- `player_byte_read_u32(reader)`: expose the bounded unsigned reader.

The reader layout is `{data:u32, length:u32, cursor:u32, bitCursor:u32}`.
Nonzero bit state is cleared while advancing the u32 cursor. A byte beyond
the logical length yields zero without advancing. Varuint reads at most
five bytes; fifth-byte high bits truncate with u32 arithmetic. Data/cursor
addition wraps as the original u32 operation does, while effective-address
range checks preserve Wasm out-of-bounds behavior. Unaligned component and
reader fields use packed volatile accesses.

```sh
node --test tests/client/player-byte-decode.test.mjs
node tools/client/recovery/player-byte-decode-probe.mjs \
  --candidate build/client/cpp-diagnostic-player-bridge \
  --out reports/client-recovery/player-byte-decode-diagnostic
```

The original probe supplies real full and sparse records to unchanged
`f1568` in a constructed original world. Two independent records per packet
exercise neighboring bytes, following varuint and following-entity sentinels.
There are 524 field cases: every u8 in both record forms, omitted field 7,
an empty sparse list, nine varuint boundaries, and one controlled native
free-pointer-pool intake. The last case observes `f650` consume the supplied
pooled pointer and clear `+16`; it does not execute entity deletion.
An already installed component retains its fields.

Packet reader state is observed directly after `f1568` returns, before any
render call. Existing export `zg` is original `f6870`, whose four-byte body
`0023000b` only returns global 0. Its body starts at original byte 4887242,
SHA-256
`32f856496c21bbfeff773972a552ed1c9a8fbc44c7378fb1a330a907c9aa4666`.
The probe asserts the original `f1568` 48-byte allocation instruction prefix
`230041306b22032400`, the restored stack pointer, and reader offsets
`0/4/8/12`. It then reads the completed frame without an intervening
stack-writing Wasm call. All 523 packet cases have the expected packet
length, byte cursor `length-1` and zero bit cursor. Per-field-group
consumption remains an inference from the independently decoded following
record and known field-group byte length, not a direct internal cursor trace.

Another 363 cases execute original `f1234`, with only an observation export
added and all host imports forbidden. The probe inverts its final zigzag
bijection to recover the unchanged unsigned reader result. They cover
varuint and overlong byte boundaries, all truncation lengths, bit alignment,
u32 cursor/data wrapping and a trap after the first successful byte.

`reports/local/client/player-decode-post-review-diagnostic-20261227` and
the release counterpart rebind 524 field cases, 363 reader cases and 1,048
explicit observer bridges to the same post-review builds, with zero
differences. These bridge cases remain separate from the actual bounded
frame traversal in [player-frame.md](player-frame.md).
Its 722-byte body starts at original byte 947782, SHA-256
`b9451dd22216492a7c84b889d3a7394e96690cc24c2b7095900aefa5001ef3cc`.

Each field case also has ready and unready explicit observer bridges:
JavaScript reads the original decoder's resulting `player+16` and calls
actual `f870` on externally prepared renderer objects. The candidate
independently consumes its field group, reads its own resulting byte and
calls its own renderer. Both configurations compare 1048 bridge cases'
complete command bytes and touched transform/color/matrix state. This
connects the two bounded implementations, but is explicitly not the natural
`f2242` frame route or a pixel comparison.

Decoder tests include byte/state mutation detection, original identity
tampering, unsupported-field payload retention, three byte-identical original
processes, and fail-closed CLI parsing/report overwrite handling. Reports
bind original body/section identities and renderer-driver dependencies.
Optional flag-2 sections, other sparse fields, complete world envelopes,
natural frame selection, all aliases and full lifecycle remain incomplete;
P2 is not accepted.
