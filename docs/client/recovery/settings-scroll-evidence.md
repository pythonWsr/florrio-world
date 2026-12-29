# Settings Scroll Motion

## Scope

`client/ui/settings_scroll.*` restores the numerical motion stage for the
configuration used by all four Settings tabs: width fit and disabled zoom.
It uses named fields and the SDK's `std::expm1`, `std::log`, `std::pow` and
`std::nextafter`. It does not reproduce the original memory layout or replace
any standard-library implementation.

The input router must supply normalized, previous-minus-current movement for
one captured pointer. Acquisition supplies a zero delta. Pointer ownership,
multi-pointer capture, shape clipping, scrollbar drawing and the page route
are separate dependencies.

## Original Evidence

Selected Wasm SHA-256:
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.

The supplied `agent/client-analysis/index.py` and WABT decompile were used
together. Function 641 preserves double elapsed time, float state stores,
separate target/display coordinates and the following order:

1. Clear the activity flag on an input-generation mismatch, retaining the
   last activity timestamp. Its separate zoom gesture pair is outside this
   component's disabled-zoom numerical boundary.
2. Apply pointer movement; touch mode filters velocity with the exact
   double constant `-0x1.b6b7d3a7ff01ep-7`.
3. Without a pointer, touch mode integrates velocity before applying friction
   `-0x1.9e4b5e24748fcp-8`.
4. Desktop wheel distance uses the previous scale, then adopts the new
   width-fit scale. The smaller fit ratio selects the wheel axis.
5. Compute nonnegative overflow. Desktop clamps both target and display;
   touch first eases the target to bounds, then applies rubber-band powers.
6. Smooth display coordinates with the original direct/scrollbar-dependent
   rates. Finally clamp horizontal display only for Settings' width-fit mode.

WAT queries from `agent/client-analysis/`:

```sh
python3 index.py ../../reference/52618cae/client.wasm fn 641 210 75
python3 index.py ../../reference/52618cae/client.wasm fn 641 580 230
python3 index.py ../../reference/52618cae/client.wasm fn 641 1800 250
```

The four config locations are recorded only in the analysis probe. Each
constructor supplies mode 1, zoom false, then floats `8,0,8,-1,-1,1`.
Only the first 28 bytes are copied by function 641; the final 1 is a caller
layout cap. Function 639 statically confirms horizontal and vertical track
identities. Its new vertical capture has an apparent coordinate asymmetry,
so scrollbar input has not been implemented from symmetry assumptions.

## Validation

```sh
node --test tests/client/settings-scroll-probe.test.mjs
node tools/client/recovery/settings-scroll-probe.mjs \
  --out reports/client/settings-scroll-motion-differential-new.json
```

The unchanged-body original probe constructs the real Settings owner, calls
the original rectangle builder and invokes the entire original motion
function. All 7,572 existing function bodies remain unchanged. Candidate
results are compared as float/double bits, including timestamps and flags.

Passing report:
`reports/client/settings-scroll-motion-differential-2026-12-29-v2.json`.
It contains 1,692 cases and zero mismatches: desktop/touch, three viewports,
three content extents, six elapsed times, wheel ownership, stale generation,
direct interaction, scrollbar rates, one-pointer drag and overscroll.

The retained v1 report has 216 mismatches, all confined to the last activity
timestamp. It incorrectly cleared that timestamp on stale input. The WAT
query above established that the original clears a different zoom gesture
pair; v2 corrects the named-state behavior without copying that layout.

Strict native O2, ASan/UBSan and pinned Emscripten/Node core tests pass.
The latter uses the prepared frozen cache, no exceptions/RTTI, strict FP,
a 1 MiB stack and overflow checking. The core test also checks a 200-frame
inertia/rebound sequence and activity-clock call counts.

These are subsystem checks, not complete Settings, browser pixels, natural
touch capture, account authorization or homepage acceptance. No Ready action
or live server operation is invoked by this probe.
