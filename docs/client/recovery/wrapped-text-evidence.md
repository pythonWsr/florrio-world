# Wrapped Text Recovery

## Boundary

`client/ui/wrapped_text.*` recovers the literal wrapped-text owner used by
Settings Language warnings and Credits attributions. It does not parse markup
or integrate a browser view.

The candidate owns a `std::string`, `std::vector<WrappedTextLine>`, and existing
`render::MeasuredText` instances. Its public boundary is:

- `set_text` and `set_font_size` update the owned source.
- `layout(width, TextMeasurementHost)` calculates lines.
- `lines()` exposes typed text/font access for the existing text renderer.
- `measure(TextMeasurer&)` returns maximum line width and summed line height.
- `invalidate_measurements()` invalidates the existing text caches.
- `render_wrapped_text()` renders the recovered text subtree within the
  caller's content-local clip and allocated extent.

The candidate contains no original addresses, offsets, function IDs, object
layouts, or custom standard-library implementations.

## Original Evidence

Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.

- Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JS SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- `agent/client-analysis/index.py` was used to inspect exact Wasm instructions.
- WABT decompile: `/private/tmp/florr-client-52618cae.dcmp`,
  SHA-256 `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.

Relevant original functions:

| Function | Observed Role |
| --- | --- |
| 789 | Reflows the owner, splits LF, reuses and trims text descriptors. |
| 2478 | Performs width search and chooses explicit break boundaries. |
| 1228 | Strict single-scalar UTF-8 decoding. |
| 389 | Measures a full descriptor with f32 text-cache narrowing. |
| 1192 | Aggregates maximum line width and summed line heights. |
| 848 | Draws the visible wrapped lines with the measured-text renderer. |
| 1193 | Places a line in its stack and intersects its allocation with constraints. |

The decompiler printed the width-cache threshold as `0.0f`; the exact Wasm
instruction is `f32.const 0x34000000`, or `FLT_EPSILON`. The candidate uses the
actual threshold: skip reflow only when `abs(old_width - width) < epsilon`.

The width search compares the host's raw **double** result plus the original
quantized outline padding against the requested float width. It may measure a
partial UTF-8 byte sequence. Narrowing to `TextMeasurer::width()` before choosing
breaks is incorrect, so layout accepts the existing `TextMeasurementHost`
directly. Final full-line measurement still uses `TextMeasurer`.

Break boundaries are ASCII space/LF, comma/hyphen/period, U+200B, and an explicit
set of code-point ranges. This is not a general Unicode line-breaking engine.
The original scans backward from its width-search endpoint, then forward when
no usable boundary exists. A long unbroken Latin word remains whole. Spaces
and LF following an emitted line are skipped.

An empty owner emits no lines. Empty LF-separated segments emit an empty line.
A trailing LF emits no additional final line. These differ from the separate
markup parser's explicit line tag.

## Reuse And Performance

UTF-8 scalar validation reuses the existing typed
`core::decode_utf8_code_point(std::span<const std::byte>)`, whose strict decoding
contract was already recovered and tested. No second UTF-8 decoder, locale
mutation, generic Unicode tables, XML library, or replacement libc is added.

Owned bytes, line storage and string search use the standard library.
Reflow updates existing measured-text instances only when a line's bytes
change, preserving their valid width cache. It does not allocate a temporary
string for each width-search measurement. The original width tolerance skips
unchanged-width reflow entirely.

## Differential Validation

Run:

```sh
node --test tests/client/wrapped-text-probe.test.mjs
node tools/client/recovery/wrapped-text-probe.mjs --out <new-report.json>
```

`probeWrappedText({ emscripten: true })` runs the same C++ driver under the
Emscripten Node runtime. Both runtimes pass **993 cases with zero mismatches**.

Compared fields include line bytes/styles, byte-exact width-host call sequence,
maximum width/summed height, repeated width and text-cache behavior, resized
output and preservation of unchanged line caches. Coverage includes:

- LF, leading/repeated/trailing spaces, CR/tab, punctuation, U+200B.
- Every recovered code-point range boundary and adjacent values.
- Multibyte and supplementary scalars, embedded NUL, malformed UTF-8.
- Zero, negative and small fonts/widths and explicit epsilon transitions.
- Three double-width host profiles, including a `2^-30` bias that distinguishes
  raw-double decisions from premature f32 narrowing.

The probe adds exports only. The original code and data sections are unchanged.
Strict native tests, ASan/UBSan tests, and an Emscripten object build also pass.
Source updates/font updates and no-cache measurement are covered by native core
tests; these setters are high-level ownership APIs, not a claim that every
original owner mutation call path is recovered.

## Rendering

The renderer uses existing line layout, measurement and
`render_measured_checkbox_text`. It applies the original strict clipping
comparisons against each line's origin and the minimum of its extent and
allocated extent. Empty lines advance y but issue no Canvas commands.
`WrappedTextView::transform` is already placed at the text cell;
`clip_origin` is a coordinate in the parent's clipping space, not a second
drawing translation. Float translation grouping, repeated draw behavior and
round join/cap cache state are preserved.

```sh
node --test tests/client/wrapped-text-render-probe.test.mjs
node tools/client/recovery/wrapped-text-render-probe.mjs --out <new-report.json>
```

Both native and Emscripten/Node pass **750 cases, two draws each**, with zero
mismatches in complete command bytes. Coverage includes empty/ascii/newline/
punctuation/CJK text, fonts -16/0/4/16/18, widths 0/24/1000, five clip/allocation
configurations, identity/nonidentity affine and cached round join/cap state.
The probe exports original function 848 and verifies original code/data remain
unchanged. Reports:

- `reports/client/wrapped-text-render-differential-2026-12-29.json`,
  SHA-256 `6ada5da19ce8b647d20a7d282ec572baa5bd3d234c8072985b812f34ed2a71af`.
- `reports/client/wrapped-text-render-emscripten-differential-verified-2026-12-29.json`,
  SHA-256 `612069f874a9f158dc107e2a361d4675b11359b922ab68ee8e9288db45a47555`.

## Remaining Gaps

Declared deterministic width hosts are not browser-font acceptance. This work
does not verify rendered pixels, Settings integration, scroll-owner input,
symbol runs, or gameplay.

Markup remains separate. `tools/client/recovery/markup-text-probe.mjs` observes
the original parser for retained translator strings and a small syntax corpus;
see `markup-text-evidence.md`. It does not supply a candidate general parser.
