# Checkbox Evidence

This note records the static WAT evidence used for the typed checkbox core. It
is not a claim that the complete Settings page, attachment tree, renderer, or
input framework has been restored.

## f2224 square

Frozen Wasm `client-52618cae.wat`, function `f2224` (WAT lines
897418-901110), is the checkbox row renderer/interaction function.

The confirmed square path sequence is:

1. Set line width to `4`.
2. Set line join to round when the render context cache does not already hold
   round (`f411`, then conditional `f428(..., 1)`).
3. Begin a path (`f376`) and add a rectangle with
   `[-12.5, -12.5, 25, 25]` (`f449`).
4. Set the fill color to RGB `(102, 102, 102)` (`f374`) and stroke color to
   RGB `(51, 51, 51)` (`f407`).
5. Fill (`f391`) and stroke (`f414`) the outer square.
6. Begin a second path and add a centered square whose size is
   `progress * 20`.
7. Set its fill color to RGB `(221, 221, 221)` and fill it.
8. Build the same 25-by-25 rectangle through `f418`, then register that path
   with the input target through `f426(widget+80, path)`.

The square is emitted in the already-synchronised parent render context. The
typed core therefore takes a context identifier and leaves parent affine
composition to its caller.

The color helpers are not raw byte stores. The typed color transform now
restores their grayscale and byte-tint pipeline; an optional caller callback
remains available for surrounding renderer state.

## f374 / f407 color modulation

Functions `f374` (WAT lines 5572-5775) and `f407` (17827-18030) have the same
color transformation before recording their fill/stroke command:

- Optional grayscale uses double precision
  `blue*0.0722 + (red*0.2126 + green*0.7152)` and truncates to a byte.
  The expression's association matters: white becomes `254`, not `255`.
- An alpha byte of zero skips tinting, regardless of the stored tint RGB.
- Otherwise each normalized source channel is multiplied by
  `1 - float(alpha/255)`, added to the normalized stored tint channel,
  multiplied by float `255`, and truncated to an unsigned integer.
- The final byte store wraps rather than saturates. The stored tint channels
  are additive, premultiplied contributions from the owning renderer; this
  helper does not multiply them by alpha a second time.

Typed inputs are bytes, so these arithmetic results are bounded and finite.
The original Wasm conversion guards cannot fail within this typed domain.
Invalid premultiplied channel combinations still retain the byte-wrap behavior.

## f2224 animation

The checked value is read through the bound descriptor at `widget+72`. The
indicator progress is stored at `widget+712`; its timestamp is a double at
`widget+720`, with a presence byte at `widget+728`.

The transition uses:

- target `1` when checked, otherwise `0`;
- rate `-0x1.f6297a3873141p-6` (approximately `-0.0306495`);
- the elapsed timestamp delta narrowed to `float` before multiplication;
- `expm1(rate * elapsed)`;
- weight `max(0, min(-expm1(...), 1))`;
- `next = current + (target-current) * weight`;
- `nextafter(current, target)` if a positive weight would otherwise leave the
  float unchanged;
- an absent timestamp represented by `-inf`, which makes the first frame snap
  to the current target.

Negative elapsed values produce zero transition weight. An unordered timestamp
propagates NaN through the transition, as in the Wasm expression.

## f2224 activation

After drawing and path registration, the function checks:

- `widget+528 ==` the current input generation;
- `widget+520` release state, or the separate touch-completion count at
  `widget+592`;
- the bound descriptor at `widget+72`.

The typed core accepts either a mouse release or a nonzero touch-completion
count through `CheckboxActivation`, with the same generation gate. Multiple
completed touches cause one toggle, not one toggle per touch. Touch routing,
focus, cursor, clipping-path ownership, and the full host callback machinery
remain outside this component.

## f2054 layout cache

Function `f2054` (WAT lines 816341-816618) is called as
`f2054(out, widget+72, inner_layout)`. It is a measurement/cache helper, not
just a binding accessor. The four input floats are minimum width/height and
maximum width/height constraints. The returned six floats are three width/height
pairs represented by the typed `CheckboxSizeRange`.

Tracing `f389` (9526-9717) and `f401` (11335-11871) establishes that the previous
projection's `progress` and `base_extent` names were incorrect. Relative to the
descriptor passed to `f2054`, `+668` is a text descriptor, `+708` is its outline
ratio, and `+712` is its font size. These are not the checked animation at
`widget+712`; the descriptor starts at `widget+72`.

`measure_checkbox_text` restores:

- width = measured text width + the even-quantized outline reserve from
  `font_size * outline_ratio`;
- height = `float(double(font_size) * 1.4)`.

The content row has five horizontal cells: indicator width `35`, gap width `5`,
the measured label width, gap width `20`, and remaining attachment width.
The indicator's cached size is `35` by `35`. The content row's height first
uses the ordered select `label_height > 35 ? label_height : 35`, followed by
`f32.max` with `0` and `30`. Those later maxima are redundant after the select:
short labels leave a `35`-pixel row, taller labels expand it, and a NaN label
height chooses `35` rather than propagating NaN.

Minimum and maximum attachment widths subtract the cells in the original
stages, clamping each remainder to nonnegative: first `35`, then `5`, then label
width, then `20`. Its three cached heights are `30`. The content-row width adds
`label_width + 40 + 20` back to the attachment width. The first and middle
returned widths use the minimum attachment width, while the last uses the
maximum attachment width.

The truncation sequence uses Wasm's `i32.trunc_f32_s` guard.  For NaN or an
absolute doubled value at least `2^31`, the fallback `INT32_MIN << 1` wraps to
zero before the float conversion; native projections must not rely on an
out-of-range C++ float-to-integer conversion. Nonnegative Wasm float maxima
propagate NaN; the typed constraints retain that behavior.

## f1212 row measurement

`f1212` (WAT lines 381844-382116) measures the outer row. It subtracts `40` from
the input width constraints and the title line height followed by `20` from
the height constraints before calling `f2054`. It then adds the title height
and `20` to each content height.

Its returned widths are deliberately not normalized to an ordinary clamped
layout range:

- first pair: nonnegative input minimum width;
- middle pair: the larger of both input widths and the nonnegative measured
  title width;
- last pair: nonnegative input maximum width.

The final minimum/maximum widths and the title-width candidate use ordered
`value > 0 ? value : 0` selections, not `f32.max`, so NaN becomes positive zero
there. The preceding inset operations still use `f32.max` and propagate NaN.
The middle result uses input maximum width when that is the largest ordered
candidate. A title wider than both constraints makes the middle width exceed
the last width. `measure_checkbox_row_layout` preserves this static relation
rather than clamping the middle result.

## f401 text and f679 title

`f401` renders a nonempty outlined text descriptor. It saves the existing
Canvas state, selects the font size, round joins and caps, centered text
alignment, outline line width and modulated colors, strokes when the outline
ratio is positive, fills, begins a fresh path, and restores the prior state.
The typed functions use the existing Canvas command stream and allocate no
display surface.

`f915` (263271-264506) obtains font bounds from the host when available.
`reference/52618cae/client.js` selector `4614332` stores negative
`fontBoundingBoxAscent` and positive `fontBoundingBoxDescent`. Its fallback is
`top = font_size * -9 / 10` and `bottom = (font_size + font_size) / 10`.
The text baseline centers those bounds within the `1.4 * font_size` line.

`f679` (166654-166927) moves the title horizontally by
`allocated_width/2 - measured_outlined_width/2`, invokes `f401`, and restores
the parent affine state. The typed title takes its local origin and relies on
the surrounding renderer to compose that origin with the existing transform.

## Remaining Boundaries

The typed title/content affine placement and culling traversal are recorded in
[Checkbox Row Placement](checkbox-row-evidence.md).
`f2053` (816216-816340) renders the final attachment through `f2317` before
handling mobile/policy-gated focus-manager virtual calls. The attachment is an
editable text control, not a plain checkbox label. Its editor state,
focus ownership, host input callbacks, and native styling remain unresolved.

Text measurement and optional font bounds are caller-owned typed inputs;
`f389`'s shared host measurement cache is not reconstructed in this component.
Likewise, input clipping-path lifetime and touch routing are not implied by
the rectangular pointer adapter.

## Command mapping

The typed implementation uses the existing high-level Canvas API:

| Wasm helper | Typed command |
| --- | --- |
| `f411` | `CanvasCommands::set_line_width` |
| `f428` | `CanvasCommands::set_line_join` |
| `f441` | `CanvasCommands::set_line_cap` |
| `f804` | `CanvasCommands::set_font_size` |
| `f1638` / `f1639` | `CanvasCommands::fill_text` / `stroke_text` |
| `f376` | `CanvasCommands::begin_path` |
| `f449` | `CanvasCommands::rect` |
| `f374` | `CanvasCommands::set_fill_color` after modulation |
| `f407` | `CanvasCommands::set_stroke_color` after modulation |
| `f391` | `CanvasCommands::fill` |
| `f414` | `CanvasCommands::stroke` |
| `f418` / `f426` | typed rectangle registration through `InputRegistry` |

