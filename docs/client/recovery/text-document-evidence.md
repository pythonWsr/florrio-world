# Text Documents

## Identity And Scope

This slice recovers text-only document construction, adjacent-style merging,
line measurement and text placement. It does not parse rich markup, support
attachments, implement the tooltip background/viewport wrapper, or claim a
complete homepage or pixel comparison.

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Original Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Original JS SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Retained artifact identity:
  `ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.
- Decompiled source: `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.

Candidate files are `client/ui/text_document.hpp/.cpp`. Their fields are
domain types and owned standard-library strings/vectors, not original memory
layouts. Original addresses occur only in the independent evidence probe.

## Construction And Measurement

`f625` (`f_bx`, decompile 140327-140486) constructs exactly one line from a
span of typed text atoms. It does not invoke the separate `f528` markup parser.
Empty input still has one empty line. Tags and newline characters remain
literal text in the original runtime probe. Default line state is minimum
height zero, horizontal mode zero and vertical mode two.

`f683` (`f_hz`, decompile 145553-145730) invalidates the line extent, then
merges a new plain atom with the last plain run when font size, fill RGB and
outline ratio compare equal. Stroke RGB must also match only when the outline
ratio is positive. NaN floating styles do not merge. An empty append to the
same style does not invalidate the run's width because its string is unchanged.

`f562` (`f_qu`, decompile 133038-133145), with its text visitor `f7158`
(716635), sums raw measured widths without outline padding. Height is an
ordered maximum starting at minimum height and comparing
`float(double(font_size) * 1.4)`. Line extents are cached even when descriptor
host-width caching is disabled. Switching the cache policy invalidates the
line extent but retains already cached descriptor widths.

The toolbar title providers' packed style constant decodes to font size
`16.0f` and outline ratio `0.12f`. The probe uses 18px for general fixtures
and a separate 16px Settings fixture to avoid confusing the two.

## Placement And Drawing

`f612` (`f_ow`, decompile 136099-136195) measures maximum line width, aligns
each line within that width, draws runs, advances x by raw width and advances
y by the line height. Horizontal modes are start, center and end. Vertical
modes are top, center, font-center and bottom; their adjustment only applies
to lines with at least two runs.

The text visitor is `f7161` (`f_loj`, decompile 716698-716765). Font-center
mode needs a WAT check because the decompiler flattens nested subtraction.
The original WAT function at line 2205102 preserves this grouping:

```text
height/2 + (y - (0 - (bounds.bottom+bounds.top)/2 - maxFontCenter)
            + float(double(fontSize)*-1.4)/2)
```

The affine translation also preserves the original arithmetic grouping.
The x origin subtracts a checked/truncated doubled outline width, with the
original INT32_MIN fallback. Each nonempty run delegates to existing
`render_measured_checkbox_text`, the recovered `f401` outlined-text renderer.
The original saves/restores each run, synchronizes its pending transform
inside that save, and sets font size twice. The candidate now preserves this
order; the earlier document-level outer save was not byte-identical and has
been removed.

`f2487` (`f_rqc`, decompile 445105) caches font bounds per descriptor, separate
from the global font-size cache. On a cache miss it synchronizes a pending
measurement-surface transform, changes that surface's font size, retrieves
bounds and restores the preceding font size. `TextRun` owns the descriptor
cache; width invalidation leaves it intact. The typed
`TextDocumentMeasurementSurface` service preserves those Canvas commands
without exposing the original object layout. Callers that require exact
measurement-surface side effects supply it through
`TextDocumentView::measurement_surface`.

## Verification And Gaps

The independent original probe is:

```sh
node tools/client/recovery/text-document-probe.mjs --out /private/tmp/florr-text-document-observation.json
```

It verifies both original digests, adds exports only, and preserves original
code, data, imports and table. A deterministic measurement host returns
Unicode-code-point count times font size times 0.5; fallback font bounds are
used. Twelve fixtures produce 48 draws covering empty spans/atoms, literal
tags/newlines, style merging, positive/zero/negative outline, mixed sizes,
16px toolbar text, explicit multiple lines, all vertical modes, all
horizontal modes and a nonidentity affine. This observes the original under
the declared host fixture, not a real browser font or production UI path.

`tests/client/text-document-core.test.cpp` passed native ASan/UBSan and actual
Emscripten/Node execution at `-O2 -Wall -Wextra -Werror`, with no exceptions,
no RTTI, strict floating arithmetic and contraction disabled for the SDK. It verifies
ownership, style merging, extent/cache invalidation, exact expected command
bytes for observed mixed-size vertical positions, horizontal positioning and
single-run vertical-mode behavior. It also checks per-descriptor font-bound
cache misses and measurement-surface transform/font restoration.

The candidate differential reuses the existing original observation:

```sh
node --test tests/client/text-document-probe.test.mjs
node tools/client/recovery/text-document-candidate-probe.mjs --out <new-report.json>
```

Both native and Emscripten/Node pass all twelve fixtures and 48 draws,
comparing extents and complete command bytes, including measurement-surface
changes. Passing reports:

- `reports/client/text-document-differential-2026-12-29.json`,
  SHA-256 `d6fde12f73387164ad2758247874b82449ee530c9d9f4f22841169dc9eae57c0`.
- `reports/client/text-document-emscripten-differential-verified-2026-12-29.json`,
  SHA-256 `1110a9e9db6838e5133b59a643508a0408b21b2213dd653d89bf5876f4698fd2`.

Real-font pixel comparison, generic `f528` markup/attachments, `f2239`
tooltip wrapper and natural homepage integration remain unverified. The
renderer change also requires the calling homepage scenes to retain their
own regression acceptance; local text fixtures do not replace it.
