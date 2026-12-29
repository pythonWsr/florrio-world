# Ready Layout Measurements

## Scope

This recovers the primary Ready row and the vertical Ready composite as typed
C++20 measurements. Candidate code has no original addresses, object-layout
emulation, original binary dependency, or replacement standard-library routines.
Visibility remains owned by the typed biome, lock, and Guest callbacks.

The candidate files are `client/ui/home_ready_layout.hpp` and
`client/ui/home_ready_layout.cpp`. The artifact-independent regression is
`tests/client/home-ready-layout-core.test.cpp`.

## Evidence Identity

These are ordinary local WABT and WebAssembly execution observations, not REA
Evidence. REA was unavailable in this session; no new REA session was opened.

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Original Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Original JS SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Retained decompiler text: `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- Retained WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
- Static function boundaries: nickname update f2010, primary measure f2011,
  composite measure f2012, Guest measurement f2006, biome wrapper f2008.
- Primary/composite decompiler source: lines 329678-330074.
- Full draw static reference: f3674, lines 531645-533220.

Only the independent analysis probe retains function numbers and original
addresses. It appends exports while verifying every other original Wasm section
is unchanged. It traps all imports except a complete bounded memory-copy adapter;
the 241 measurement cases and nine nickname-format observations invoke zero
imports, including zero copies.

## Recovered Semantics

`measure_home_ready_primary` forces the nickname font size to 32. The shared
outlined-text measurement preserves the original even outline quantization and
double-precision `font * 1.4` followed by float narrowing. Width is evaluated
left-to-right as toggle width + nickname width + 50 + 15. Height uses ordered
comparisons to select the taller toggle/text height. All three primary size
variants are identical.

The row records each child's constraints. It consumes horizontal widths in
order: 50px spacer, nickname, 15px gap, toggle. Each subtraction is float32 and
clamps with Wasm-style maximum against zero, preserving NaN propagation.

`measure_home_ready_layout` records the complete incoming constraints, consumes
50px vertical space, measures primary, consumes primary min/max height, then
30px, biome min/max height, and lock min/max height before measuring Guest.
Width constraints are unchanged during this vertical pass. Callback invocation
order is biome, lock, Guest even when a callback returns `nullopt`.

Each size variant preserves its own width/height. Width is an ordered maximum
of zero and the four rows, not an unordered `fmax` call. Height is evaluated
left-to-right as primary height + 50 + 30 + biome + lock + Guest.

`measure_home_ready_locked_text` is the outlined label with an ordered positive
width and a zero-height spacer. `measure_home_ready_guest_text` adds the
original 20px leading spacer. These helpers reuse the already recovered outlined
text primitive; their independent tests are not a new direct original-function
differential.

`arrange_home_ready_layout` uses the minimum size variant, centered rows, and
vertical centering within the primary row. Its standalone tests establish the
typed behavior, but original draw-command comparison is tracked separately.
Do not treat this measurement report as acceptance of final placement, clipping,
pointer registration, animation, or natural browser drawing.

## Nickname Formatting

Original f2010 calls f440, which delegates to f736 with capacity 64 and the
literal `%s`. Initialized original memory confirms that exact format string.
Direct original execution for ASCII lengths 0, 1, 62, 63, 64, 65, and 127 returns
the full source length, writes `min(length, 63)` bytes plus NUL, and preserves
the first byte beyond the 64-byte destination. Two UTF-8 boundary cases confirm
that this is byte truncation and may split a code point. The candidate can use
standard `std::snprintf`; a replacement libc formatter is unnecessary.

## Verification

Report: `reports/client/home-ready-layout-observation-20261229.json`.
It records all inputs and results as float32 bit patterns, candidate-source
hashes, original identity, unchanged-section proof, and nickname-format bytes.

Reproduce the differential:

```sh
node tools/client/recovery/home-ready-layout-probe.mjs --out /private/tmp/new-ready-layout-report.json
node --test tests/client/home-ready-layout-probe.test.mjs
```

The 241 bit-exact cases comprise 185 primary and 56 composite measurements.
Composite cases use the original-valid visibility masks 0, 1, 2, 4, 5, and 6;
an active Hel lock hides the biome chooser. Cases include distinct min/preferred/
max child sizes, exhausted/reversed constraints, zero/negative extents, fractional
values, infinity, NaN, signed zero, and outline fallback values.

The standalone core test passed native `-O2 -Wall -Wextra -Werror`, native
AddressSanitizer + UndefinedBehaviorSanitizer, and Emscripten/Node with
`-fno-exceptions -fno-rtti`, 1MiB stack, and stack overflow checking.
The Node differential wrapper passed 1/1.

The original fixture explicitly supplies cached text and child measurements.
It primes the original primary cache before enabling the empty-name Guest gate,
so localization and font host calls cannot masquerade as measurement evidence.
No natural rendering, complete homepage acceptance, authorization, cache
persistence, or Ready gameplay is claimed here.
