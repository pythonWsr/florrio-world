# PetalCard Background And Category Cache

## Authority And Boundary

This batch recovers the shared card frame/background prefix of original f533
and all of f653 from build `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
The frozen original Wasm SHA256 is
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
No current server implementation supplies semantics or expected values.

Navigation used `wasm-decompile` f533 (`f_nt`) at line 127491 and f653
(`f_dy`) at line 143882. Exact confirmation used WAT f533 at line 106834
and f653 at line 163170 from the same original artifact. In particular,
the decompiler renders the translucent inner extent ambiguously as
`side - border + border`; WAT explicitly computes `side - (border + border)`.

REA was unavailable in the recovery environment. Reports below are local
original-Wasm execution evidence, not REA Evidence.

## Recovered Semantics

- f533 preserves original/centered/normalized transforms, translates by half
  the card side, establishes round joins, and normalizes geometry to side 70.
  Explicit zero products and float associations remain meaningful for
  signed zero, infinity and NaN.
- A runtime owns twelve background categories: rarity 0 through 9, white
  type-zero cards, and gray nonzero-type cards. Rarity palette entries are
  recovered data, not server-derived styling.
- Border channels retain the original square-root, exact darkening constant
  `0x1.cccccccp-1`, squaring, and rounding sequence.
- f653 uses one rounded filled path when resulting fill/stroke RGB match.
  Otherwise it sets border width to `side / 12`, fills then strokes at alpha
  at least one, and strokes then fills the inset interior for lower/NaN alpha.
- Direct rendering saves/restores the destination paint state and Canvas
  state. Cached rendering uses logical bounds `{-41,-41,41,41}`, stable
  invalid-entry compaction, the original density selection ranks/ranges,
  `requested * 1.1` raster density, signed-ceil pixel dimensions, and
  grayscale-sensitive reuse. It reuses the already recovered shared density
  and selection functions instead of duplicating the algorithm.
- Cached draws temporarily establish source-over composition, preserve the
  original source/destination rectangles, and optionally use a temporary
  source-atop tint surface before restoring destination state.

## Typed Integration

Production implementation:

- `client/ui/petal_card_background.hpp`
- `client/ui/petal_card_background.cpp`

Add `client/ui/petal_card_background.cpp` to the semantic client target.
Existing dependencies are `ui/rarity_palette.cpp`, `ui/checkbox.cpp`,
`render/vector_icon_cache.cpp`, `render/canvas_commands.cpp` and their
already registered dependencies. No frozen fallback, heap layout, anonymous
slots, manual vtable or standard-library replacement enters production.

`PetalCardBackgroundPaint` names the destination Canvas, local/parent/density
transforms, synchronized transform, dirty state, colors, alpha and color
modulation. `begin_petal_card_frame` performs the original common frame
setup and returns all three transforms. `PetalCardBackgroundRenderer::draw`
consumes that normalized paint plus descriptor, visibility, direct/cache
selection and capability mode. It leaves the normalized local transform
available to the subsequent title/petal/quantity/badge layers.

One `PetalCardBackgroundRenderer` belongs to the client rendering runtime,
not to a card. `release` releases live host surfaces, `invalidate_surface`
marks resources already evicted by an external owner, and `reset` accompanies
resetting the host allocator. These explicit host-lifetime boundaries match
the existing vector-icon renderer. Out-of-range rarity is rejected by the
typed style API; normal original callers provide palette entries 0 through 9.

## Differential Validation

`tools/client/recovery/petal-card-background-probe.mjs` appends the unchanged
original f533 instruction prefix at byte range `[0x475c6,0x48f53)` and a
stack-restoring observation return. It also exports whole original f653.
All 7,572 original function bodies and all sections other than the
function/export/code append bookkeeping are hash-checked unchanged.
The fixture starts the original surface allocator at one, corresponding to
the typed allocator's initialized state. Original addresses exist only in
this evidence harness.

The final corpus has 351 scenarios and 577 draws, comparing command order
and bytes, affine state, line state, colors, composition and all twelve
retained category lists. Only NaN payload differences are canonicalized.
Cases cover all palette categories, both rendering paths, equal/different
colors, alpha ordering, signed-zero/nonfinite scales, composed transforms,
tint strengths, composite restoration, density threshold neighbors,
capability invalidation, stable compaction and released-handle reuse.

All three final targets passed with zero mismatches:

| Target | Report | SHA256 |
| --- | --- | --- |
| Native | `reports/client/petal-card-background-native-20261230-v3.json` | `8854ccd33e8a06cadcdbae07e2c1eee49294ce61c9155a5ac59d59b242b9431d` |
| Native ASan/UBSan | `reports/client/petal-card-background-sanitized-20261230-v2.json` | `b14e7147de462b4328979418e29bbfc800833ae925f1b17ce0a844942a801c03` |
| Emscripten 6.0.10 | `reports/client/petal-card-background-sdk-20261230-v2.json` | `64b9a0e1f8ea4de818e444f81efa56fa676a2949300ba72be5ea844a5b11666a` |

`tests/client/petal-card-background.test.mjs` is the retained original
differential entry. `tests/client/petal-card-background-core.test.cpp`
additionally checks style bounds, transform ownership, shared cache reuse,
explicit release idempotence, invalidation and reset.

Development native v1 is retained with the uninitialized-original-allocator
fixture mismatch; native v2 and SDK/sanitized v1 passed the earlier 487-draw
corpus. Final reports above supersede those narrower results.

## Not Accepted

The global surface LRU timestamps/eviction policy, live-petal rendering,
tooltip resources, Inventory page/controller, browser pixel equivalence,
authorization and Ready gameplay remain independent owners. Descriptor and
parent state are explicit fixtures, not evidence that upstream page logic is
complete. This batch adds a composable original-derived renderer and cache,
not an Inventory or homepage completion claim.
