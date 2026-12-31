# Shared Petal Card Foundations

Date: 2026-12-30. These are semantic components, not a complete card renderer
or a visible Inventory page. Authority is the frozen
`reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
Evidence is local WABT inspection and original-Wasm execution, not REA Evidence.
No current-server implementation supplies semantics.

## Independent Motion Channels

`ui/petal_card_motion.*` owns three float states: badge scale, quantity alpha
and tooltip alpha. Their steps stay separate because the original renderer
draws and performs live reads between them. Combining them into one eager
frame update would change execution order.

Each channel promotes its stored float to double, uses the original
`expm1`/clamping expression and double `nextafter`, then stores a float.
The nextafter result may narrow back to the previous float; that behavior
is preserved. Visibility compares the promoted stored float with the
double threshold `0.0001`. The quantity target uses signed
`quantity > 1 || secondary_quantity > 0`.

The probe appends three contiguous slices from original function 533:

| Channel | Original Byte Range | Double Rate |
| --- | --- | --- |
| Badge | `[0x4b8fb, 0x4b986)` | `-0x1.b6b7d3a7ff01ep-7` |
| Quantity | `[0x4bff8, 0x4c09c)` | `-0x1.54b21989e4c18p-5` |
| Tooltip | `[0x4c1d2, 0x4c25b)` | `-0x1.5ea0304af4705p-6` |

Each appended body reuses the original local declarations and adds one
function-end opcode. All 7,572 original bodies remain byte-identical.
Original expm1/nextafter execute, with no host import.

Each target passes 1,299 frames with zero mismatches, including signed
extremes, cutoff neighbors, nonfinite/tiny times, raw float bits and a
360-frame continuous skip/retention sequence. Comparison is exact float
bits except equivalent NaN payloads:
`reports/client/petal-card-motion-differential-{native,sanitized,sdk}-v1-20261230.json`.
Independent native ASan/UBSan and pinned-SDK core programs also pass.

## Shared Quantity Formatting

`ui/tooltip_quantity.*` restores whole original function 1264, shared by
card quantity labels and tooltips. The runtime owner caches the first
translated grouping base and its wrapping 32-bit square. Suffix templates
remain current-catalog reads on every format call. A second formatter is a
new runtime lifetime, not a per-card object.

The grouping parser uses standard `std::from_chars<uint32_t>` base 10:
decimal prefixes and leading zeros are accepted; whitespace, plus/minus,
missing digits and overflow fail to the original fallback 1000.
The parsed bits are then interpreted as signed i32. All threshold
comparisons and integer divisions are signed; multiplication wraps.
Zero-divisor and signed-overflow divisions explicitly trap instead of
invoking C++ undefined behavior or silently clamping malformed input.

Below the grouping base, the original prints an integer and uses Group0.
Below its square it uses Group1: exact multiples are integers, other values
below wrapping `base * 10` use standard `snprintf("%.1f")`, and remaining
values use the truncated integer quotient. Larger values use the signed
quotient by the square and Group2. Translation receives one string argument.
At most 31 translated bytes are retained, even if this splits UTF-8; embedded
NUL bytes remain in the length-delimited result. Later C-string consumers
must use the prefix before the first NUL.

The observer exports the whole unchanged original function and its key/
translation helpers. Custom fixtures supply template string views in the
initialized original locale table; no original code or data section is
rewritten. All 32 output bytes compare, including the terminating NUL and
untouched sentinel bytes.

Each target passes 6,680 outputs with zero mismatches across seven embedded
locales, decimal rounding boundaries, signed limits, wrapping bases,
parser failures/prefixes, cached-base/current-suffix sequences, long text,
embedded NUL and split UTF-8. Five malformed-base cases verify matching
nonreturn separately:
`reports/client/tooltip-quantity-differential-{native,sanitized,sdk}-v2-20261230.json`.
Independent native ASan/UBSan and pinned-SDK core programs also pass.
The retained quantity reports precede the optional typed measurement adapter
added to the original-text probe host. Its default behavior is unchanged;
the final focused rerun covers the formatter, quantity and Account callers.

## Title Fitting

`ui/petal_card_title.*` reuses the existing `MeasuredText`/`TextMeasurer`
owners. It tries float scales 14 down through 6, computes float
`side * scale / 70`, and invalidates the width only when that font differs
from the stored font. It reports any font change so the caller can
invalidate the separately owned draw cache.

WAT lines 113923-114031 confirm that outline padding is based on
`2 * trunc(2 * font_size * outline_ratio)`, with the original checked
conversion and wrapping shift, not the apparent width-plus-outline
expression caused by decompiler variable reuse. The fit adds this padding
in float and tests strict double `side * 0.85 > padded_width`.
Unordered fit comparisons exhaust all nine sizes.

The observer appends the exact original slice `[0x4b6a5, 0x4b767)` from
function 533. A wrapping void block recreates the slice's existing parent;
its original branch instructions and all 7,572 original bodies remain
unchanged. Original text measurement function 389 executes against the same
declared typed width callback as the candidate. Final font bits, width-cache
and draw-cache gates, plus ordered callback font/width bits compare.

Each target passes 740 fits with zero mismatches, covering primed/unprimed
and enabled/disabled caches, repeated fitting, strict threshold neighbors,
outline quantization, binary/UTF-8 text and exceptional floats:
`reports/client/petal-card-title-differential-{native,sanitized,sdk}-v2-20261230.json`.
Independent native ASan/UBSan and pinned-SDK core programs also pass.
Actual browser font pixels and drawing remain separate.

## Title Translation, Gates And Placement

`prepare_petal_card_title` uses named frame fields and the existing catalog,
measured text and affine types. Type zero or a hidden title returns without
changing dirty state, text, font or either cache. A visible dirty title clears
dirty before translation, supplies one full tag-15 petal argument including
type and rarity to `UI/Petal/Name`, and compares all length-delimited bytes.
Embedded NUL does not truncate this title. Only changed text invalidates its
width and reports draw-cache invalidation. Fitting still runs when translated
text is equal.

A clean visible title skips translation/fitting, but still measures and places
the retained text. Its local x is double `0 - padded_width * 0.5` narrowed to
float. The body y narrows double `float(side * 0.5) + double(side) * -18 / 70`;
the font-line offset separately narrows double `font * -1.4`, before the final
double sum and float narrowing. Parent affine identity composition and
translation preserve the original association, zero products and narrowing.
Nonfinite parent values cannot be simplified away. The helper returns the
draw-call transform without mutating the parent.

The state observer appends unchanged function-533 slices
`[0x4b555,0x4b8cb)` and `[0x4b8d2,0x4b8fb)`. It observes placement instead of
calling f401, then executes the original affine restore. All 7,572 original
bodies and all sections except appended functions/exports remain byte-identical.
Original locale initialization, key lookup, translation, string ownership and
measurement execute. The original parent affine is checked byte-for-byte
after every call.

Native, ASan/UBSan and pinned SDK each pass 1,075 states with zero mismatches:
`reports/client/petal-card-title-state-differential-{native,sanitized,sdk}-v2-20261230.json`.
Coverage includes seven locales, full petal/rarity arguments, independent
primed width/draw cache gates, hidden-to-visible sequences, clean retained
text across side/template changes, strict width neighbors, binary/UTF-8/NUL
templates, and exceptional side/font/outline/parent values. Ordered
measurement results and float/double bits compare exactly except equivalent
NaN payloads. Separate core programs pass native ASan/UBSan and pinned SDK.
The first development custom-template driver used the wrong resource
separator; the final driver uses the catalog format and asserts successful
loading. No production semantics were changed for that fixture correction.

The preparation-only probe is retained separately from the integrated
drawing check below. Final preparation reports use
`petal-card-title-state-differential-{native,sanitized,sdk}-v3-20261230.json`;
their 1,075 states still pass after extending the optional probe host.

## Title Drawing

`ui/petal_card_title_renderer.*` composes the verified preparation helper
with the corrected shared measured-text draw helper. A hidden/type-zero
title issues no drawing. A visible title compares the placement affine
against the supplied synchronized transform by its six float bit patterns,
including signed zero and NaN payloads, and supplies a pending transform
only when different. Parent state remains immutable; the separately owned
draw-cache invalidation result is returned to the card.

The integrated observer appends the one unchanged contiguous original
function-533 slice `[0x4b555,0x4b8fb)`, including the original f401 call and
the original affine restoration. No instruction inside the slice is
replaced. All 7,572 original bodies remain byte-identical. Whole original
translation, fitting, width measurement and drawing execute.

Native, ASan/UBSan and pinned SDK each pass 1,078 states with zero mismatches:
`reports/client/petal-card-title-renderer-differential-{native,sanitized,sdk}-v3-20261230.json`.
The preparation cases now also compare exact Canvas commands, full
measurement order and width/draw/dirty states after drawing. Added fixtures
check bit-equal synchronized transforms, signed-zero differences and a
nearby translation. The parent affine restores byte-for-byte in the original.
This integrated run uses fallback bounds and an ordinary non-raster parent;
the direct whole-text probe separately covers native bounds and their cache.
Independent renderer core programs pass native ASan/UBSan and pinned SDK.

The shared text correction and its direct 620-draw differential are documented
in [Measured Text Drawing](measured-text-draw-evidence.md). Title drawing is
now restored for this bounded context, not the card's image/surface cache,
constructor/dirty-marking callers or complete page lifecycle.

### Constructor Entry Point

Static follow-up identifies the shared card constructor as f466, decompile
lines 117619-117703 and WAT lines 68793-69039. It starts with title visible,
dirty set, empty title text, font 16 and outline ratio
`0.11999999731779099f`, then applies the supplied side. It also registers the
card in a runtime-owned live list. The lifecycle continuation below now
verifies this constructor's recovered state and membership; side setters,
other list consumers and resource owners remain separate.

## Quantity Label Composition And Placement

`ui/petal_card_quantity.*` consumes the runtime-owned formatter only after
the caller has reached the quantity visibility/alpha branch. It formats the
primary quantity first. Signed `secondary_quantity > 0` then formats a second
quantity and combines their C-string prefixes with `/`; otherwise it prefixes
the first with `x`. Bytes after the first NUL are not displayed. Percent signs
and UTF-8 bytes are ordinary text. Each formatter output is at most 31 bytes,
so the composed result is at most 63 bytes.

The helper compares final bytes and length before changing `MeasuredText`.
Equal text preserves both independently declared width/draw cache gates.
Changed text invalidates the width cache and returns draw-cache invalidation,
without changing the font. This is the quantity-specific use of whole
original function 539, not a replacement printf implementation.

The placement operands retain float `side * 0.5 + -8`, double
`side * -0.36666` narrowed to float, and the original float rotation
`0x1.921fb6p-2`. They are arguments to the still-unrecovered rotated-text
drawing owner, not final Canvas coordinates.

The observer appends two unchanged original function-533 slices:
`[0x4c110,0x4c173)` for formatting/update and `[0x4c177,0x4c198)` for
placement operands. Observation-only setup declares the original caller
locals and scratch space; the suffix stores results. All 7,572 original
bodies and other sections remain byte-identical. Whole original functions
1264 and 539 execute, including translation, printf and string assignment.
Custom template fixtures retain a separate embedded-English fallback.

Each target passes 2,024 labels with zero mismatches, comparing all text
bytes, independent cache gates, retained font bits and placement float bits
(except equivalent NaN payloads):
`reports/client/petal-card-quantity-differential-{native,sanitized,sdk}-v1-20261230.json`.
Coverage includes seven locales, signed boundaries, absent/positive secondary
counts, equal/different text, embedded NUL, split UTF-8, 31-byte limits,
runtime grouping cache/current suffixes and exceptional side/font inputs.
Independent ASan/UBSan and pinned-SDK core programs pass.

The first development observer wrote placement results through a scratch
local that the original secondary-count branch reuses. The final observer
writes through the stable scratch owner; the arithmetic was not changed.
The initial empty-template fixture also failed to retain the original's
separate English fallback. Both fixture issues are corrected in the final
reports. The enclosing alpha branch/live rereads, transforms and drawing
remain outside this comparison.

## Previous Delivery

All four modules enter the explicit browser source list. Final diagnostic/release
artifacts are `build/client/petal-card-{diagnostic,release}-20261230-v5`.
Their manifests contain 127 translation units and 1,201 dependencies. Runtime
client artifacts remain only generated `client.mjs` and `client.wasm`.

The final retained build/owner/runner/packaging suite passes 115/115:
`reports/client/petal-card-retained-browser-20261230-v5.log`.
The full core suite exits 0 with 30 Node tests and 170 Emscripten programs:
`reports/client/petal-card-core-20261230-v5.log`.
The final focused original run passes all six probes, including the default
Account text host and both retained quantity users:
`reports/client/petal-card-focused-probes-20261230-v5.log`.
Offline startup and trusted Guest touch input pass desktop, DPR2 and
rotated phone:
`reports/client/petal-card-offline-20261230-v8/report.json`.
Desktop startup and phone-pressed screenshots were inspected. The first v5
browser attempt failed at sandbox HTTP listen; approved v8 is the counted run.

At that checkpoint card construction and dirty-marking callers, image and surface caches,
live petal rendering, badge/quantity/tooltip drawing, group backdrops and
page/input/equip/drag ownership remain open. No Inventory screen, complete
homepage equivalence, authorization acceptance, Ready action or production
switch is asserted.

```sh
node --test tests/client/petal-card-motion-probe.test.mjs \
  tests/client/petal-card-title-probe.test.mjs \
  tests/client/petal-card-title-state-probe.test.mjs \
  tests/client/petal-card-quantity-probe.test.mjs \
  tests/client/tooltip-quantity-probe.test.mjs
node tools/client/recovery/tooltip-quantity-probe.mjs \
  /private/tmp/tooltip-quantity-sdk-report.json --emscripten
```

## Card Lifetime And Descriptor Updates

`ui/petal_card.*` now owns named card state, three standard string/measured-text
owners and the previously recovered motion channels. Constructor defaults
include visible title/background, dirty title, supplied side, slot `-1`,
primary quantity `1`, secondary quantity `0`, empty title/badge text and the
original initial quantity bytes `"2x"`. All three fonts start at `16` with
outline `0.12f`; independent width/draw caches and motion start clear.
Title preparation reuses the verified helper and propagates its separate
draw-cache invalidation.

`PetalCardRegistry` expresses the card membership subset using `std::list`,
not an intrusive layout reproduction. Insertion preserves order; removal
and move are constant time. A move replaces the existing membership in
place and uses ordinary standard-library moves for text. Clearing or
destroying the registry detaches surviving cards without resetting their
state. Registration is declared before text, so RAII releases membership
after text destruction. Detached and moved-from registrations retain no
invalid iterator. The original list also registers non-card dirty owners;
this component does not yet replace that whole shared invalidation system.

Whole unchanged original functions 466 (construction), 432 (move) and 7241
(runtime detach) execute in the differential. Function 538 is **not a pure
card destructor**: it first destroys the following interaction child.
The fixture explicitly supplies an inert companion and observes whole
aggregate destruction. It does not claim recovery of that child's constructor.

`PetalCard::set_descriptor` compares type and rarity before mutation.
A changed descriptor marks the title dirty but retains its text, font and
measurement caches until drawing. A side equal to `-1` or type zero skips
quantity-font changes. Otherwise float `side * 16 / 60` changes only the
quantity font, invalidating its width and draw caches only when unequal.
Title translation remains deferred, including when hidden. The unchanged
function-1194 slice `[0xd8bad,0xd8c52)` supplies the descriptor update;
two original enclosing blocks are closed by the observer before returning.
The subsequent fixed-side update and background visibility are excluded.
All 7,572 original function bodies and all original data remain unchanged.

Each target passes 5,309 observations with zero mismatches:
`reports/client/petal-card-lifecycle-differential-{native,sanitized,sdk}-20261230-v3.json`.
The first 381 observations cover lifecycle; the remainder check descriptor
sequences across independent cache gates, equal/repeated/zero descriptors,
negative/sentinel/tiny/overflowing sides, signed zero, NaN and infinities.
The original registry order/count and bidirectional consistency are checked
after every operation. Heap-backed strings exercise move and release.
Native ASan/UBSan and pinned-SDK core executables pass independently.
Allocator internals, allocation counts and non-card invalidation are not compared.

Final focused probes pass lifecycle/descriptor and complete measured-text
drawing (2/2):
`reports/client/petal-card-lifecycle-focused-20261230-v3.log`.
Retained title state/drawing probes also pass (3/3 including lifecycle):
`reports/client/petal-card-lifecycle-focused-20261230-v2.log`.

## Previous Lifetime Delivery And Limits

Final artifacts are
`build/client/petal-card-lifecycle-{diagnostic,release}-20261230-v3`,
with 129 explicit translation units and 1,206 dependencies per manifest.
Only generated `client.mjs` and `client.wasm` are runtime client artifacts.

| Artifact | SHA-256 |
| --- | --- |
| Diagnostic Wasm | `6e266f7f7b9a685deb6ab13536219990da48983ef5a18e722344f748403bd1de` |
| Release Wasm | `ca2e2c3624a63660dc5ced9279da27ced6ea0424f243de35c761ccba10b9ad75` |
| Diagnostic JS | `8177f2d6c50f63de81d0c62276e3ae31316aeb19074ca665ff751c2c484cfcb8` |
| Release JS | `1456df26374fbf2a65fc3cef9f3812f632cbee32196e0314089bea4ffb6b10a8` |

The release Wasm is byte-identical to the preceding floating-circle candidate:
the new card owner is not wired into a page and is removed by release linking.
This is not a new visible Inventory feature.

The retained diagnostic/release build/owner/runner/packaging suite passes
209/209:
`reports/client/petal-card-lifecycle-retained-browser-20261230-v3.log`.
Offline startup, embedded resources, changing pixels and trusted Guest touch
pass desktop, DPR2 and rotated phone:
`reports/client/petal-card-lifecycle-offline-20261230-v3/report.json`.
Desktop and phone-pressed screenshots were inspected. The earlier v1
attempt failed at sandbox HTTP listen; v2 and final v3 are successful runs.
No Ready action occurred.

The first full core run found two pre-existing test integration gaps after
the shared measured-text correction: the toolbar's uncached font-center
tooltip expected two bounds calls instead of layout/stroke/fill's three,
and the standalone checkbox test did not link `text_measurement.cpp`.
Both test configurations are corrected; the toolbar SDK rerun passes.
The complete corrected core rerun exits 0 with 30 Node tests and 172
Emscripten core programs:
`reports/client/petal-card-lifecycle-core-20261230-v3.log`.

Side setters, global dirty notifications, image/surface ownership, live petal
resolution/drawing, badge/quantity/tooltip drawing, group backdrops and full
page/input/equip/drag lifetime remain open. No Inventory screen, complete
homepage, original authorization acceptance or production switch is asserted.

```sh
node tools/client/recovery/home-server.mjs \
  --candidate build/client/petal-card-lifecycle-release-20261230-v3 \
  --native build/world_host_dev --port 0
node tools/client/recovery/petal-card-probe.mjs \
  /private/tmp/petal-card-native-report.json
```

## Side Updates And Shared Rotated Drawing

`PetalCard::set_side` now marks the title dirty only when the supplied side
compares unequal. Type zero leaves the quantity font alone. A nonzero type
sets float `side * 16 / 60` and invalidates the independent quantity width
and draw caches only on a font change. In contrast with descriptor updates,
changing the side to `-1` is not skipped. Equal `+0/-0` sides retain the
stored sign; NaN compares unequal. Construction and descriptor changes
reuse the same high-level quantity-font helper.

The additional observer executes the unchanged function-1194 side-update
slice `[0xd8c52,0xd8cb3)`. Its setup restores the two enclosing blocks and
loads the current side and type into the original caller locals; its suffix
returns the supplied owner. This is the original fixed-60 caller, not a
rewritten parameterized Wasm setter. The generic formula is also checked
by the independent candidate core test; other side-setting callers remain
to be integrated.

All 7,572 original function bodies and original data remain unchanged.
Native, ASan/UBSan and pinned Emscripten each pass 6,717 lifecycle,
descriptor and side observations with zero mismatches:
`reports/client/petal-card-side-differential-{native,sanitized,sdk}-20261230-v1.json`.
This extends the previous 5,309-observation checkpoint with changed/equal
side updates across the descriptor/cache/numeric fixtures.

The full shared centered/rotated text wrapper is separately restored and
compared with whole original function 987:
[Centered And Rotated Text](rotated-text-evidence.md).
It closes the isolated quantity drawing transform, not the enclosing
quantity-alpha branch or a complete card renderer.

The following continuation now restores that enclosing non-raster quantity
branch, including the original live rereads, formatting, actual rotated
drawing and parent-alpha restoration:
[Quantity Drawing](petal-card-quantity-renderer-evidence.md).
Its 700-draw differential passes native, ASan/UBSan and pinned Emscripten.
The preceding transform-only boundary remains the scope of that older report.

The separate compact-number formatter used by badge drawing is now restored
with unsigned 64-bit grouping/cache semantics and unchanged-original
execution: [Grouped Quantity Formatting](grouped-quantity-evidence.md).
Pinned SDK outputs match exactly; the documented native libc negative-NaN
spelling difference remains visible in native/sanitizer reports.
The badge value/setter owner and its full drawing branch remain open.
The subsequent badge text-update/reset/fitting boundary is now restored
with a shared named outline-padding helper and original-Wasm comparisons:
[Badge Text Preparation](petal-card-badge-evidence.md).
