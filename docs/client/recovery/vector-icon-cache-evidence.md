# Vector Icon Cache And SVG Evidence

## Identity And Scope

- Original Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Original JavaScript: `reference/52618cae/client.js`, SHA-256
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- `f410` (`f_uo`) parses SVG path text; `f382` (`f_sn`) materializes its
  typed path; `f385` (`f_vn`) emits a fill command; `f787` (`f_hda`) selects
  and rasterizes the vector cache.
- `tools/client/recovery/vector-icon-cache-probe.mjs` appends only test
  exports `410`, `382`, `385`, and `787`. Section hashes for code and data
  remain unchanged. The probe is evidence tooling only; candidate code does
  not use original heap addresses.

## SVG Path Recovery

The extraction tool runs every embedded toolbar SVG through the original
`f410 -> f382` path and records the resulting typed commands:

| Resource | Source bytes | Commands | Normalized command bytes SHA-256 |
| --- | ---: | ---: | --- |
| Craft | 593 | 54 | `410817940aa10deb0df23522f906b6b546c76ecc817c571abf3e15c34f849787` |
| Talent | 996 | 37 | `fa2fc551dd2bf7991dd49822c47b36bf303ac7e209789a87b867b0dc17fd651b` |
| Inventory | 2092 | 78 | `34dea6ba035b8456f6a56f4c66d603323a7b547aca3aa6bab2a57ad8a3472897` |
| Account/Login | 335 | 18 | `c8ed8d787f031b80fbf119d8cd2756e047768d91180f1584c18bc2b2fc896cee` |
| Achievements | 639 | 59 | `85fafc359c0ae2961d0d0665f805e7effb173379817451999578505bfcc9223f` |
| Guild | 205 | 26 | `d329654c832c7ed0fe77728b2e6cf9b2fc9bb70e43a59013fea9c69fe21a0f70` |
| Mob Gallery fragment | 62 | 18 | `324162dc437d38322160b8d159b1126907de7a911a5d96dedac8d07ed386fad4` |
| Shop | 410 | 13 | `6d8183f4a41f613e84553b7ce07460af879ddb45da083a0cd14d7b646487e408` |
| Changelog | 1848 | 83 | `ab4b11daaecaa0a756317921d23820dad06a25c620274a684aab33fe84a5b410` |
| QQ | 522 | 21 | `d773db389a14643261bfa55ed382b072c77c1ca7bbc7104234f7eb03a62a2059` |

Total normalized commands: **407**. The generated candidate source is
`client/ui/home_icon_paths.cpp`; it stores only typed `move`, `line`,
`quadratic`, `cubic`, and `close` commands with binary32-preserving hexfloat
constants. `client/render/vector_icon_path.cpp` emits these commands through
`CanvasCommands`; it does not parse SVG or refer to linear-memory offsets.

The original `f385` fill observation emits rule byte `1` for these paths. In
the frozen JavaScript bridge, opcode 10 interprets byte 1 as `nonzero`.
Candidate `FillRule` numeric mapping must preserve that host contract.

## Cache Selection

The decompile locators are `f787` at line 159614,
`f410` at line 102170, `f382` at line 98673, and `f385` at line
99364 of `/private/tmp/florr-client-52618cae.dcmp` (SHA-256
`1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`).
`f787` occupies WAT lines 220826-222654 in the matching WAT (SHA-256
`0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`).
WAT constants, selects, and operation order take precedence over decompile
expression formatting.

For a requested transform, `f787`:

1. Treats bounds as the fixed 512 by 512 SVG box. It skips drawing when either
   extent times requested density is below `0.5`.
2. Computes density as the maximum absolute coefficient among the combined
   2x2 linear transform. With composition enabled, this uses the vector-cache
   parent matrix; it is separate from the later Canvas context flush matrix.
   In the original evidence layout these begin at bytes 80 and 104,
   respectively. The candidate takes a separately named density-parent
   affine input and does not encode those positions. Its composition keeps
   the zeroed parent translations and WAT's product-add before translation
   addition; `std::max` would not preserve the select sequence for NaNs.
3. Filters entries by grayscale key and density window
   `[float(requested * 0.8333), float(requested * 1.4286)]`.
4. Ranks an entry as:
   - `0`: entry density below requested;
   - `1`: above `requested * 1.1`;
   - `2`: requested <= entry <= `requested * 1.1`.
   Higher rank wins; equal rank chooses the largest density.
5. Creates a new raster at `float(requested * 1.1)`. Dimensions are
   `ceil(512 * density)` with the original signed-int saturation behavior,
   then clamped to at least 1.

The candidate helper in `client/render/vector_icon_cache.cpp` preserves these
rules while exposing surface creation and release as typed callbacks. It does
not claim ownership of the shared global LRU list, usage clock, SVG fill, or
cropped draw stage. Those remain explicit integration work.

## Surface Lifecycle

Observed original ownership is separate from density ranking:

- Bounds drift above `0.01`, or a changed renderer-mode key, clears every live
  entry. Bounds reset to `[0, 0, 512, 512]`. Selector `4614591` in the frozen
  JavaScript is exactly `() => false`; the original positive-result latch
  does not turn a false result into true.
- Each cached entry contains an owned surface, width/height, usage time,
  density, and grayscale key. An entry with surface `-1` is already invalid.
  Before selection, invalid entries are compacted away without releasing
  their already-released surfaces.
- A cache miss constructs a temporary surface context, creates the surface
  through `f446`, clears it with `f442`, saves it, scales/translates to the
  bounds, sets the source fill, materializes the path through `f382`, then
  fills with `f385`. It restores the saved typed context, begins a new path,
  and restores the Canvas state.
- `f532` appends the completed entry, using `f485` to move the surface into
  the new entry. Moving or reallocating the vector rewires the global linked
  surface list and transfers ownership; it is not a clone-and-release cycle.
- `f446` inserts new surfaces into that shared list; ordinary draw refreshes
  the usage time. `f409` emits release and recycles the numeric host handle.
  Cache metadata therefore cannot supply its own independent surface IDs.
- Final drawing saves/restores the local affine, marks its matrix dirty,
  temporarily selects source-over, and cropped-draws source extents
  `512 * cache_density` into destination bounds `[0, 0, 512, 512]`. The local
  affine operations include zero products and signed zero and cannot be
  simplified to a host save/restore if exact nonfinite behavior is required.

The candidate callbacks intentionally let the existing `CanvasCommands`
allocator own numeric handles. Shared-list eviction, timestamp ownership,
and full draw context state are still not implemented by `VectorIconCache`.

## Tint Stage

When tint strength is zero, the original draws the cached surface directly.
Otherwise it creates a temporary full-size surface, uses source-atop
composition, sets alpha to `strength / 255`, and compensates each tint channel
with `min(channel * 255 / strength, 255)`. The helper
`vector_icon_tint` returns those typed values without emitting a draw.

## Validation

Passed:

- `node --test tests/client/home-icon-path-extraction.test.mjs`
- native C++ path emitter test with `-Wall -Wextra -Werror`
- native vector cache test with `-Wall -Wextra -Werror`
- `node tools/client/recovery/import-home-icon-paths.mjs --check`
- original cache probe, including existing-entry ranking, grayscale filtering,
  invalid-entry compaction, raster dimensions, and sub-half-pixel skip.

The persisted original fixture report is
`reports/client/vector-icon-cache/original-selection.json`. Reproduce it
with:

```sh
node tools/client/recovery/vector-icon-cache-probe.mjs \
  --out reports/client/vector-icon-cache/original-selection.json
node tools/client/recovery/import-home-icon-paths.mjs --check
```

Native path emission checks both command fields and independent FNV-1a
fingerprints of the compiled binary32 coordinates. The Node test separately
re-runs the original parser/materializer and compares the generated source,
so a typo in a coordinate or literal conversion cannot pass merely because
the emitter reads the same array.

The current evidence intentionally stops short of a homepage visual
acceptance claim: shared LRU eviction and final cropped/tinted Canvas drawing
still need integration with the home renderer.
