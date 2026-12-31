# Inventory Owned-Type Iterator

Date: 2026-12-30. This is an isolated high-level recovery, not a working
Inventory page or complete homepage acceptance. No server source is used.

## Authority

Original `reference/52618cae/client.wasm` SHA-256:
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
Local WABT decompilation SHA-256:
`1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
Local WAT SHA-256:
`0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
These are local WABT/Node observations, not REA Evidence.

| Original Function | Decompilation Lines | Absolute WAT Lines | Boundary |
| --- | --- | --- | --- |
| 833 | 164957-164981 | 236335-236409 | Advance through sorted types until any of ten owned quantities is nonzero. |
| 462 | 108195-108251 | 37122-37287 | Lazy sorted-type cache dependency; initializes types 1 through 118. |
| 782 | 157498-157626 | 213662-214052 | Localized-name comparator, not recovered by this iterator. |
| 581 | 134103-134210 | 129302-129630 | Used quantities, intentionally separate from owned quantities. |
| 2227 | 358007-359552 | 902383-907728 | Persistent Inventory content update; stacked branch calls 833. |

## Typed Boundary

`client/ui/inventory_owned_types.*` consumes a span of sorted type IDs and
an indexed table of `array<uint32_t, 10>` quantities. It inclusively scans
from a zero-based cursor and returns either a matching position or the
sorted-list size. The caller advances after consuming a match.

The original preincrements its one-based cursor. Candidate input equals the
original input; candidate output equals original output minus one. Original
sentinel 119 therefore becomes candidate sentinel 118. The legal original
sorted list contains types 1 through 118, not type 0.

The test is unsigned nonzero, not positive signed quantity and not
owned-minus-used. All ten cells participate. The implementation performs
no allocation and scans each skipped type once. Invalid type indices are
defensively skipped; equivalence is only claimed for the documented legal
original inputs.

## Verification

`tools/client/recovery/inventory-owned-types-probe.mjs` adds exports only;
all original code, data, globals, imports and table sections remain unchanged.
It executes whole original function 833 and its unchanged dependency 462,
seeding the original sorted cache with ascending, descending and permuted
orders. This intentionally does not test sorting itself.

Each retained report contains 435 comparisons and zero mismatches:

- `reports/client/inventory-owned-types-differential-native-v1-20261230.json`
- `reports/client/inventory-owned-types-differential-sanitized-v1-20261230.json`
- `reports/client/inventory-owned-types-differential-sdk-v1-20261230.json`

Cases include empty inventory, every rarity, high-bit quantities, every
cursor, exact end and type-zero exclusion. The independent core program
also passes native ASan/UBSan and pinned Emscripten execution.

```sh
node --test tests/client/inventory-owned-types-probe.test.mjs
```

## Remaining Inventory Work

Localized sorting, used counts, search, persistent per-type/rarity stores and
the cell-scale prefix now have separate high-level implementations and
bounded original-function/prefix comparisons:
[Inventory Foundation](inventory-foundation-evidence.md).
Measurement/rendering, root gates/layout, drag/equip actions and natural
homepage entry remain open. Neither zero nor the current loadout alone is an
equivalent used-count input. The iterator is explicitly listed in the browser
target but is not yet called by an Inventory page owner.
