# Petal Card Layer Coordination

## Authority And Scope

This batch coordinates the previously recovered background, title, badge and
quantity renderers. Authority remains
`reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
No current-server implementation supplies expected behavior. Evidence is local
WABT inspection and focused candidate execution, not REA Evidence or a whole-card
original-Wasm differential.

The original f533 decompilation begins at line 127491 in the local generated
`/private/tmp/florr-client-52618cae.dcmp`. The common frame saves the input
affine, then the centered affine, before normalizing by `side / 70`.
The live-petal prefix around lines 128275-128300 applies local Y `-5` when the
title is enabled. The overlay tail around lines 129419-129815 establishes this
order:

1. Restore the saved centered affine.
2. Prepare and draw the title.
3. Step and draw the badge.
4. Step and draw the quantity label.
5. Step the tooltip channel and call its renderer when type and alpha permit.
6. Restore the original input affine and mark it dirty.

WAT lines 113755-113773 confirm that the first restore reads the centered
save, not the original input save. The badge channel precedes quantity in
WAT lines 114200-114943. Quantity drawing calls f987 at line 115102; tooltip
calls f2464 at line 115211. WAT lines 115213-115231 restore the input affine
and set the dirty byte without calling the matrix submission helper.
The temporary decompile/WAT files are navigation artifacts, not build inputs.

Two initial coordination assumptions were corrected during validation:
overlays use the centered affine rather than the input affine, and badge
drawing precedes quantity drawing. The first core run also found that title
preparation must consume `title_dirty`, not the independent draw-cache flag.

## Typed Ownership

Production modules:

- `client/ui/petal_card_layer_owner.hpp`
- `client/ui/petal_card_layer_owner.cpp`

`render_petal_card_layers` borrows the runtime background cache, catalog,
measurement owner, two formatters, and the independently recovered paint
structs. The card retains its title/quantity/badge text and motion state.
The owner introduces no heap-layout accesses, frozen fallback, placeholder
geometry, manual dispatch table or standard-library replacement.

One shared `PetalCardBackgroundPaint` carries the semantic local affine,
last synchronized Canvas affine, line-cap/join cache, alpha, path state and
color transform across layers. The callbacks borrow that state rather than
receiving a bare matrix. A callback that emits commands must keep the state
coherent with them. The live callback receives the normalized, optionally
title-shifted local frame. The tooltip callback receives the centered frame
and the already-stepped `card.motion.tooltip_alpha`.

The owner transfers shared Canvas state into each existing renderer. Text
helpers retain their save/restore semantics; the badge's path transform,
stroke, width and round-cap state remain current after its draw. Quantity
inherits that synchronized transform and restores alpha. The final
`restore_petal_card_frame` is intentionally lazy: it restores the semantic
input affine and marks it dirty, preserving the last synchronized matrix and
emitting no command.

`petal_card_canvas_transform` exposes the background module's existing named
local/parent composition without duplicating its float arithmetic.
The background renderer still supports and differentially verifies composed
frames. The new whole-layer coordinator explicitly returns `supported=false`
for composed-parent frames, before mutating state or issuing commands.
Composing a parent before overlay placement would change original float
association, so that integration is not silently approximated. Invalid input
rarity values are rejected at the same boundary.

The original badge value is a separate unsigned field, not the signed
quantity-label count. `PetalCard::badge_quantity` restores that distinction
and survives moves. It defaults to zero, matching f466 initialization.
Page-owned setters and producers remain separate work.

Missing layer dependencies are skipped. Their absent geometry is never
replaced. Independent motion channels still advance in original badge,
quantity, tooltip order, while unavailable text/catalog owners retain their
text and dirty state. Therefore successful coordination is not evidence that
all visible card resources have been restored.

## Integration

No CMake, shared host, browser or page files were changed by this batch.
Register `ui/petal_card_layer_owner.cpp` with the production semantic target
and register the new core test in the parent-owned test harness.

The intended page wiring is:

1. Populate the card descriptor, side, independent badge value, signed
   quantity counts and existing visibility flags from recovered page owners.
2. Supply the destination Canvas and uncomposed card-local frame.
3. Borrow one runtime `PetalCardBackgroundRenderer` and persistent formatters.
4. Supply recovered live-petal and tooltip owners through the typed callbacks.
5. Call `render_petal_card_layers`; check `supported` before treating the draw
   as a supported frame.
6. Route surface eviction/release to the shared background cache owner.

## Validation

`tests/client/petal-card-layer-owner-core.test.cpp` passes as native C++20,
native ASan/UBSan and Emscripten 6.0.10 programs. It verifies:

- Live callback before measurement; title before badge before quantity;
  tooltip after the text layers.
- Independent title dirty/draw-cache ownership and retained equal-text caches.
- Normalized/title-shifted live frame versus centered overlay frame at sides
  70 and 140, including a nontrivial affine.
- Re-reading title visibility after a live callback and restoring a temporary
  callback affine before the overlays.
- Shared line-cap/join state, preserved input affine, and lazy restoration.
- Absent callbacks/dependencies, type-zero gates and explicit unsupported
  composed/invalid-rarity frames.

The existing PetalCard core test also passes with added default/move checks
for the independent badge value.

The background helper refactor was rechecked by
`node --test tests/client/petal-card-background.test.mjs`: all 351 scenarios
and 577 original-Wasm/candidate draws still match. This rerun does not replace
the existing three-target background differential evidence.

## Remaining Boundaries

No live-petal or tooltip renderer was supplied here. Composed-parent
whole-layer coordination, whole-card differential command equality, browser
font/pixel equivalence, Inventory page lifecycle, authorization and complete
homepage acceptance remain open. This batch is a typed coordination module,
not a claim that the frozen client can already be removed.
