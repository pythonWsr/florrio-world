# Checkbox Row Placement

This note extends [Checkbox Evidence](checkbox-evidence.md) with the typed
placement/orchestration recovered from frozen `f2224`. It is a static WAT
observation, not a natural-browser or full Settings equivalence claim.

The inspected local artifact is `reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
The retained text used for this inspection is
`/private/tmp/client-52618cae.wat`, function 2224, lines 897418-901110.

## Placement

- The first cached row is the title. Its horizontal alignment uses `0`,
  `available/2 - width/2`, or `available - width` for start, center, or end.
- The second cached row begins after the measured title line height.
  Its content has 20-pixel horizontal and 10-pixel vertical insets.
- The inner content's vertical alignment uses the same three expressions,
  independently for each cell. Its height is the ordered maximum of the label
  height and 35: short labels leave a 35-pixel row, tall labels expand it, and
  NaN label heights select 35. The attachment remains 30 pixels high.
- The indicator occupies a 35-by-35 cell and is drawn after a local
  translation by `(17.5, 17.5)`.
- The label begins 40 pixels after the inner content origin: the indicator's
  35-pixel cell plus a 5-pixel spacer.
- The attachment begins at `(40 + label outlined width) + 20`: the indicator,
  first spacer, label, and second 20-pixel spacer. This staged float sum retains
  the original rounding rather than folding both spacers to 60.
- Each row/cell is culled against its allocated minimum bounds, limited by
  its measurement constraints. Boundary contact is visible because the
  rejection comparisons are strictly greater/less, not inclusive.

The typed `arrange_checkbox_row` retains cell positions and visibility. The
existing measurement functions remain the source of cell dimensions.

## Rendering Boundary

`render_checkbox_row` emits the recovered title, indicator and label into the
existing `CanvasCommands` stream. It composes local indicator/attachment
translations with a caller-supplied affine transform, returns the transformed
25-by-25 input square, and preserves the caller's Canvas state and join/cap
cache. It allocates no display surface and has no frozen-heap dependency.

The attachment remains a caller-owned render callback. Frozen `f2053`
(lines 816216-816340) calls editable-control renderer `f2317` before the
mobile/policy-gated focus-manager path. This change deliberately does not
invent that editor or its focus lifetime.

Candidate-only tests cover row origins, center/end vertical alignment,
expanded tall-label rows, exact staged horizontal sums,
strict culling boundaries, transformed input geometry, attachment frame
delivery, complete Canvas command ordering, and a fully culled row emitting
no commands.

## Remaining Gaps

The full editable attachment, focus ownership, shared text measurement cache,
touch dispatch, input clipping-path lifetime, and natural homepage/Settings
entry remain unresolved by this component. Command orchestration preserves
the existing Canvas interpreter contract; byte-for-byte equivalence of the
entire frozen `f2224` command stream is not claimed.
