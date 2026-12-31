# Petal Card Badge Text Preparation

Date: 2026-12-30. This is the badge's text update and fitting boundary,
not its value/setter owner, complete drawing branch or Inventory page.

Authority: `reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
Evidence is local WABT inspection and original-Wasm execution, not REA
Evidence or semantics inferred from the current server.

## Recovered Semantics

`ui/petal_card_badge.*` prepares an owned `MeasuredText` using a borrowed
runtime-owned `GroupedQuantityFormatter` and `TextMeasurer`.

- The enclosing visible badge branch supplies the call. When enabled,
  the unsigned 32-bit value becomes an exact double and is formatted with
  capacity 64. Only its C-string prefix is compared and assigned.
- Equal text retains the independent width and draw caches. Changed text
  invalidates both. A disabled badge retains all text, including embedded
  NUL bytes; the formatter is not called and its grouping cache is not
  initialized by a disabled frame.
- Enabled and fade-out calls both restore font 14 before measuring. A
  changed font invalidates both caches independently of text changes.
- There is one measured-width request, followed by float outline padding.
  The doubled outline thickness is truncated to signed i32 when in range,
  otherwise the original sentinel is selected; shifting is unsigned
  wrapping and the signed result is converted back to float.
- Padded width strictly greater than 44 produces width 44 and font
  `616 / padded`. The changed font invalidates caches, without a remeasure
  in this preparation boundary. A later drawing consumer remains separate.
- Equal/negative/unordered widths retain the original comparison behavior;
  NaN passes through as width rather than being clamped.

The duplicate title outline calculation is now the same named
`render::text_outline_padding` helper in `render/text_measurement.*`.
No heap layout, Wasm address, anonymous slots, manual dispatch or replacement
standard-library implementation is used in production.

## Static And Execution Evidence

Original function 533, unchanged contiguous byte range
`[0x4bb76,0x4bcd3)`, SHA-256
`c85887edaaa464ae6670fcd91ce7007ed0f4278e1248d9b7c2a33389b6a8f00b`.
The local decompilation and WAT in
`/private/tmp/florr-client-52618cae.{wat,dcmp,dis}` show the branch after
badge scale composition and before rarity-color selection.
Those temporary files must be regenerated from the pinned original when
unavailable; they are not build dependencies.

The observer appends a function containing the unchanged slice. It binds
the original scratch-owner local to a supplied scratch owner and observes
the final width after the slice. All 7,572 original function bodies and
the original data remain byte-identical. Original formatter, locale/string
ownership and width-measurement callees execute, not rewritten instructions.

Final reports:
`reports/client/petal-card-badge-differential-{native,sanitized,sdk}-20261230-v2.json`.
Each passes **193 scenarios / 1,296 preparations with zero mismatches**.
Comparisons cover retained text bytes, final float font/width bits, width
and draw cache gates, and ordered double-valued width-host calls. NaN
payloads are the only relaxed bit comparisons.

Coverage includes seven embedded locales, unsigned values through uint32
max, grouping overflow/prefix parsing, retained grouping/live templates,
deferred formatter initialization, empty/error English fallback, NUL
prefix equality, 63-byte truncation inside UTF-8, allocated retained
strings, primed/unprimed and enabled/disabled caches, changed/equal fonts,
strict fitting thresholds, float outline overflow, nonfinite inputs and
explicit independent invalidation. Two empty-template scenarios retain
the original missing-key diagnostics; the reports include them.

Native ASan/UBSan and pinned SDK independent core programs pass:
`/private/tmp/florr-petal-card-badge-core-{sanitized,sdk}-20261230-v1`
(SDK has `.cjs`). The first direct SDK compile attempted the system cache
and was blocked by filesystem permissions. The successful rerun explicitly
uses the repository's pinned cache.

The first focused Node run's badge assertion incorrectly omitted outline
padding in its equal-prefix fixture, while its original/candidate
comparisons already matched. The fixture now uses zero outline to isolate
prefix equality; the failed log is retained, not counted as a pass.

Source SHA-256:

| Source | SHA-256 |
| --- | --- |
| `client/ui/petal_card_badge.cpp` | `a740a48b9050c6239622da95c5a6c24342f05d755f6b21698c35fe553fcb01cc` |
| `client/ui/petal_card_badge.hpp` | `1cebbd31864295eb4391b1efb7c26b5c4f236fd1e92256f6b522677bf3005249` |
| `client/render/text_measurement.cpp` | `bae13cf2050f55bfea5d798bf05930dc432c67dcd675b29bef221ed7a7b6cb0f` |
| `client/render/text_measurement.hpp` | `4f0b3e4001fa6c639ebd54891ff3f62e2f0d4750f22adcd4b30f287b506d5f99` |
| `client/ui/petal_card_title.cpp` | `7b658c94a71d657b592b4bf9b896c3957a361f0975fce3388e64aa1020dd31e7` |

## Remaining Boundaries

The page-owned badge value/setters, visible-motion/transform composition,
rarity-colored path and text drawing, surface ownership and full page
consumer remain open. The new module is in the explicit browser source
list, but no incomplete page is exposed. This does not establish new
visible Inventory functionality, complete homepage pixels, original
authorization equivalence, gameplay or a production replacement.

```sh
node --test tests/client/petal-card-badge-probe.test.mjs
node tools/client/recovery/petal-card-badge-probe.mjs \
  /private/tmp/petal-card-badge-new-report.json --emscripten
```
