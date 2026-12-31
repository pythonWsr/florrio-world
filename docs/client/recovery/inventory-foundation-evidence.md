# Inventory Foundation

Date: 2026-12-30. These are isolated high-level modules, not a working
Inventory page. No server source, current-server rule or synthetic display
defines recovered behavior. Production still uses the frozen client.

## Authority

Original `reference/52618cae/client.wasm` SHA-256:
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
Local WABT decompilation SHA-256:
`1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
Local WAT SHA-256:
`0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
These are local static analysis and original-Wasm execution, not REA Evidence.

| Function | Decompilation Start | Absolute WAT Start | Recovered Boundary |
| --- | --- | --- | --- |
| 581 / 1080 | 134103 / 191140 | 129302 / 326131 | Used quantities and effective stored equipment. |
| 462 / 782 | 108195 / 157498 | 37122 / 213662 | Type ordering and localized-name comparator. |
| 557 | 131053 | 119659 | Persistent search texts and byte substring match. |
| 2227 | 358007 | 902383 | Update both persistent content stores. |
| 721 | 149788 | 183988 | Cell eligibility and double-precision scale prefix only. |

Original-function numbers, tree layouts and raw addresses occur only in
analysis/test tools, not these production C++ modules.

## Used Quantities

`ui/inventory_used_quantities.*` separately models controller reservations,
active-world/reference availability, optional players, twenty stored pairs
and dynamic primary-slot capacity. Controller tags 0/1 do not reserve;
tags 2 through 8 do. An unmatched unavailable controller is ignored.
A matching unavailable controller preserves the original fatal boundary.
The final observer permits only the original abort import, returns from
that test host and observes the following unchanged unreachable. Native,
sanitized and SDK candidates terminate without producing a result. This
checks nonreturn, not identical browser crash presentation or signal identity.

Only primary Mimic slots substitute their predecessor's raw type. They keep
their own rarity, do not recursively resolve a preceding Mimic and use the
original metadata exclusion set. The world counts twice its dynamic primary
capacity, not all twenty slots unconditionally.

Whole original functions 581/1080 and unchanged metadata dependency 429
pass 5,531 comparisons each in native, ASan/UBSan and pinned SDK execution:
`reports/client/inventory-used-quantities-differential-{native,sanitized,sdk}-v4-20261230.json`.
The final tool feeds a regular temporary input file because synchronous SDK
stdin prematurely ended two pipe-fed attempts (1,168 and 2,433 rows).
Those attempts did not pass; the final three targets each read all 5,531.
Controller producers, equip operations and their lifetimes remain separate.

## Type Order And Search

`ui/inventory_type_order.*` owns a lazy, explicitly invalidated list of
types 1 through 118. Each SortName translation receives a full petal Type
argument with rarity 0 (tag 15), not BaseType. Keys use the verified
normalization library, followed by stable ascending unsigned-UTF-8
lexicographic ordering. The candidate computes each immutable key once per
rebuild. Whole original 462/782 checks cover seven locales, names, keys,
comparator samples and dirty/clean cache behavior: 4,200 comparisons each,
zero mismatches, under all three execution targets.

Reports:
`reports/client/inventory-type-order-differential-{native,sanitized,sdk}-v1-20261230.json`.

`ui/inventory_search.*` owns one persistent text per 119 types by 10
rarities. It joins Name, FullName and SortName with **NUL bytes, not spaces**,
normalizes the length-delimited bytes and removes exactly 9, 10, 12, 13
and 32. Vertical tab 11 remains. Queries use the same normalization/removal.
An empty query matches without populating texts; an empty cached text
remains eligible for rebuilding. Query/view changes do not clear caches.
Original language changes persist `florrio_lang` and require restart;
no hot language-switch behavior is introduced.

Whole unchanged 557 checks all 1,190 descriptors in seven locales.
Query preparation uses unchanged 760 plus the statically confirmed
five-byte erasure predicate, not the entire homepage root.
Each final report contains 600,257 comparisons, zero mismatches:
`reports/client/inventory-search-differential-{native,sanitized,sdk}-v2-20261230.json`.
The failed v1 reports retain the real space-versus-NUL discrepancy and are
not counted as passes.

Normalization and selected-locale fallback evidence:
[Text Normalization](text-normalization-evidence.md).

## Persistent Content

`ui/inventory_content.*` owns ten rarity groups ordered 9 down to 0 and
type groups whose ten cells retain order 0,1,2,3,4,5,6,7,9,8.
Both stores update regardless of Stack selection. Membership uses unsigned
raw nonzero ownership, not search or reservation deductions. Cells and
type groups use typed unique ownership, not an emulated btree.

Synchronization deliberately is not strict reconciliation. An absent
profile preserves all nodes. Empty desired input also preserves all nodes.
Only obsolete keys before a next desired key are deleted; obsolete trailing
nodes survive when desired input ends. Equal keys retain their cell state.
The immutable ordering contains at most 118 legal types.

Whole unchanged 2227 passes 26 frames in each of three type orders
(78 observations per target), including dense and sparse updates, high-bit
quantities, profile absence, type-zero exclusion and empty desired input.
Synthetic double-bit markers verify retained scale through original-tree
insertions, deletion, moves and rebalancing.

Reports:
`reports/client/inventory-content-differential-{native,sanitized,sdk}-v2-20261230.json`.
The failed v1 was a probe-inspection error in the stacked-cell base.
It is retained; correcting the observer did not change production semantics.
The latest focused Node rerun also covers the shared cell-state header
extraction. Other child renderer/controller state and deregistration effects
are not established by this content comparison.

## Cell Scale Prefix

`ui/inventory_cell.*` separates persistent descriptor/Stack/scale state from
the content containers. A typed source supplies ordered live reads for
search, profile presence, raw ownership and used counts.

Search precedes the profile gate. The initial quantity must be signed
positive; its wrapping 32-bit difference with used quantity must also be
signed positive. This is intentionally different from unsigned membership.
For stacked cells, higher rarities are visited in ascending order. Their
used/raw comparison is signed; search is consulted only when used is less
than raw. A matching available higher rarity selects target 0.8, otherwise 1.

Scale uses the original double constant, clamped `-expm1` weight and
`nextafter` progress rule. Skipped cells retain scale. Content is eligible
to draw unless the resulting scale is at most 0.8001, preserving the NaN
comparison behavior as well.

The observer appends the exact contiguous original 721 prefix
`[0x737bf, 0x73aa8)`. It then records three flags, closes the open blocks and
restores the original stack pointer. All 7,572 original bodies remain
byte-identical; unchanged 557 and 581 still execute. This is **not** a
whole-renderer comparison.

Each report passes 1,948 frames with zero mismatches, comparing exact double
bits except equivalent NaN payloads:
`reports/client/inventory-cell-differential-{native,sanitized,sdk}-v3-20261230.json`.
Cases include signed high-bit counts, search/profile/used gates, every rarity,
negative/tiny/large/nonfinite time inputs, cutoff neighbors and a 160-frame
sequence with skipped frames, shrinking and regrowth. Independent core tests
also check source-call order and pass native sanitizers and pinned SDK.

## Remaining Work

The cell predicate is also consumed by the type/rarity layout owners. The
final v3 reports cover this extraction without changing scale behavior.
Whole-function layout evidence is recorded separately in
[Inventory Layout](inventory-layout-evidence.md).
Shared card motion, title translation/gates/fitting/placement/drawing, quantity formatting/composition and placement
operands are now separately verified in
[Shared Petal Card](petal-card-evidence.md); the renderer remains incomplete.

None of these modules creates a visible Inventory page. The shared card
renderer, later availability reread, displayed counts, group-backdrop
rendering, input/drag/equip controllers, root gates/transforms
and full ownership/cleanup remain open. The CMake browser list selects these
high-level modules, but an Inventory page owner does not consume them yet.

```sh
node --test tests/client/inventory-cell-probe.test.mjs \
  tests/client/inventory-type-layout-probe.test.mjs \
  tests/client/inventory-rarity-layout-probe.test.mjs \
  tests/client/inventory-content-probe.test.mjs \
  tests/client/inventory-search-probe.test.mjs \
  tests/client/inventory-type-order-probe.test.mjs \
  tests/client/inventory-used-quantities-probe.test.mjs \
  tests/client/inventory-owned-types-probe.test.mjs
```
