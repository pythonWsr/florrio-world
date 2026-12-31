# Shared Grouped Quantity Formatting

Date: 2026-12-30. This restores the compact-number formatter used by the card
badge, not the badge value's owner, its renderer or an Inventory page.

Authority: `reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
Evidence is local WABT inspection and original-Wasm execution, not REA
Evidence or semantics inferred from the current server.

## Semantic Owner

`ui/grouped_quantity.*` supplies a runtime-owned `GroupedQuantityFormatter`
with a borrowed localization catalog. It reuses standard `from_chars`,
`fmod`, `snprintf` and strings. It contains no heap layout, Wasm address,
manual dispatch, standard-library substitute or server dependency.

The formatter is distinct from `TooltipQuantityFormatter`:

- Values are doubles; grouping is parsed as an unsigned 64-bit decimal prefix.
  Invalid/overflowing input falls back to 1000, while zero remains zero.
- Grouping and its squared/cubed unsigned wrapping products are captured on
  the first actual formatting call. Translation templates remain live.
- The first fractional threshold truncates the unsigned squared grouping
  divided by ten to 32 bits before converting it to double. Later thresholds
  multiply unsigned 64-bit products by ten with wrapping.
- Four templates, Group0 through Group3, select zero/one decimal formatting.
  The numeric mantissa retains at most 63 bytes of standard printf output.
  The overall capacity, including a caller's terminating NUL, independently
  limits the translated bytes.
- Zero/one capacity does not initialize grouping. A negative value first
  consumes one byte for its sign; capacity two consequently returns only
  that sign without initializing grouping.
- Negative zero follows printf rather than the negative-value branch.
  Embedded NUL and partial UTF-8 output remain bytes, not repaired text.

Static navigation: original function 637, local decompile lines
141190-141454 and WAT lines 154111-154949 in
`/private/tmp/florr-client-52618cae.{dcmp,wat,dis}`.
Regenerate those temporary files from the frozen original when needed.
The WAT independently confirms unsigned products/division/conversions,
the first threshold's 32-bit narrowing, capacity exits and sign ordering.

## Original Execution

The probe only adds exports. The whole original function 637 and its
parser, translation, printf, remainder and copying dependencies execute;
original code and data sections remain unchanged.

Final reports:
`reports/client/grouped-quantity-differential-{native,sanitized,sdk}-20261230-v3.json`.
Each contains 60 scenarios and **6,708 outputs**. The pinned Emscripten target
has **zero raw mismatches**. Native and ASan/UBSan have **6,707 exact matches
and one explicitly retained host-libc difference**, with zero unexplained
differences. They are not claimed as zero-mismatch runs.

The difference is negative NaN spelling. Darwin libc prints the negative
quiet NaN as `nan`; the pinned Emscripten libc and original print `-nan`.
The driver independently calibrates printf before comparison. Raw expected
and candidate bytes, the exact differing row and its classification remain
in the report. No text normalization or production workaround is introduced.

Coverage includes seven embedded locales, decimal rounding and group
thresholds, unsigned square/cube/threshold overflow, prefix parsing,
zero/one grouping, uint64 overflow, signed zero, infinities/NaNs, long numeric
mantissas, capacities from zero to uint32 max, embedded NUL, split UTF-8,
long/empty translations, retained grouping/live suffixes and deferred
initialization. Tail sentinels and terminating NUL bytes compare as well.
Custom templates occupy a selected fixture locale while preserving English
fallback, matching the original observer's separate selected/fallback tables.

Independent core programs pass native ASan/UBSan and pinned SDK:
`/private/tmp/florr-grouped-quantity-core-{sanitized,sdk}-20261230-v2`
(SDK has `.cjs`). Initial test assertions incorrectly expected this function
to use the tooltip formatter's fractional threshold; they were corrected
from original WAT/execution. Failed raw reports are retained.

The final grouped/tooltip/quantity-drawing focused regressions pass 3/3:
`reports/client/grouped-quantity-focused-probes-20261230-v1.log`.

Source SHA-256:

| Source | SHA-256 |
| --- | --- |
| `client/ui/grouped_quantity.cpp` | `d7793a45f21e90a6998074c84e033027b10650e4bae9d66e303a09f9d6d7be84` |
| `client/ui/grouped_quantity.hpp` | `0822a28fd75f58122faccecee370c1d32df1bbe6df3412ca8bbc3776e78ec0fa` |

## Remaining Boundaries

The final browser builds complete with 132 translation units and 1,212
dependencies. Diagnostic/release Wasm hashes and generated JS hashes are
recorded in `RECOVERY.md`. The retained browser and preview suite passes
213/213; the offline/trusted-touch check passes three viewports and exits 0.
Reports: `reports/client/grouped-quantity-retained-browser-20261230-v1.log`
and `reports/client/grouped-quantity-offline-20261230-v1/report.json`.
Desktop and phone screenshots were inspected. The running inspected preview
is `http://localhost:55260/`; it does not expose a completed Inventory page.

The badge's complete value/setter lifetime, fitting, rarity-colored drawing,
card surfaces and renderer configuration remain open. This module is in
the explicit browser source list but has no completed page consumer.
It does not establish new visible Inventory functionality, complete homepage
pixels, original authorization equivalence, Ready acceptance or a production
replacement.

```sh
node --test tests/client/grouped-quantity-probe.test.mjs
node tools/client/recovery/grouped-quantity-probe.mjs \
  /private/tmp/grouped-quantity-new-report.json --emscripten
```
