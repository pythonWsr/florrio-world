# Player Sparse Field 7: Bounded Static Consumer Trace

Observed on 2026-12-27, UTC+08:00. This is static evidence, not acceptance of
P2 or a complete pointer/alias analysis. No business name is assigned.

## Identity And Offset Convention

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Original Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Original JS SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Examined WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
- Decimal byte offsets below are zero-based in the original Wasm. Relative
  offsets start at the function body, including its local declarations.
  The binary inventory decoder supplies offsets; selected WAT instructions
  were aligned with the decoded instruction stream and checked for matching
  opcodes, immediates, and function instruction counts.

| Function | Body Start | Body Bytes | Body SHA-256 |
| --- | ---: | ---: | --- |
| `f650` | 423510 | 1020 | `037e4336a971a7069539ff9b24b9d4062cbdd327fa585a630d0ff5f0b73af65d` |
| `f870` | 630400 | 468 | `3ba4e3208cc019c87c894ab4b6a0942490e7d69825c764cf5f8388d7dce6fc2f` |
| `f1568` | 1272462 | 122950 | `a58bf5c85121f1bdac2e7597b2b8a7c72cda965817bb018e0e9779f39cedaff3` |
| `f2242` | 2225443 | 80007 | `1e561a6be5269404f2b6256de03eadb6bc2b12dbd6140dcd52a428d20733946d` |
| `f2372` | 2451024 | 5504 | `a99c1bd38a20ececeda67f29e1e993fac165809008b48927f075e747ef4b76ec` |

## Reader, Initialization And Proven Aliases

Let `E` be the entity pointer and `C = u32(E + 68)`.

- `f650` returns an existing `C` without reinitialization, starting with
  `i32.load offset=68` at relative `5`, absolute `423515`.
- Its installation path stores `C` into `E+68` at `558 / 424068`, and stores
  the entity back-reference into `C+0` at `572 / 424082`.
- The installation path initializes `u8(C+16)=0` at `612 / 424122`, including
  the path that obtains a pointer from the root's existing free-pointer pool.
  It does not establish the complete deletion/reuse lifecycle.
- The same `C` is appended to the root's active pointer array:
  root `+92` array pointer, `+84` count. The element store is at
  `1003 / 424513`; the count update is at `1010 / 424520`.
  The constructor's `f365` calls copy resized pointer arrays, not the
  408-byte component payload. No payload-copy closure is claimed.
- `f2372` calls `f650` and drops its return at `243 / 2451267` and
  `3397 / 2454421`; these sites establish component installation only.
- The full-state branch of `f1568` obtains `C` at `5890 / 1278352` and
  writes one raw byte to `C+16` at `7002 / 1279464`.
- The sparse field-7 branch calls `f650` at `56217 / 1328679`, reads one raw
  byte at `56297 / 1328759`, then stores it at `56304 / 1328766`.
  Both examined byte reads use the existing reader bounds checks and zero
  fallback; neither applies an enum clamp before storing this byte.

## Proven Rendering Consumers

Seven examined `f2242` paths load `u8(C+16)` and pass the loaded value as
argument 2 of the original direct call to `f870`. The corresponding
position argument is obtained from `u32(u32(C+0)+84)`.

| Path | Byte Load Relative / Absolute | `call f870` Relative / Absolute |
| --- | --- | --- |
| 100-slot referenced-entity collection | `37290 / 2262733` | `37334 / 2262777` |
| Referenced handle at object `+12` | `37568 / 2263011` | `37612 / 2263055` |
| Referenced handle at object `+16` | `37796 / 2263239` | `37840 / 2263283` |
| Referenced handle at object `+20` | `38024 / 2263467` | `38068 / 2263511` |
| Referenced handle at object `+24` | `38250 / 2263693` | `38294 / 2263737` |
| Entity referenced by selected object `+12` | `41376 / 2266819` | `41432 / 2266875` |
| Selected object's referenced-entity array | `41479 / 2266922` | `41532 / 2266975` |

The first path requires a non-null collection object, per-slot bit 0 at
`object+2444+index`, a non-null entity at
`object+3568+12*index`, and a non-null entity component `+68`.
The four handle paths require bit 0 at object offsets `204..207`, a handle
of at least 32768, an existing entity chunk, a matching generation
(`(handle ^ entity.handle) <= 32767`), and a non-null component `+68`.
These five paths skip entities already referenced by the selected object's
`+12` pointer or its `+88` array (`+80` count, 12-byte stride).
The last two paths require the selected object and referenced entity to be
non-null; the array path also requires a nonzero count. These are local
guards, not a proof that all enclosing frame/view guards are reachable.

`f870` has the original signature `void(i32, i32, i32, i32)`:

- Argument 0: drawing descriptor. `**arg0` is the drawing context and
  `*(arg0+4)` points to a float32 scale.
- Argument 1: position/transform object. A zero ready byte at `+352` calls
  `f452`; coordinates are loaded as float64 from `+360` and `+368`.
- Argument 2: this field's byte, masked with 255.
- Argument 3: pointer to three RGB bytes.

At `f870` relative `169..214`, absolute `630569..630614`, the masked byte
selects float32 start/end angles:

| Byte | Start | End |
| --- | --- | --- |
| 9 | `0x1.921fb6p+0` | `0x1.2d97c8p+2` |
| 10 | `-0x1.921fb6p+0` | `0x1.921fb6p+0` |
| All other values | 0 | `0x1.921fb6p+2` |

The function emits two original `f404` commands at `218 / 630618` and
`405 / 630805`, using those same angles and radii `3.6/scale` and `3/scale`.
It fills the first path with black and the second with the supplied RGB.
`f404` emits command byte 31; original `reference/52618cae/client.js:9`
decodes command 31 as `CanvasRenderingContext2D.arc(...)`. This establishes
a concrete rendering influence of the field, without naming its gameplay
meaning or asserting an observed pixel result.

## Value Flow Follow-Up

The complete internal-function stack/local graph in
[`value-flow-observation.json`](value-flow-observation.json) replaces the earlier
nearby-local heuristic for this bounded query. Reproduce the scan with:

```sh
node tools/client/recovery/player-byte-source-scan.mjs --flow reports/local/client/value-flow-final-20261227
```

It verifies the flow identity/content digest and scans 8,388 structurally
reachable memory loads whose declared range overlaps offset 16. The seven
`f2242` byte loads above each have exactly one opaque address frontier: the
corresponding original `i32.load offset=68`. Their seven `call f870` argument-2
traces each end at the expected `i32.load8_u offset=16`, including paths crossing
basic blocks and locals.

One mixed-frontier result is deliberately excluded: `f6998`, relative `1980`,
absolute `4904856`, reads four bytes at offset 16. Its address dependency graph
contains `i32.load offset=68` at `1594 / 4904470` and `1845 / 4904721`, plus
13 other opaque frontiers. Original WAT shows that its base local is
`global0-1536`, its `+68` value is a hash-map array, and the access uses
`array+index*32`. Matching layout constants therefore do not establish an
entity component or a field-7 consumer.

This scan has a full internal-function denominator but not a complete alias
denominator. It stops at opaque loads/calls, does not follow escaped parameters
or heap copies, and cannot exclude additional consumers through allocation,
interprocedural or lifecycle relationships.

## Remaining Work

The scan covered direct `E+68` loads, nearby local aliases, the two direct
callers of `f650`, and the seven paths above. It is not a whole-program
proof over wider overlapping loads, pointer arithmetic, bulk copies,
indirect calls, escaped pointers, host reads, or pooled-object lifetimes.
No absence of other consumers, dead-field claim, or all-alias closure is
implied.

## Bounded Runtime Follow-Up

The original-only `f870` experiment is now implemented in
`tools/client/recovery/player-render-probe.mjs`. It compares all 256 byte
values, ready/unready positions and scale/matrix combinations, then color,
numeric, interpolation, repeat and trap boundaries: 3182 cases. Both
independent C++ configurations match the complete command bytes and touched
state, without any original host import. This is an isolated-function
experiment on externally supplied native objects, not a natural frame.

`tools/client/recovery/player-byte-decode-probe.mjs` now compares a separate
independent C++ decoder against actual original `f1568`: 524 field cases
including full base records, sparse 6/7/8, absence retention and controlled
pooled-pointer intake. It also compares 363 reader cases against original
`f1234`. Existing `zg/f6870` observes the unchanged packet-reader stack
frame after each consume call, before rendering. The report separately
labels direct packet-cursor observation and inferred per-field-group
consumption from the following-record sentinel.

For 1048 explicit observer-bridge cases, original and candidate each
consume their own input, read their own resulting `+16`, and invoke their
own bounded `f870` renderer. Complete commands and touched state match in
both configurations. JavaScript deliberately supplies this bridge; neither
report claims that `f2242` naturally reaches these calls.

The separate `tools/client/recovery/player-frame-probe.mjs` now executes
`f1568 -> f2242 -> f870` through all seven source-bound paths above. Original
`f2242` instructions remain unchanged. A read-only prefix/suffix on `f870`
copies each actual call's arguments and exact command range, preventing other
arcs emitted by the minimap from being counted as field-7 consumers.

There are 1,792 byte frames, 63 guard frames, later/absent-packet frames and
actual native deletion/reuse observations. Both independent C++ builds match
1,901 supported frame-selection cases. The candidate reads its own decoded
component byte through its own reference graph; it does not receive a
JavaScript bridge from the byte to its renderer argument. The outer minimap's
drawing context, scale, RGB and resolved position are explicit inputs.

Native deletion clears the component pointer and marks the old generation.
Recreation of handle 65537 reuses the native slot and player component, resets
the byte to zero, then accepts a new field-7 update. Stale selected-object
references are a recorded boundary: unlike the first five paths, the last two
do not test a null component before calling the original renderer. The
candidate's safe bounded contract instead requires those external references
to be detached on removal. This is not proof of natural reference retirement.

Self/other/followed viewpoint selection, natural reference registration and
retirement, optional player sections, other sparse fields, wider aliases,
complete minimap output and pixels remain unimplemented or unproven. The
isolated, observer-bridge and internal-frame results do not complete P2.
See [player-frame.md](player-frame.md) for reproduction, final report paths
and the precise supported contract, and [core.md](core.md) for decoder details.
The current `*-post-review-*-20261227` renderer, decoder and frame reports
bind the same diagnostic/release candidate identities recorded there and
all retain zero differences in their supported bounded cases.
