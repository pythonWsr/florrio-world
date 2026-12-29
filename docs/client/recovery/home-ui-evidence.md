# Home UI Coordinates And Navigation

This is a static semantic recovery slice, not a complete homepage renderer.
It creates no graphics, HTML controls, or display surfaces.

## Source Identity

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JS: `reference/52618cae/client.js`, SHA-256
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Decoded WAT: `reference/52618cae/evidence/protocol/new.wat.gz`,
  uncompressed SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
- Existing independent REA `inspect_wasm_artifact` identity evidence:
  `ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.

The conclusions below came from reading the decoded WAT and original JS.
No frozen function was executed and no candidate/original comparison was
performed for this slice.

## Viewport

`f1070`, WAT lines 320374-320519, computes UI scale from two signed pixel
dimensions. It computes height/1080 and width/1920 in double precision,
chooses the larger with an ordered greater-than/select, and narrows to float.
Phone-class devices multiply this float by 1.5; tablet and desktop use 1.
The desktop result has a lower bound of `render_resolution_scale * 0.7f`.
The mobile result bypasses this lower bound entirely.

The JS selectors resolve the original device categories:

- `4626125`: user agent contains `iPhone`, `iPad`, `Android`, `Mobile`, or
  `Tablet`.
- `4626367`: user agent contains `iPad` or `Tablet`.

`UiDevice::phone` is the first predicate true and the second false;
`UiDevice::tablet` means both true. The typed module takes the already-resolved
category and does not duplicate the host's cached user-agent queries.

The render-resolution scale is not device-pixel ratio. `f1925`, WAT lines
748607-748639, assigns 0.5 when the quality byte is zero and 1 otherwise.
`f588` initializes that quality byte to 2. The `render_resolution_scale`
function preserves the nonzero-byte rule rather than assuming a binary enum.
The surrounding settings persistence and framebuffer resizing are not
restored by this pure function.

At `f3969` entry, WAT lines 1669469-1669620, the parent affine linear terms
are uniformly scaled by `f1070`. Logical width/height are computed as
`ceil(float(pixels) / scale)`. The guarded signed integer conversion returns
`INT32_MIN` when the absolute result is not below 2^31, including unordered
results. `make_ui_viewport` preserves the float conversion/division/ceil
sequence and this fallback without an undefined C++ integer conversion.

## Page Selection

The root's current-page integer is independent of the animated alpha values.
Its original storage address is useful only for navigation in the source,
not as a candidate memory contract.

`f3969`, WAT lines 1718499-1718509, handles the settings shortcut by assigning
the logical negation of the current page: home (0) becomes settings (1);
any nonzero page becomes home. It does not switch directly from another open
page to settings.

The toolbar activation branch at lines 1719718-1719772 checks the registered
input generation and activation state first. After that gate, a nonzero
button page becomes selected unless already selected, in which case the
current page becomes home. A zero-page action leaves the selection unchanged
and may execute a separate command callback. The typed
`activate_toolbar_page` recovers only the selection part after that gate.

Several page-owned dismiss controls compare their own page with the current
page before clearing it. Examples include lines 901922-901929 (page 4),
917872-917879 (page 2), 1750133-1750140 (page 3), and
1797190-1797197 (page 7). `dismiss_page` preserves this owner check.

Only home and settings have named constants in the navigation module. Other
page IDs remain full-width caller-supplied `PageId` values; the recovered
twelve-entry mapping is recorded in [Home Toolbar](home-toolbar-evidence.md).
Activation eligibility, keyboard dispatch, toolbar composition and command
callbacks remain outside this navigation/viewport module. The toolbar model
now owns a bounded activation contract, but every page renderer remains
unrestored.

## Verification

`tests/client/home-ui-core.test.cpp` covers desktop/phone/tablet scaling,
quality bytes, float-rounding order, root logical dimensions, degenerate and
exceptional inputs, page selection, repeat activation, settings-shortcut
behavior, stale dismissals, and full-width page IDs.

These candidate-only tests establish the named pure contracts. They do not
establish natural browser startup, exact homepage pixels, or animation
equivalence.
