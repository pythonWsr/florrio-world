# Changelog Parser And Reveal Evidence

Status: the parser and reveal update have focused independent differential
evidence. This does **not** accept the Changelog page as a whole.

## Selected Artifact

- Build: `reference/52618cae/client.wasm`
- Wasm SHA-256: `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`
- JS SHA-256: `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`
- Verification date: December 30, 2026, local time.

The retained `wasm-decompile` output locates the parser at function 1624.
The selected artifact's instruction index confirms its `() -> ()` signature,
body byte range `[1452469, 1453670)`, and 573 instructions. Do not substitute
`build/analysis/client.wat`: it is not the selected artifact's numbering.

```sh
cd agent/client-analysis
python3 index.py ../../reference/52618cae/client.wasm fn 1624 400 173
python3 index.py ../../reference/52618cae/client.wasm fn 3969 74804 98
```

## Parser

Static observations in the original parser:

| Instructions | Observed behavior |
| --- | --- |
| 405-420 | Ignore zero-byte-length LF segments and lines whose byte zero is `#`. |
| 421-485 | A byte-zero TAB appends the substring after exactly one TAB, even when empty. |
| 493-514 | Commit the pending heading only when it already has body lines. |
| 515-522 | Replace the pending heading with the current non-TAB line. |
| 538-550 | Commit the final group only when it has body lines. |

The parser does not trim whitespace or CR. A leading TAB group is retained
with an empty heading. Consecutive headings replace one another until a body
appears, and a trailing heading without a body is discarded.

`tools/client/recovery/changelog-probe.mjs` adds only an export for the intact
original parser. All other original sections, including code and data, are
hashed and unchanged. Its bounded browser-storage import supplies
`florrio_custom_changelog`; the original reads and removes that value before
parsing. The original receives a UTF-8 C string from this host boundary, so a
NUL truncates the host value before the parser. The independent C++ driver
receives the same effective bytes and compares every heading and body string
as hexadecimal bytes.

The 30 cases comprise 23 boundary fixtures and all seven packaged Changelog
locales. The first report found 16 mismatches. Fixing the grouping and
normalization rules also changes real resources: Vietnamese has 107 groups,
not 109; Russian retains empty and space-only TAB bodies.

Immutable reports:

- `reports/client/changelog-parser-differential-native-v1-20261230.json`:
  pre-correction evidence, 30 cases, 16 mismatches.
- `reports/client/changelog-parser-differential-native-v3-20261230.json`:
  final native parser, 30 cases, zero mismatches.
- `reports/client/changelog-parser-differential-sdk-v1-20261230.json`:
  final Emscripten parser, 30 cases, zero mismatches.

The final parser source SHA-256 is
`ac4fea7389a6eede2a8a2cd89b16fa52b9f0de0030175715d0bddd59805eba64`.
The production parser uses a typed pending entry and standard containers;
original object addresses and function indices appear only in analysis tools.

## Reveal Update

The root renderer's Changelog branch uses a distinct float progress state,
not the Settings page's double state. The decompiler shortens the rate's
decimal display; the exact instruction constant is
`-0x1.5ea0304af4705p-6` (`-0.021400496636323946`).

| Original function 3969 instructions | Observed behavior |
| --- | --- |
| 74804-74830 | Promote stored float progress and float elapsed time; evaluate the double-precision exponential weight and interpolation. |
| 74832-74846 | If weight is positive and the double result is unchanged, use the original nextafter helper toward the target. |
| 74847-74851 | Demote the result to float and store it on every frame. |
| 74852-74862 | While selected, call the read-marking operation; render only when stored float progress is greater than zero. |
| 74875-74901 | Multiply the parent alpha by the promoted progress and clamp the resulting drawing alpha. |
| 79183-79191 | Disable interaction when not selected or promoted progress is less than double `0.9`. |

The production `ChangelogPanelMotion` restores those precision and gate
differences without sharing Settings' cutoff. Layout is now deferred until
the page is visible. No page geometry was changed on this evidence alone.

`tools/client/recovery/changelog-motion-probe.mjs` appends a test helper
containing the unchanged contiguous original alpha-update instructions
`[0x3c964d, 0x3c96db)`. Its setup supplies the existing float elapsed local and
the existing selected-page local. All original function bodies are individually
hashed and unchanged, and the original exponential and nextafter functions
execute directly. The helper is an original **expression slice**, not a full
root-renderer execution. Visibility and interaction predicates follow the
separately confirmed WAT comparisons.

The 606 cases cover 286 initial-state/time/selection combinations and a
320-frame opening/closing sequence. NaN results are compared as NaN rather
than requiring the same NaN payload; other float outputs are bitwise compared.

- `reports/client/changelog-motion-differential-native-v1-20261230.json`:
  606 cases, zero mismatches.
- `reports/client/changelog-motion-differential-sdk-v1-20261230.json`:
  606 cases, zero mismatches.

## Regression And Remaining Gaps

`tests/client/changelog-core.test.cpp` covers parser grouping and packaged
resources. `tests/client/changelog-page-core.test.cpp` covers reveal gates,
single-precision interaction boundaries, sub-cutoff closing visibility, source
replacement, scrolling, and close-button behavior. The focused original
differential test can be rerun with:

```sh
node --test tests/client/changelog-probe.test.mjs
```

Native strict builds, ASan/UBSan checks, and Emscripten Node checks are used for
these focused cores. This evidence does not cover storage failure behavior,
read-marking persistence, exact page layout, widget traversal/drawing order,
scroll behavior against the original, full animation pixels, or mobile layout.
Original natural-entry captures under
`build/client/original-page-changelog-observation-20261229/` are observations,
not an accepted candidate comparison.

The final release artifact also passes a natural browser regression on desktop,
desktop DPR2 and rotated phone: Guest selection, toolbar activation, wheel,
close, retained-scroll reopen and viewport resize. No Ready action occurs.
Only `/client.mjs` is requested as JavaScript. This is candidate integration
evidence, not an original/candidate pixel or scroll differential:

```sh
node tools/client/recovery/home-changelog-browser-check.mjs \
  --candidate build/client/home-independent-release-20261230-v2 \
  --out reports/client/home-independent-changelog-release-native-20261230-v1
```

The existing report and screenshots are retained at that output directory.
Use a new output directory when collecting another run.
