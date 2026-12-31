# PetalCard Badge Drawing

## Status

The badge drawing branch is recovered as a typed C++ operation:
`ui::render_petal_card_badge`. It reuses the existing motion owner, grouped
quantity preparation, outline-padding helper, measured text renderer and Canvas
command writer. It does not establish complete PetalCard or Inventory-page
recovery. The production client remains subject to separate browser acceptance.

The frame supplies explicit badge enabled/value, card side, outline ratio and
original rarity RGB. The paint owner retains parent/synchronized affine,
round-cap/join state, line width and solid stroke RGB. No original object layout,
heap offset or manual dispatch is used in client code. The probe driver resolves
the actual rarity index through the shared recovered `ui::rarity_color` provider.

## Original Boundary

- Frozen Wasm: `reference/52618cae/client.wasm`.
- SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Original function: 533.
- Entire badge-motion through affine-restoration slice:
  `[0x4b8fb, 0x4bff8)`, 1,789 bytes.
- Slice SHA-256:
  `42f808aa313bc58e659a5fd97e09372c52fb2624c41e948aeab2dca483bcbb7f`.
- Local `wasm-decompile` navigation: around lines 129570 through 129810;
  exact expressions confirmed in WAT around lines 114200 through 115065 and
  byte-addressed disassembly.

The analysis tool appends that contiguous, unchanged slice and only binds its
existing scratch-owner local to a supplied scratch parameter. It neither replaces
nor rewrites any original body or data section. All 7,572 original defined
function bodies are retained and individually hash-checked. Their ordered digest
list SHA-256 is
`62c6e924a57bbefe38813b6c9aed9fbc8b11383742b67035b3564600bdee23ef`.
The instrumented observation module SHA-256 is
`a14343e42cedb0328052347267abf398eb4e5dc24d060430b07aee26ed2f730b`.
This is local original-Wasm execution evidence, not REA Evidence.

## Recovered Behavior

1. Update only the badge's motion channel with the exact exponential rate,
   nextafter fallback and strict visibility threshold. Hidden frames retain text,
   caches, paint state and emit no commands.
2. Preserve the original successive card-scale, badge translation and motion-scale
   affine compositions, including explicit zero products, operation grouping and
   signed-zero/nonfinite behavior.
3. Run badge text preparation during visible fade-out as well as enabled frames.
   Text/font changes independently invalidate the retained draw cache.
4. For each original rarity channel, compute
   `round((sqrt(channel / 255.0) * 0x1.cccccccp-1)^2 * 255.0)`, including the
   original unsigned conversion guard, then apply parent grayscale/tint
   modulation using the recovered palette helper.
5. Emit solid stroke, line width 16, round cap if uncached, begin path, pending
   affine synchronization, move, line and stroke in the original order.
   Endpoints use `4 - width/2` and `width/2 - 4`.
6. Measure again after font fitting, compose the centered text affine using the
   original mixed float/double precision, and call the recovered measured f401
   drawing operation. Its save/measure/synchronize/draw/restore ordering remains
   intact.
7. Preserve the parent's affine bits. The path's synchronized affine, cap,
   line-width and solid stroke RGB persist; the restored parent affine becomes
   dirty. Text-local style and affine changes do not escape its saved state.

## Verification

Each final v3 differential report contains 477 scenarios / 1,054 frames, with
zero mismatches:

| Target | Report | Report SHA-256 |
|---|---|---|
| Native | `reports/client/petal-card-badge-renderer-differential-native-20261230-v3.json` | `2ed801c6a84af7142fcb2a3ec90ff86c24d2d85b9cb06213ab15705ceb342b61` |
| ASan/UBSan | `reports/client/petal-card-badge-renderer-differential-sanitized-20261230-v3.json` | `d22ba7d3ad8c9ba88f31dcafeae7de0d7f16bfc3102e23ef680456365d843296` |
| Pinned Emscripten | `reports/client/petal-card-badge-renderer-differential-sdk-20261230-v3.json` | `784a2d4da578ae1129583fe17347d4aaa9e209e4d3b64efb19b4b8d590809803` |

All Canvas commands, ordered measurement calls at exact command-byte positions,
text bytes, width/draw caches, motion, synchronized affine, cap/join,
affine-dirty, line width and solid stroke RGB compare. Float bits compare
exactly, except equivalent NaN payloads; Canvas float NaNs are canonicalized.
Scenarios cover seven locales, hidden/visible threshold boundaries, continuous
fade-in/fade-out, signed zero, infinities/NaNs, font fitting, width-cache gates,
changing uncached widths, custom/NUL-containing templates, all ten actual
rarities, parent transforms and grayscale/tint combinations.

The initial v1 report was deliberately retained as failed: 892 mismatches
because the observer read the wrong original solid-stroke cache location.
All 1,050 v1 Canvas streams already matched. The corrected v2 observer passed
477 / 1,054 on all three targets. v3 additionally passes the actual rarity index
through the shared high-level palette rather than sending raw RGB to the
candidate driver.

The focused Node test passed 1/1:

```sh
node --test tests/client/petal-card-badge-renderer-probe.test.mjs
```

Independent core assertions passed under native ASan/UBSan and the pinned SDK:

- `/private/tmp/florr-petal-card-badge-renderer-core-sanitized-20261230-v2`
- `/private/tmp/florr-petal-card-badge-renderer-core-sdk-20261230-v3.cjs`

The core asserts hidden-state retention, visible parent/state preservation,
fade-out text retention and remeasurement after fitted-font invalidation.
An initial core compile failure from an unparenthesized `assert` template comma
was corrected before these successful runs.

Reproduce the reports with fresh output names:

```sh
node tools/client/recovery/petal-card-badge-renderer-probe.mjs /private/tmp/badge-native.json
node tools/client/recovery/petal-card-badge-renderer-probe.mjs /private/tmp/badge-sanitized.json --sanitize
EMXX=/opt/homebrew/Cellar/emscripten/6.0.10_1/bin/em++ node tools/client/recovery/petal-card-badge-renderer-probe.mjs /private/tmp/badge-sdk.json --emscripten
```

Frozen v3 source hashes:

| Source | SHA-256 |
|---|---|
| `client/ui/petal_card_badge_renderer.cpp` | `21bef9480a6890d4a02fadd33b4c6bddd3d001f2337fb0699902fe0470d4604d` |
| `client/ui/petal_card_badge_renderer.hpp` | `4fe1546c69b42d069cd26358e3416e98ab23245ec7ca3f887eb477b292562b7c` |
| `tests/client/petal-card-badge-renderer-probe-driver.cpp` | `38d544f6e4b549482388b2f2cb92c8be8a71e441ce8f3c09d6bef53f98d802d0` |
| `tools/client/recovery/petal-card-badge-renderer-probe.mjs` | `3f73a9cafe7854dde831f574cface0bc6b694b7dde7031c9e031a687486c9029` |

All transitive source and pinned-toolchain identities are retained in the
reports.

## Remaining Boundaries

- Original f407 also resets the drawing object's byte-77 style metadata.
  Its precise upstream semantic meaning has not been traced. It is not copied
  into an anonymous candidate slot or assigned a guessed name. The typed paint
  state and differential assertion cover the explicit subset listed above;
  complete original drawing-state recovery is not claimed.
- Badge flag/value setters, original construction defaults and natural page
  ownership are unresolved. The renderer accepts explicit typed values and does
  not add an invented PetalCard field.
- Synthetic measured widths and fallback font bounds establish numerical and
  command behavior, not browser pixel equivalence, native font-bounds coverage or
  raster text-cache lifetime.
- No natural Inventory frame, browser screenshot, server source, authorization
  request or gameplay operation supplies semantics or acceptance for this slice.
- Browser integration/build, prior-homepage regressions and publication remain
  separately owned. No production frozen client was replaced by this work.
