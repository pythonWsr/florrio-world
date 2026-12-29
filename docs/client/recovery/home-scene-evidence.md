# Home Scene Composition

## Scope And Sources

`client/browser/home_scene.*` composes the existing typed viewport, keyboard,
pointer registry, toolbar descriptors, authorization gates, button renderer,
and settings state. It is a bounded root composition, not a complete recovered
homepage or replacement page renderer.

The source artifact is build
`52618caec8c835bda88ce34c17aa6214ef3f7f84`, Wasm SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
The root toolbar source is original function `f3969`, decompiled text
`/private/tmp/florr-client-52618cae.dcmp` lines 579949-580709. Its WAT source
starts near line 1719157. The decoded WAT SHA-256 is
`0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`;
decompiled-text SHA-256 is
`1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
Original artifact identity evidence is
`ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.

The recovered source contracts are recorded in:

- `home-root-evidence.md`: two-pass geometry, provider order, tooltip and
  attention transitions.
- `home-toolbar-evidence.md`: twelve descriptors, shortcuts, page toggle and
  social-command semantics.
- `home-authorization-gates-evidence.md`: typed identity, scene, and category
  gates, with an original-Wasm differential.
- `home-toolbar-palette-evidence.md`: fixed colors and nullable dynamic color.
- `home-toolbar-icon-settings-evidence.md`: retained settings path and
  hover-rotation behavior.
- `keyboard-evidence.md`, `frame-lifecycle-evidence.md`, and the viewport
  implementation: input edges and frame ownership.

This file describes candidate integration of those bounded contracts. It does
not turn the static source observations into an original-browser execution
claim.

## Typed Frame Contract

The scene consumes framebuffer pixel coordinates. `resize` derives a typed
logical viewport using the recovered resolution setting. The canvas extent is
emitted on the first frame, after a changed framebuffer extent, or after
changing the surface. Repeating the same resize does not reset the canvas on
every frame, so host-owned canvas state and cached paths can persist.

The owner dispatches input before rendering, then finishes keyboard and pointer
edges after all scene consumers have run. `frame` does not clear one-frame
keyboard presses early. Blur releases held keys, clears pointer edges and
pressed state, resets registrations, and discards stale toolbar pointer state.

Each render frame clears only the command buffer, sets the root canvas
transform and alpha, clears the framebuffer, calls the typed homepage provider,
renders the toolbar, advances the existing settings model, and restores the
canvas state. It never reads original Wasm memory or installs an original
renderer fallback.

## Toolbar Composition

Group zero is traversed before group one. It updates availability and placement
before drawing. Tooltip output precedes attention, activation, color, button,
and icon output. The cursor advances after the icon using the current
availability alpha.

Group one requires an attached, successful visibility provider; an unresolved
provider does not become an invented always-visible predicate. Its category
and eligibility predicates distinguish an omitted item from a visible disabled
one. Disabled buttons use `(119,119,119)` without interaction. Group-one
tooltip output follows the button. A selected page that becomes ineligible is
returned to home.

The scene retains separate current-pointer-generation and shortcut paths.
Pointer activation uses primary release; shortcut activation uses a one-frame
pressed edge, descriptor enablement, root permission, and the group/current-page
gate. Page-zero actions keep the current selection and invoke the descriptor's
command provider. Escape toggles settings using the existing navigation rule.

QQ uses the typed browser-language-prefix predicate, not the selected
localization catalog. Unresolved inventory, craft, talent, gallery, and shop
eligibility providers are not replaced by generic account-ready booleans.
The fallback settings icon uses its existing recovered vector resource.
Other icons and tooltips are explicit typed provider boundaries.

## Verification And Gaps

`tests/client/home-scene-core.test.cpp` covers:

- The exact offline first-frame command sequence at 1280 by 720, including
  scale `0.7f`, logical size 1829 by 1029, and no unattached drawing.
- Repeated unchanged resize and changed surface/extent behavior.
- Group-zero provider order, pointer release, selected page, and settings
  alpha.
- Keyboard-edge tail ownership, key-repeat suppression, Escape behavior,
  and blur cleanup.
- Group-one provider requirements, disabled-versus-omitted behavior, row
  positions, and registration count.
- The first group-zero fade value as exact float bits, QQ language gating,
  and retained settings-path commands across frames.

Native execution and sanitizer execution are semantic unit checks. They do
not establish complete page rendering, original/candidate screenshot parity,
touch or text-input completion, server authorization, full notification
providers, badge/shortcut overlays, or all settings controls and persistence.
These remain visible integration boundaries rather than placeholder UI.
