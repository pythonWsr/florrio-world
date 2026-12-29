# Credits Text Owner

## Boundary

`SettingsCreditsTextContent` owns the six wrapped attribution/heading values,
twelve fixed special-thanks names and parsed translator document. It reuses
`measure_settings_credits_content` and traverses its typed cells in original
order. Measured stack metrics retain both legal-link frames for the
interactive owner, but this class does not draw or activate those links.

`set_text` copies bytes. `set_translators` parses into a temporary document,
preserving the prior document and visibility when unsupported markup fails.
Visibility excludes only ASCII 9, 10, 12, 13 and 32, matching the original
trim test; vertical tab and a nonempty `<n/>` source remain present.
Invalidation reuses existing wrapped/text descriptor caches, not a separate
measurement implementation.

The caller supplies the original scroll owner's absolute content transform
and content-local clip through `SettingsCreditsTextContentView`. Existing
`settings_scroll_content_geometry(viewport_origin, viewport, motion)` provides
both. `clip_origin` is in that same local space and normally zero at the
Credits root. The text class itself has no scroll-state dependency.

## Original Evidence

Build `52618caec8c835bda88ce34c17aa6214ef3f7f84`, with original Wasm SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`
and JavaScript SHA-256
`bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.

The supplied `agent/client-analysis/index.py`, `flow.py`, retained WABT
decompile and WAT were used together. Original function 3710 (`f_sle`) owns
the inset, scroll owner and text subtree. Its operations 803-995 establish:

- Content transform is absolute viewport origin minus displayed scroll
  offset, followed by the displayed scale.
- Local clip is displayed offset divided by scale and viewport dimensions
  divided by scale. It replaces rather than forwards the root clip.
- The inner root clip origin is zero.

Original functions 2034/2033 measure the scroll owner and inner Credits.
For the retained stationary configuration, the inner width constraints are
the outer available width after the 20px inset, minus 16px scroll padding;
height constraints are infinite. The viewport clamps padded content extent
to available minimum extent. These expressions are used only by the
independent probe driver to provide the text owner's dependencies.

The original constructor also initializes descriptor cache state. The probe
warms the original owner once before this boundary's observations; it does
not claim startup-cache behavior is already reconstructed. All 7,572 original
function bodies and original non-export/non-append sections are verified
unchanged by the shared independent constructor probe.

## Verification

```sh
node --test tests/client/settings-credits-text-content-probe.test.mjs
node tools/client/recovery/settings-credits-text-content-probe.mjs --out <new-report.json>
```

Native and Emscripten/Node each pass **54 cases with zero mismatches**:
six broad constraint sets plus twelve narrow widths, each with three
different root clips. Candidate viewport/clip/affine are derived from its
own metrics, explicit constraints and typed scroll geometry. Original owner
fields are used only for expected-value assertions, never candidate input.

The differential compares inner extents, independently derived viewport
dimensions and every text run's complete save-to-restore command bytes.
Outer scroll clip/input commands and legal-link runs are explicitly outside
the text-subtree boundary. There is no byte-order normalization.

- Native:
  `reports/client/settings-credits-text-content-differential-2026-12-29.json`,
  SHA-256 `291431713c99d36d5466082251fc4784e78b1a0a7a57646652d2232ea3e5fdd7`.
- Emscripten:
  `reports/client/settings-credits-text-content-emscripten-differential-2026-12-29.json`,
  SHA-256 `020bec839c1be2186588cc3be474c8785fa9a2913e2713cdd2486a5176655530`.

`settings-credits-text-content-core.test.cpp` passes strict native,
ASan/UBSan and actual Emscripten/Node execution. It checks owned source
lifetimes, repeated draw/cache preservation, invalidation, translator
failure atomicity, explicit-break ownership, trim visibility, link exclusion
and off-clip rendering.

## Integration Dependencies

Add `ui/settings_credits_text_content.cpp`, `ui/settings_credits.cpp`,
`ui/settings_translation_credits.cpp`, `ui/wrapped_text.cpp` and
`ui/text_document.cpp` to the explicit target as needed. They reuse existing
`core/byte_memory.cpp`, `render/text_measurement.cpp`, `ui/checkbox.cpp`,
`render/canvas_commands.cpp`, `input/registry.cpp` and `input/rectangle.cpp`.
The Credits text owner does not require `settings_scroll_input.cpp`;
the owning page and the independent geometry probe driver do.

Call `measure` with inner scroll constraints, then `render_text` with its
metrics and the scroll content geometry. Supply
`TextDocumentMeasurementSurface` for exact translator font-bound
measurement-surface side effects. Preserve the owning page's Canvas clip
and render legal links and scrollbars in their separate original order.

## Unverified Boundaries

The full-owner differential currently uses retained English content, after
warmup, with zero displayed offset and unit scale. Translator grammar/draw
has its separate 1,570-case differential; it is not a claim of translated
full-owner integration. Scroll geometry has a separate owner probe, but
moving Credits plus live input is not established by this stationary test.
Legal-link interaction, startup cache semantics, natural Settings entry,
browser font/pixel equality, whole homepage operations and account/server
authorization remain outside this component's acceptance.
