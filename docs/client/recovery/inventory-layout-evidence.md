# Inventory Layout

Date: 2026-12-30. Isolated high-level layout owners, not an Inventory page.
Authority is the frozen `reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
These are local WABT/static and original-Wasm execution observations, not
REA Evidence. No server implementation supplies semantics.

## Type Groups

`ui/inventory_type_layout.*` recovers whole original functions 1457 and
2052. The backdrop scans rarities 0 through 9, in profile/raw/search order.
Raw ownership is unsigned nonzero; used quantities do not suppress it.
The group still measures all ten member cells, ordered 0 through 7,9,8,
and combines their extents with the backdrop. A member uses the separate
search/profile/signed-raw/signed-wrapping-difference availability predicate.

`ui/inventory_grid_layout.hpp` shares the recovered square-grid traversal
with the rarity layout. Wrapping uses minimum width, permits an oversized
first cell and remeasures an overflow cell on the following row. Remaining
minimum and maximum heights subtract completed row heights independently.
Zero extents and unordered NaN comparisons are retained. Storage vectors
retain capacity and the first measurement persists until invalidation.

Whole unchanged originals pass 2,172 frames per target with zero mismatches:
`reports/client/inventory-type-layout-differential-{native,sanitized,sdk}-v2-20261230.json`.
The v2 reports cover the shared-grid extraction. The previous v1 passed
before that refactoring and is retained as historical evidence.

## Rarity Groups

`ui/inventory_rarity_layout.*` recovers whole original functions 1456,
2049, 2050 and 2051. Original 2227 constructs the declared persistent
stores in the observer. Only its standard memcpy import is permitted.

The title predicate scans immutable sorted types. For each type it reads
availability, search and availability again. A title may therefore appear
without a member cell in the retained content tree. The title contributes
height 25 and width `max(constraint - 20, 0) + 20`. The grid is placed below
it. The ten-group vertical store and each group/grid retain independent
measurement layers; the exposed owner invalidates them together.

Whole unchanged originals pass 2,080 frames per target with zero mismatches:
`reports/client/inventory-rarity-layout-differential-{native,sanitized,sdk}-v1-20261230.json`.
Both probes compare exact float bits except equivalent NaN payloads. Cases
cover sparse/dense ownership, signed high-bit counts, fully reserved cells,
search mismatches, absent profiles, extreme constraints and retained caches.
Independent native ASan/UBSan and pinned-SDK core tests also pass.

## Delivery Boundary

Both modules enter the explicit browser source list, but no Inventory page
owner consumes them yet. Diagnostic/release builds record 122 translation
units and 1,190 dependencies. Release removes unwired code, so its generated
JS/Wasm remain byte-identical to the preceding cell candidate. Runtime client
artifacts are still only `client.mjs` and `client.wasm`.

The retained build/owner/runner/packaging suite passes 115/115:
`reports/client/inventory-layout-retained-browser-20261230-v1.log`.
Offline startup and natural mouse Guest input pass three viewports:
`reports/client/inventory-layout-offline-20261230-v1/report.json`.
Desktop and rotated-phone screenshots were inspected. These checks do not
establish Inventory drawing, input, complete homepage equivalence or
authorization acceptance. Production remains frozen; Ready was not clicked.
