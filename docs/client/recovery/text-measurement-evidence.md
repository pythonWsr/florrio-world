# Text Measurement And Browser Runtime

This recovery uses the local decoded WAT from REA evidence
`ev_65798094c525db419e5baa200b6996f2a0fa359bc6e36c6d745a3c7b1f4cab60`.
The frozen artifact identities and reproduction command are retained in
`static-evidence.json`. The JavaScript observations below refer to
`reference/52618cae/client.js`, SHA-256
`bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
These are static observations, not a full-client runtime comparison.

## Descriptor Width

WAT `f389`, lines 9526-9717, reads an optional descriptor-local measured width
before calling the host. Otherwise it measures the descriptor's string and
font size, narrows the returned double to float, and stores that value only
when the measurement-cache policy allows it.

JavaScript selector `4614462` calls `Ac(text, size).width`. Selector `4614591`
returns false in this snapshot. Consequently a previously uncached descriptor
does not gain a width cache in the current host. `MeasuredText` owns its string
and optional measured width, while `TextMeasurer` delegates actual font metrics
to explicit typed hooks. Changing text or size invalidates the owned cache.
The complete original descriptor setter graph is not claimed as recovered.

## Font Bounds

WAT `f915`, lines 263271-264506, checks the host's native font-bounds support.
The supported branch looks up results by float font size, with zero signs treated
as equal. Missing entries are measured before eviction. At 500 entries, it
chooses a random occupied entry to remove. It then checks the same selector
`4614591` before inserting the measured result. That selector returns false in
the current JavaScript, so fresh font bounds are returned without insertion.
NaN sizes never compare equal when the cache-enabled path is used.

The unsupported branch computes, in float arithmetic:

```text
top = font_size * -9 / 10
bottom = (font_size + font_size) / 10
```

JavaScript selector `4632542` tests for `fontBoundingBoxDescent` in
`window.TextMetrics.prototype`. Selector `4614332` measures `"0aA-_"`, then
returns negative `fontBoundingBoxAscent` and positive `fontBoundingBoxDescent`.

The recovered cache-enabled path uses `std::unordered_map`, not the original
Swiss-table storage. Eviction preserves the 500-entry bound and random occupied-entry
contract, but does not reproduce the physical table-slot order or global
random-stream consumption. Exact eviction identities and full-cache side
effects therefore remain unresolved.

## Existing JavaScript Font Semantics

`Ac` selects:

```text
700 <((2048 * size | 0) / 2048)>px Game, Microsoft YaHei, sans-serif
```

It measures on a private 1-by-1 OffscreenCanvas when available, otherwise on
an unattached HTML canvas. The browser runtime uses the same font expression
and measurement surface policy. Its caller must load the actual Game font;
substituted or not-yet-loaded fonts do not establish original visual parity.
No visible canvas or replacement homepage is added by this measurement host.

The optional browser artifact is ordinary Emscripten-generated JavaScript and
Wasm. Emscripten owns instantiation, memory views, constructors and the allocator.
The C++ boundary accepts caller-owned text bytes and exports typed metric
queries. Node tests can provide `clientMeasureText` and
`clientFontBoundsAvailable` as explicit host options; these are testable host
contracts, not recorded original observations.

The local browser fixture was also run against both diagnostic and release
artifacts on desktop and iPhone-sized mobile emulation. All four checks passed:
the `Game` font loaded, direct `Ac` widths and bounds matched the module,
`HEAPU8` and `HEAPF32` shared the generated 256 MiB heap, and the fixture
produced no visible canvas, body text, exception or stderr. The same fixture
now checks the bounded toolbar exports as well. The retained run and exact
scope are recorded in [Browser Runtime Validation](home-runtime-validation.md).
This is not a homepage, pixel or natural-input comparison. The unattached
HTML-canvas fallback has Node-mocked coverage only; all four real-browser
checks used OffscreenCanvas.

## Remaining Boundaries

Neither text measurement nor a loadable Emscripten module implements the full
homepage. Root UI construction, the complete widget/editor tree, networking,
resource-loading order and natural event routing are still required. Existing
production startup is unchanged. No pixel or animation equivalence is claimed
by the candidate-only tests.
