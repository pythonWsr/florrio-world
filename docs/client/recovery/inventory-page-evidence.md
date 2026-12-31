# Inventory Page Outer Owner

Date: 2026-12-31. This is a typed outer-owner slice, not a claim of complete
Inventory visual equivalence.

## Frozen artifact observations

The frozen build is `reference/52618cae/client.wasm` with SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
The persistent Inventory update is function `2227` (`f_rgc`, decompile lines
358007-359552). It is called twice from the large homepage frame owner
(`f_rve`, function `3969`) at decompile lines 591874 and 592243. The update
invalidates retained card state, synchronizes rarity/type containers, and
rebuilds the active descriptor list; it is not itself a page shell.

The layout helpers used by the original owner are:

- `1456` / `1457`: rarity and type layout measurements.
- `2049` / `2050` / `2051` / `2052`: square-grid measurement, availability
  prefix, and type-cell visual measurement.

The repository already contains typed restorations of those helpers in
`ui/inventory_rarity_layout.*`, `ui/inventory_type_layout.*`,
`ui/inventory_grid_layout.hpp`, and `ui/inventory_cell.*`.

## Candidate owner

`ui/inventory_page.*` now owns:

- open/close alpha motion and the close target;
- persistent `InventoryContent`, `InventorySearch`, and `InventoryTypeOrder`;
- rarity/type measurement owners and explicit invalidation;
- a borrowed `InventoryCellSource` callback for decoded profile quantities and
  controller reservations;
- scroll-wheel and gesture ownership through `InputRegistry`;
- card hit targets and a typed equip/release callback;
- an explicit `supported` result for the card-image renderer boundary.

The page does not inspect server implementation details or write raw Wasm
addresses. The profile source, sorted type order, quantities, card renderer and
equip action are all callbacks supplied by the surrounding homepage owner.

## Unsupported boundary

The frozen call chain constructs live petal/card renderers and their resources
inside the same homepage frame owner. That renderer dependency is not yet
recovered as a complete, image-backed owner. When `draw_card` is absent, the
candidate reports `supported=false` and draws no placeholder petal geometry.
When it is present, the page delegates card pixels without replacing the
renderer or inventing an asset.

This slice therefore establishes page lifetime, persistent semantic state,
layout, input routing, and callback order only. It does not establish frozen
versus candidate browser pixels, complete drag/equip wire behavior, or
production homepage integration.

## Validation

`tests/client/inventory-page-core.test.cpp` covers:

- motion visibility and interactive threshold;
- profile/quantity-driven content population;
- persistent search filtering;
- callback-backed card rendering;
- close transition and target release.

The test is native-only in this slice. No frozen Wasm patch is used because the
outer owner has not yet been isolated from `f_rve`; the existing function-level
Inventory probes remain the authoritative frozen comparisons for content,
layout, search, cell and reservation semantics.
