# Home Floating Petals

## Boundary

`client/browser/home_floating_petals.{hpp,cpp}` recovers the homepage's owned
floating-petal collection, weighted descriptor selection, lifecycle, stable
ordering, motion and frame transform. The recovered homepage circle paths in
this module cover types 1, 2, 5, 7, 10 and 12, for rarity 0 through 9.

The explicit browser source list now includes this module.
`home_browser.cpp` owns the collection, renderer factory, shared random engine
and lazy libc++ random device. The collection draws after scrolling grass and
before title, with logical viewport dimensions and the viewport-scaled affine.
It shares the background's initial clock origin and reads installed profile
inventory even when freshness is false. Disposal releases petals and the
random device. This does not establish complete homepage, browser-pixel or
server acceptance. No frozen-client display was changed.

The factory declares exact descriptor coverage. `missing_renderer()` checks the
default descriptor and every eligible nonzero inventory entry. `frame()` returns
false before any state, random-engine, timer or command mutation if coverage is
incomplete. It does not change probabilities, exclude unrecovered descriptors,
draw them as Basic, or silently drop them. A factory that declares support must
return its non-null recovered renderer.

## Inputs And Observations

Original Wasm: `reference/52618cae/client.wasm`.

- SHA-256: `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Navigation: retained WABT 1.0.41 decompile
  `/private/tmp/florr-client-52618cae.dcmp`, function 2238, lines 363374 onward.
- Exact behavior: supplied `index.py` and original instruction bytes.
- The original behavior comparisons below are local WABT and runtime
  observations. A separate REA CLI static inspection is retained at
  `/private/tmp/florr-floating-petals-rea-20261230-v2.json`, Evidence
  `ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.
  It validates the same original with WABT 1.0.42 and decoded WAT SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
  This static inspection did not execute the target; REA MCP remained unavailable.

`home-floating-petals-probe.mjs` appends observation functions and exports without
changing any of the 7,572 original function bodies. It checks every original
body hash and all unaffected sections. The main observer executes three declared
unchanged ranges from function 2238:

| Range | Meaning |
| --- | --- |
| `0x203b16..0x203b20` | Stack prologue |
| `0x203f5b..0x204a9e` | Complete floating-petal generation, sort, update, removal and draw region |
| `0x21619f..0x2161a8` | Stack epilogue and return |

A second observer copies the unchanged two-draw sequence
`0x204144..0x204263` and threshold arithmetic `0x20427f..0x2042af`, with explicit
typed total input and f64 result adapters around them. Source-byte hashes,
instrumented artifact identity, candidate source hashes and controlled fixtures
are retained in each report.

## Recovered Semantics

- The float32 timer begins at zero and subtracts frame delta. Strictly negative
  values spawn, adding 500.0f before sampling. Exact zero does not spawn.
- The collection capacity is 40. At capacity, negative timer debt is consumed
  with repeated float32 additions of 500.0f and no random draws. Generation
  precedes movement and removal, including the full-collection boundary.
- Default Basic/common has weight 5.0f. Profile entries visit types 1..118 and
  rarities 0..9 in that order. Nonzero uint32 counters become individual float32
  weights; total weight separately accumulates their uint32-to-double values.
  The default and an inventory Basic/common entry are not merged.
- Excluded types are 17, 37, 43, 48, 53, 72, 80, 87, 100, 103, 104, 108, 115,
  116 and 118. Type zero is not visited.
- Threshold sampling consumes two shared `std::minstd_rand` draws using
  `ClientRandom::uniform_double(0.0, total)`. Selection uses strict
  `weight > threshold`, subtracts otherwise, and retains Basic/common fallback.
- Exactly four shared float distributions then produce base y, scale, phase and
  initial angle. The full-turn bound is binary32 `0x40c90fdb`.
- Renderers are owned by `std::unique_ptr`, reset with zero after construction,
  and destroyed on removal/reset. The collection uses `std::stable_sort` by
  scale, then x for exactly equal scales; compaction retains survivor order.
- Horizontal movement preserves the original float products followed by double
  division/addition. Removal uses `x >= float(width + 50)`.
- Draw y is `base_y + float(sin(seconds + double(phase)) * 20.0)`. The owned
  float angle advances only after computing this frame's transform. The renderer
  receives delta and unoscillated local position `(x / scale, base_y / scale)`.
- Each renderer is surrounded by Canvas save, trailing path reset and restore.
  Affine multiplication retains the exact f32 addition grouping.
- Basic constructs a white radius-10 object. Its two circles have radii 11.5
  and 8.5, with outer RGB 207 and inner RGB 255 for the fixed homepage context.
  Rarity does not change these two drawn radii.
- Rose constructor slot 321 selects function 4809. It stores the packed
  red/green constant 38143 (`0x94ff`) and blue 201, hence RGB 255,148,201.
  Its inherited homepage draw slot selects the same function 1299 as Basic,
  with the same fixed radius 10 and two drawn radii. The exact outer color is
  RGB 207,120,163. Its homepage reset is a no-op and construction consumes no
  random draw. The additional timestamp/effect-owned container belongs to
  other methods, not the observed homepage path.

The decompiler's threshold formatting was initially misread as multiplying
before division. Exact function-2238 instructions 743..760 instead put total
under the numerator/denominator pair on the Wasm stack, execute `f64.div`, then
`f64.mul`, then add zero. The standard canonical route is the matching
implementation; no custom distribution or engine was added.

## Verification

Passing reports:

- `reports/client/home-floating-petals-differential-20261229-v6.json`.
- `reports/client/home-floating-petals-emscripten-20261229-v6.json`.

Both strict native O2 and Emscripten compare 156 scenarios / 1,835 frames with zero
model or complete Canvas-command mismatches. All 690 direct f64 threshold
bit-pattern and final-engine-state comparisons also pass.

The fixtures cover default/no-profile behavior, all Basic and Rose rarities,
default persistent Guest inventory, ignored profile counters, excluded types,
float-rounded large counters versus double totals, exact-zero and catch-up timer
behavior, capacity before removal, resizing, non-identity parent transforms, and
profile replacement between frames.

`home-floating-petals-core.test.cpp` additionally passes strict native O2,
ASan/UBSan and Emscripten. It checks the first original state bits, renderer
reset/destruction ownership, capacity/skipped-draw random state, local draw
position, exact recovered circle-command bytes across all ten rarities, and preflight
rejection without mutation. The focused Node differential test also passes.

### Additional Circle Paths

The same existing renderer now accepts four more independently traced original
constructors. Original constructor fields are represented by one typed radius/
RGB style, not copied heap layout. Each constructor uses a 56-byte allocation
in the original, has no additional effect collection, clock read or random
draw, and selects the same no-op reset (f366) and complete dual-circle draw
(f1299). The original table slots are 1902 and 16315 respectively. Neither
rarity nor unused combat properties alter these homepage paths.

| Type | Constructor | WAT Start Line | Radius | Inner RGB | Outer RGB |
| --- | --- | --- | --- | --- | --- |
| 2 | f4776 | 1948069 | 7 | 255,255,255 | 207,207,207 |
| 7 | f4831 | 1950131 | 6 | 206,118,219 | 167,96,177 |
| 10 | f4864 | 1951479 | 7 | 206,118,219 | 167,96,177 |
| 12 | f4886 | 1952264 | 7 | 254,255,201 | 206,207,163 |

Line numbers refer to `/private/tmp/florr-client-52618cae.wat`. Packed
red/green constructor stores were checked against exact WAT, including
type 12's red 254. The draw function computes outer and inner radii as
`radius + 1.5f` and `radius + -1.5f`; the existing color quantization remains
unchanged. This does not generalize support to other circle-looking petals.

Native O2, ASan/UBSan and pinned Emscripten each pass 352 scenarios /
3,547 frames plus 690 exact threshold/RNG comparisons, with zero model or
complete Canvas-command mismatches:
`reports/client/home-floating-circles-differential-{native,sanitized,sdk}-20261230-v1.json`.
Each of the 40 new type/rarity pairs is actually selected in four forced
inventory scenarios. Thirty-six mixed six-type scenarios also exercise
stable ordering, transformation and constructor/random interleaving.
The earlier 156-scenario cases remain included. Native/sanitized/SDK
core programs and the focused original Node test pass.

### Browser Owner Integration

`home-floating-circles-{diagnostic,release}-20261230-v1` passes 108 owner scenarios /
1,296 frames, including all six paths, scaled desktop, DPR2 and phone transforms, profile
installation/replacement, stale profile data and exact petal Canvas-command
subsequences and final random states. The neutral inventory fixture supplies
original-domain values directly; it does not depend on server profile writers.
The test-only typed random host is installed before startup. Production uses
standard Emscripten/libc++ `std::random_device("/dev/urandom")`, not JS random.

Unsupported-inventory tests verify the exposed missing descriptor, false
rendered/ready flags and unchanged timer, petal count and random state. They do
not establish original behavior for unsupported renderers.

- Wasm diagnostic: `4716352b1f5dbf0ce8086a531577735e07a15e8947a2faf5fc7471b36274a4ad`.
- Wasm release: `ca2e2c3624a63660dc5ced9279da27ced6ea0424f243de35c761ccba10b9ad75`.
- Retained full browser suite, including four original-owner/unsupported tests:
  `reports/client/home-floating-circles-retained-browser-20261230-v1.log`, 209/209.
- Offline startup and trusted Guest touch, desktop/DPR2/rotated phone:
  `reports/client/home-floating-circles-offline-20261230-v2/report.json`.
- Inspected live desktop screenshot:
  `reports/client/home-floating-circles-live-preview-20261230-v1.png`.

The release offline report's Wasm and JS identities match the final build.
Desktop startup and rotated phone press screenshots were inspected. The first
offline attempt failed at sandbox HTTP listen; approved v2 is the counted
run. The live preview's only console error came from the unrelated
`chrome-extension://.../Legionscript-grad.user.js`, not the candidate.
The previous Basic/Rose integration retains its 48-scenario/576-frame owner
log and 116-test report under `floating-petals-*-20261230-v3` names.

Reproduction:

```sh
node --test tests/client/home-floating-petals-probe.test.mjs
node tools/client/recovery/home-floating-petals-differential.mjs --out /private/tmp/petals-new-report.json
c++ -std=c++20 -O2 -ffp-contract=off -fno-fast-math -Wall -Wextra -Werror -Iclient tests/client/home-floating-petals-core.test.cpp client/browser/home_floating_petals.cpp client/core/random.cpp client/render/canvas_commands.cpp -o /private/tmp/petals-core
/private/tmp/petals-core
```

## Retained Failures And Unknowns

The failed v1 native and Emscripten reports remain retained. They found an
incorrect affine addition grouping, subsequently corrected from original WAT.
They also deliberately exposed that a non-Basic no-op test renderer was not a
valid recovery: after the first type-6 frame, all five collection fields matched
but the original global random engine was one additional draw ahead
(`1350734175` versus `2076553157`). That invalid test-only renderer was removed.

The failed v5 report remains retained. Its 488 drawing mismatches were all
caused by misreading Rose's packed constructor constant as green 149. Model
fields and random state already matched. Re-reading the original store
instruction established green 148 directly; no float-rounding workaround was
introduced. Passing v6 covers the corrected complete command stream.

Other constructors, renderers, animations, random use and resource lifetimes
remain unresolved. Their frame or construction effects cannot be inferred from
the collection model alone. The six paths cover default/no-profile and explicitly
declared supported inventories, but arbitrary accounts can still select
unsupported types. No current-server source defines these semantics or coverage.
That bounded coverage is not
complete homepage animation acceptance.
The separate [startup clock evidence](startup-clock-evidence.md) now observes
initial origin ownership through the unchanged original Emscripten constructor.
It also preserves the original function-object-to-i32 source-probe behavior,
which selects Date.now in the observed browser. Natural full-page timing,
shared-engine ordering with other homepage widgets and complete secondary-biome
composition still require original-scene comparison. The current owner placement
after grass and before title follows f2238 and its f3969 call sites, but is not
full-scene pixel acceptance.
