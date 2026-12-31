# Shared Card Quantity Drawing

Date: 2026-12-30. This closes the isolated non-raster quantity branch, not
the shared card's complete renderer or an Inventory page.

Authority is `reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
Evidence is local WABT inspection and original-Wasm execution, not REA
Evidence or semantics derived from the current server.

## Semantic Owner

`ui/petal_card_quantity_renderer.*` composes the existing high-level card,
runtime-owned quantity formatter, measured text, separate motion channel
and [centered/rotated drawing](rotated-text-evidence.md). It is invoked
between badge and tooltip drawing; it does not eagerly step either other
motion channel.

The branch first reads signed primary/secondary quantities, steps quantity
alpha and tests its stored float promoted to double against `0.0001`.
An invisible branch retains text, font, caches, parent alpha and drawing
state, and emits no Canvas command.

For visible quantity alpha other than exactly `1.0f`, it multiplies the
saved parent double alpha by the stored float, clamps with the original
ordered comparisons and emits a narrowed Canvas alpha command. It then
rereads both quantities. Side is read after this branch and before
formatting. These reads remain separate in the C++ owner.

The verified formatter updates the quantity text and independently
invalidates its draw cache only on changed bytes. Placement uses the
captured side, so later host measurement mutations do not change this
draw's position. The restored whole rotated-text wrapper performs its
own measurements, affine composition and drawing without mutating the
parent affine.

After drawing, parent alpha is always restored through the same ordered
clamp, including when quantity alpha was exactly one. This restoration
both updates the semantic parent alpha and emits its Canvas command.
Out-of-range parent alpha therefore does not necessarily retain its old
value. Negative zero remains negative; NaN remains NaN. No heap layout,
manual dispatch table or standard-library replacement enters production.

## Original Comparison

The observer appends the complete contiguous function-533 slice
`[0x4bff8,0x4c1d2)`. Only the enclosing scratch-owner local is supplied by
setup. Original exponential motion, visibility, alpha commands and live
rereads, whole quantity formatting/string assignment, whole function 987,
whole text drawing and parent-alpha restoration all execute unchanged.
Every one of the original 7,572 function bodies and all data sections
remain byte-identical.

Static navigation: decompile lines 129742-129790; WAT function 533 starts
at line 106834, and its quantity rate is at line 114965 in the local
WABT artifacts `/private/tmp/florr-client-52618cae.{dcmp,wat,dis}`.
Regenerate those temporary artifacts from the frozen original when needed.

Native, ASan/UBSan and pinned Emscripten each pass **700 drawings with zero
mismatches**:

`reports/client/petal-card-quantity-renderer-differential-{native,sanitized,sdk}-20261230-v2.json`.

Compared outputs include retained text bytes/font, independent width/draw
caches, motion bits, parent double alpha, exact Canvas commands, ordered
measurement calls and their command positions, and final live card inputs.
Parent drawing state is independently checked for restoration, except the
specified alpha clamp. Float/double bits compare exactly except equivalent
NaN payloads; Canvas float NaNs are canonicalized, not ordinary operands
or text bytes.

Coverage includes seven locales; signed counts; hidden/visible threshold
neighbors; negative, zero, tiny and nonfinite times; exceptional parent
alpha/font/side/outline/affine values; retained caches; palette transforms;
embedded NUL and bounded formatter text; measurement-host mutations;
and a 180-frame continuous fade/retention sequence. The empty custom
translation fixture preserves the original missing-key diagnostic and
English fallback. That diagnostic is retained in all three reports.

Focused original regressions pass 4/4:
`reports/client/petal-card-quantity-draw-focused-20261230-v1.log`.
This includes the quantity owner, retained composition, whole rotated text
and whole shared formatter. Independent native ASan/UBSan core assertions
pass in `/private/tmp/florr-card-quantity-renderer-core-sanitized-20261230-v3`.
An initial native probe needed the existing shared-test
`-Wno-unknown-attributes` flag; an initial core assertion used the wrong
Canvas save opcode. Both test-only issues are corrected in the counted runs.

The independent pinned-SDK core assertions also pass:
`/private/tmp/florr-card-quantity-renderer-core-sdk-20261230-v1.cjs`.

## Quantity-Drawing Candidate

The bounded candidate is
`build/client/petal-card-quantity-draw-{diagnostic,release}-20261230-v1`.
Both manifests have 131 translation units and 1,210 dependencies.

| Configuration | Wasm SHA-256 | JS SHA-256 |
| --- | --- | --- |
| Diagnostic | `5a469463fb989947c2c7952eed504331647a84940f22a9d0db11ab3b0fee2c6e` | `8177f2d6c50f63de81d0c62276e3ae31316aeb19074ca665ff751c2c484cfcb8` |
| Release | `ca2e2c3624a63660dc5ced9279da27ced6ea0424f243de35c761ccba10b9ad75` | `1456df26374fbf2a65fc3cef9f3812f632cbee32196e0314089bea4ffb6b10a8` |

The original card owner is still unwired, so release linking eliminates
it and the Wasm remains identical to the prior side/text candidate.
Runtime client delivery remains only generated `client.mjs`/`client.wasm`.

The retained browser run has 212/213 passing assertions:
`reports/client/petal-card-quantity-draw-retained-browser-20261230-v2.log`.
All 209 non-preview assertions pass. The only failure is real native-host
startup exceeding its old 15-second test deadline under load. After the
integration test opts into the already-validated configurable 120-second
deadline, all four preview/asset/deadline/cleanup assertions pass:
`reports/client/petal-card-quantity-draw-preview-regression-20261230-v3.log`.
The ordinary preview default remains 15 seconds.

Offline startup, changing pixels, embedded assets and trusted Guest touch
pass desktop, DPR2 and rotated phone:
`reports/client/petal-card-quantity-draw-offline-20261230-v2/report.json`.
Desktop startup and phone pressed screenshots were inspected. The initial
offline/combined attempts were blocked at sandbox HTTP listen; failed logs
are retained. The approved reruns are counted above.

The new preview was opened and screenshot-inspected without Ready:
`/private/tmp/florr-card-quantity-draw-preview-20261230-v1.png`.
It serves this candidate at `http://localhost:49904/`. The native host is
an independent interoperability target, never recovery authority.

## Remaining Boundaries

This observer declares an ordinary non-raster parent with fallback font
bounds. Native font-bound behavior has a separate whole-text comparison.
Card surfaces, petal renderer ownership, badge/tooltip drawing, global
dirty notifications, full cell/group rendering and page/input/equip/drag
lifetimes remain open. No visible Inventory screen, complete homepage
pixels, original authorization equivalence, Ready action or production
replacement is claimed.

Static follow-up seeds, not implementations:

- Original function 765 resolves the preferred/alternate descriptor,
  prepares current render configuration, releases a cached petal owner
  on descriptor/configuration changes, and lazily constructs its renderer.
- Function 1589 supplies that render configuration; the independent field
  meanings and complete upstream ownership still need tracing.
- Function 1590 selects the live configuration owner or a lazy fallback.
  Its fallback also depends on profile state. Copying its original layout
  would not recover the required high-level ownership.

```sh
node --test tests/client/petal-card-quantity-renderer-probe.test.mjs
node tools/client/recovery/petal-card-quantity-renderer-probe.mjs \
  /private/tmp/card-quantity-new-report.json --emscripten
```
