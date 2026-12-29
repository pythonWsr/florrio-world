# Biome Choice Grid Evidence

This restores the Ready biome chooser's bounded wrapping grid and padded
group measurements as semantic C++20. It does not add a new drawing layer,
wire the group into the production browser, or establish complete homepage
acceptance.

## Identity

The frozen build is `52618caec8c835bda88ce34c17aa6214ef3f7f84`.

- Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JS: `reference/52618cae/client.js`, SHA-256
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Navigation artifact: `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.

The original's retained REA identity is
`ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.
The following original locators are offline analysis evidence, never the
candidate's runtime layout.

| Responsibility | Original | C-Style Lines | WAT Lines |
| --- | --- | --- | --- |
| Wrapping grid measurement | `f1443` / `f_ncb` | 238476-238620 | 485152-485609 |
| Padded group measurement | `f2008` / `f_gyb` | 329558-329612 | 792375-792637 |
| Ready dependent invalidation | `f3672` / `f_gke` | 531549-531557 | 1522317 onward |
| Grid alignment and culling | Slice of `f3674` | 532378-532450 | 1526089-1526294 |
| Cell button insets and dimensions | Slice of `f3674` | 532474-532546 | Following the grid cull |
| Rounded group background | `f1217` / `f_vta` | 207991-208025 | 383207-383320 |
| Choice construction and alignment | Slice of `f2238` | 367410-367814 | Constructor branch |

## Measurement

The original specializes a wrapping grid for at most 16 option children.
The Ready constructor installs exactly five, indices 0 through 4.
`BiomeChoiceOptions` owns bounded named choices; the production core has no
original addresses, object strides, byte slots, or emulated object layout.

A permitted child has height 34. With an initialized shared button width,
its minimum, preferred and maximum widths are `sharedButtonWidth + 10`.
A negative shared width is a sentinel: minimum/preferred width becomes
`max(minimumWidth - 10, 0) + 10`, and maximum width uses maximumWidth.
A rejected option has all extents zero. The option decision is supplied by
the owner's gate; its independent original proof remains in
`home-ready-widget-evidence.md`.

The grid preserves the following:

- Rows wrap against the supplied **minimum** width, not maximum width.
- The first cell always fits, even when wider than the available width.
- Further cells wrap only when the candidate width is strictly greater.
  Equality fits; an unordered NaN comparison does not wrap.
- The gap is an explicit float32 zero. Cell padding creates the visible
  10-pixel interbutton spacing.
- A child rejected at a row boundary is measured again on the next row.
- Child width constraints stay unchanged. Minimum and maximum heights
  decrease, clamped at zero, only after a row is finished.
- There is no vertical fit condition. Height can exceed available height.
- Hidden children retain their indices and zero-sized cells. A nonempty
  all-hidden source has one zero-sized row; an empty source has no rows.
- Aggregate width is an ordered maximum of row widths; height sums row
  heights. All three aggregate extent variants are identical.

`BiomeChoiceGridCache` retains explicit cells, row ranges and aggregate
extents. Its valid bit is the sole cache condition. Changing options,
constraints, gate state, or shared width does not refresh it implicitly.

## Group And Placement

`BiomeChoiceGroupCache` subtracts 10 from each constraint, clamped at zero,
and caps both width constraints at `(sharedButtonWidth + 10) * 3`.
It measures the referenced grid, caps each resulting width by the same
ordered select, and adds 10 horizontal/vertical padding. The vertical
composition then includes a further 20-pixel spacer.

It retains its padded-grid and spacer constraints separately. Its valid
bit is independent of the grid's valid bit. The original Ready owner
invalidates both, along with the other dependent Ready measurements;
invalidating only one preserves the other's cached result.

The constructor sets both grid alignments to center. Other original
alignment values remain supported:

- Rows use start 0, center `aggregateWidth * .5 - rowWidth * .5`, or end
  `aggregateWidth - rowWidth`.
- Cells use start 0, center `(rowHeight - cellHeight) * .5`, or end
  `rowHeight - cellHeight`.
- Cell x advances by its minimum width plus zero; row y advances by height.
- A real option button is translated `(5, 5)` within its cell, uses the
  shared button width or negative-sentinel fallback, and has height 24.
  The grid itself has another `(5, 5)` inset inside the group background.

`arrange_biome_choice_grid` preserves culling separately from draw origin.
Horizontal culling uses the row-aligned cell x, while vertical culling
uses the row y **before** per-cell vertical alignment. Cull width/height
are the ordered smaller of the cell's minimum extent and cached minimum
constraints. Strict comparisons mean touching edges remain visible.
Hidden and culled choices still advance the source index.

The recovered slice performs culling, not a new clipping operation.
The adjacent rounded-background function fills the background and
restores alpha; it does not establish a new clip either. This is not a
claim that the complete ancestor rendering path lacks clipping.
No button painting, input ownership, or pointer action was replaced.

## Executable Comparison

`tools/client/recovery/biome-choice-grid-probe.mjs` appends exports for the
unchanged original `f1443` and `f2008`. All non-export sections, including
code and data, retain their SHA-256 digests. It supplies only the original
`a.Ka` import using `client.js`'s bounded `copyWithin` memory-copy behavior;
every other host import throws. The run observed 1,151 copies and no other
host import.

The native driver links only `client/ui/biome_choice_grid.cpp` and the
independent differential driver. Each used field is compared in order:
returned and cached size ranges, child constraints and measurements,
row indices/extents, padded-group cells, spacer cells and valid bits.
Unused original stack/cache bytes are not compared. Float32 bits are
compared exactly, retaining signed zero; NaN payloads are canonicalized.
Source digests are retained in the report.

The December 29, 2026 run passed **1,155 cases**, including:

- All 256 low-byte masks and absent/before/equal/after lock deadlines.
- Optional profile/world gates, invalid indices, empty/all-hidden sources,
  and the maximum 16-child capacity.
- Strict row thresholds, constrained dimensions and exhausted heights.
- Negative width sentinel, signed zero, infinities and NaNs.
- Both independent cache latches, stale constraints/options and each
  dependent-cache invalidation combination.

The complete result is
`reports/client/biome-choice-grid-observation-20261229.json`.

```sh
node --test tests/client/biome-choice-grid.test.mjs tests/client/biome-choice-grid-probe.test.mjs tests/client/home-ready-widget-probe.test.mjs
node tools/client/recovery/biome-choice-grid-probe.mjs --out /private/tmp/florr-biome-choice-grid-observation.json
```

The focused native tests also assert callback remeasurement order,
minimum-width wrapping, bounded option storage, zero-size hidden cells,
group insets, independent caches, start/center/end alignment and inclusive,
constrained, unaligned-y culling.

## Boundaries

The differential probe observes isolated original measurement, not natural
startup. Profile/owner/resource guards and the already-measured shared
localized label width are explicit fixture inputs. All five labels must
still contribute to that width through the original label-measurement path.

Placement/culling are WAT-confirmed static semantics plus native tests,
not execution of the complete original renderer. Browser screenshot,
timing, text-width parity, focus/pointer ownership, vector resource drawing,
production integration and live-server behavior remain separate acceptance
items. This evidence is not a completed homepage claim.
