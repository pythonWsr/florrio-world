# Centered And Rotated Text

## Authority And Boundary

Authority is the frozen `reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
This is local original-Wasm execution, not REA Evidence or a server-derived
specification. REA MCP tools are unavailable in this session; its installed
CLI reports stale Codex registration. No registration or provider was changed.

The shared original function 987 is called by card quantity drawing and other
homepage widgets. Local WABT decompilation starts at line 181720; WAT starts
at line 292545. The WAT rotation gate is strictly `abs(angle) > 2^-23`.
The decompiler prints that threshold as zero, so its output alone is not an
adequate authority for this branch.

## Recovered Owner

`client/ui/rotated_text.*` restores the entire non-raster text wrapper with
named paint, parent affine, center and rotation values:

- Measure width, quantize outline padding with checked standard integer
  conversion and wrapping shift, then center the text with the original
  float/double narrowing and baseline arithmetic.
- Above the strict rotation threshold, measure again and rotate about the
  new measured center. An uncached host can return a different width on
  each call; the second read is not eliminated.
- Preserve affine composition order, including signed-zero/nonfinite
  behavior, while using standard `std::sin` and `std::cos`.
- Reuse the verified measured-text drawing owner. Synchronize only when
  affine bits differ, rather than comparing floats numerically.
- Preserve the caller's affine and drawing state. Empty text still reaches
  wrapper measurements; the inner drawing owner omits painting.

There is no production heap layout, hand-written libm, manual vtable or
additional runtime JavaScript. The browser target explicitly lists the new
translation unit.

## Differential

Only function exports are added to the original module. All original
functions and data remain unchanged. Whole original functions 987, 401,
389 and the underlying math/text/Canvas helpers execute.

Reports:
`reports/client/rotated-text-differential-{native,sanitized,sdk}-20261230-v2.json`.
Each target passes 934 drawings with zero mismatches. They compare exact
Canvas bytes, width/cache state, measurement order and measurement calls'
positions in the Canvas stream. Equivalent NaN payloads alone are normalized;
embedded-NUL command text compares without command decoding.

Coverage includes native/fallback bounds, primed/unprimed caches, repeated
frames, changing uncached widths, independent stroke/fill calls, join/cap
state, color transforms, NUL/UTF-8 text, exceptional fonts/ratios/widths,
all six exceptional affine channels, center coordinates, large rotations
and both neighbors of the rotation threshold. Explicit synchronized-affine
fixtures verify omission for bit equality and submission for signed-zero
differences. The original parent affine restores byte-for-byte after each
call.

Candidate implementation SHA-256:
`23ae981ccaee69e82f3b331f05a3863d2a8869eee932b757e17975a7f2995b0c`.
The independent core test checks threshold call counts, empty-text
measurement, immutable parent state and synchronized-transform behavior.

```sh
node tools/client/recovery/measured-text-draw-probe.mjs \
  /private/tmp/rotated-text-native.json --rotated
node tools/client/recovery/measured-text-draw-probe.mjs \
  /private/tmp/rotated-text-sdk.json --rotated --emscripten
```

## Remaining Work

This wrapper has not been wired into a complete card/page renderer. Card
quantity alpha ownership, live source rereads, badge/tooltip drawing,
resource/surface caches and Inventory operations remain separate boundaries.
The probe uses a non-raster parent and typed measurement hosts, not browser
font/pixel equivalence or full-domain math-library equivalence. It asserts
neither complete homepage nor original authorization acceptance.
