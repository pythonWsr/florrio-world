# Camera Map Owner

This is a bounded recovery of the map-dependent part of original
`f2421`. It covers map identity/reset, the local zoom multiplier constraint,
map extents and the final viewport-bound selection. It does not replace the
already accepted wire-coordinate interpolation or follow-acquisition slices.

## Authority

- Wasm: `reference/52618cae/client.wasm`
- Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`
- Decompile: `/private/tmp/florr-client-52618cae.dcmp`
- WAT: `/private/tmp/florr-client-52618cae.wat`
- Decompile SHA-256:
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`
- WAT SHA-256:
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`

Numeric locators below are evidence-only. They do not prescribe heap-offset
access in candidate code.

## Typed Inputs And State

The camera block is entered only when all of these are present:

1. the world has a region/resource collection;
2. the first map-resource component exists;
3. the component's owning entity is present; and
4. a first view exists.

The selected map resource supplies four unsigned extent factors. The original
computes map extents as:

```text
map_width  = uint32(resource.extent_x_a) * uint32(resource.extent_x_b)
map_height = uint32(resource.extent_y_a) * uint32(resource.extent_y_b)
```

The resolver has now established these fields as map columns, tile width,
map rows and tile height respectively. See `map-resource-evidence.md`.
The static source reads the products at decompile `430036-430039` and WAT
`1165484-1165507`.

The first map-resource entity handle is the map identity key. It is compared
to a cached handle; map kind/seed are not used by this block. The cache starts
at zero and is initialized lazily (decompile `429863-429880`; WAT
`1164907-1164922`).

## Map Identity Reset

When the first map-resource entity handle differs from the cached handle, the
original performs one frame-local reset before sampling the camera:

| State transition | Decompile | WAT line | Original PC |
| --- | ---: | ---: | --- |
| Cache the new map-resource entity handle | 429881-429882 | 1164931-1164933 | `0x287e2f` |
| Reset the view X interpolation previous value to its target | 429883-429884 | 1164934-1164941 | `0x287e39` |
| Reset the view Y interpolation previous value to its target | 429885 | 1164942-1164944 | `0x287e4e` |
| Set the renderer camera transition latch to `1.0f` | 429886 | 1164945-1164947 | `0x287e5a` |
| Multiply the renderer camera zoom accumulator by `3.0f` | 429887 | 1164949-1164953 | `0x287e65` |

The two axis resets copy current targets into their previous samples, so a map
replacement cannot carry the old map's 120 ms interpolation history into the
new map. The other two writes are renderer-owner state; their public semantic
names remain to be assigned by the typed camera owner.

## Local Zoom Multiplier

Let `view_zoom` be the first view's current zoom and `m` the renderer's local
zoom multiplier. Before combining them, the original applies a conditional
slowdown to `m` when a cached settings/profile condition is active:

```text
if profile_zoom_mode:
    m = float32(pow(1.07, -zoom_decay_seconds) * float64(m))
```

The conditional read and multiply are decompile `429849-429853`, WAT
`1164845-1164851`, PC `0x287d55-0x287d78`. The two-argument original `f481`
is the existing standard `pow` binding, not `exp`; both the power and multiply
are double operations before one float32 narrowing.

It then constrains the multiplier using the exact float32 operation order:

```text
cap = float32(1.2) / view_zoom
floor_or_existing = (zoom_limit_flag || m < 1.0f) ? 1.0f : m
m = (cap < floor_or_existing) ? cap : floor_or_existing
if (zoom_limit_flag || m_was_below_one || cap < floor_or_existing):
    store m
```

The source is decompile `429855-429862`, WAT `1164853-1164884`, PC
`0x287d7c-0x287dc0`. In typed code this is equivalent to
`min(cap, max(1, m))` when `zoom_limit_flag` is false, with the flag forcing
the inner value to `1.0f` before the cap comparison. Preserve float32
narrowing and the original `select` order around zero, infinity and NaN.

The effective zoom target is then `view_zoom * m`; the existing camera zoom
smoothing consumes that target. This document does not duplicate the accepted
follow/zoom smoothing slice.

## Map Extents And Bound Selection

For a non-hidden map resource, the viewport scale is:

```text
base_scale = max(float32(viewport_height) / 1080.0f,
                 float32(viewport_width)  / 1920.0f)
visible_width  = float32(viewport_width)  / base_scale / camera_zoom
visible_height = float32(viewport_height) / base_scale / camera_zoom
```

The map extents are formed from the two unsigned factor products above.
The block computes half-visible sizes and nonnegative map-overflow caps in
float32. The X target explicitly applies `max(target_x - half_visible_x, 0)`.
For finite ordinary extents, the final X center simplifies to:

```text
cap_x = max(map_width - visible_width, 0)
left_x = max(target_x - half_visible_x, 0)
camera_x = half_visible_x + min(left_x, cap_x)
```

This is the exact finite-value simplification of the original `select`
sequence; candidate code should retain the source ordering for non-finite
values.

The Y path keeps the original nested `select` expression rather than sharing a
generic clamp helper. After the source's two-value ordering loop, call the
resulting locals `bound_a` and `bound_b` (their order depends on the sign of
`map_height - visible_height`):

```text
offset_y = target_y + (0.0f - half_visible_y)
camera_y = half_visible_y +
  select_if(bound_a,
            select_if(bound_b, offset_y, offset_y > bound_b),
            bound_a > offset_y)
```

Here `select_if(first, second, condition)` means `first` when `condition` is
true, otherwise `second`; the expression is copied from decompile
`430046-430058` and WAT `1165503-1165563`. The `local.tee 27` before the
comparisons replaces the half height with `offset_y`. Reading the decompiler's
assignment as if it still held half height would change both conditions.
Unlike X, Y does not apply `max(offset_y, 0)`; when the map is smaller than the
viewport, its lower bound is negative. Preserve this operation shape instead
of replacing both axes with a hand-written symmetric clamp until a typed
differential test covers negative, oversized and non-finite extents.

The map-bound branch is skipped when the resource is absent or has its
`repeat_border` property set (decompile `430029-430030`; WAT
`1165457-1165463`).

## Unresolved Dependencies

- The isolated typed map descriptor/cache owner is recovered in
  `world/map_resource.*`; its connection to the existing region component is
  not yet integrated.
- The renderer-owner members used by the two `1.0f` latches and the `3.0f`
  zoom multiplication need names in the candidate camera state.
- The profile/settings condition for the `1.07 * -decay` multiplier is only
  identified by its original globals; its host-facing setting is not recovered
  here.
- This audit does not establish map asset loading, render layers, shake/hit
  effects, complete camera smoothing or browser pixels.

## Unchanged-Slice Differential

`tools/client/recovery/camera-map-owner-probe.mjs` appends two observer
functions containing four byte-for-byte original `f2421` slices. All 7572
original function bodies retain their individual SHA-256 identities.
Only the function, export and code sections receive appended entries; the
other seven sections retain their complete byte identities.

| Slice | Original Byte Range, End Exclusive |
| --- | --- |
| Profile predicate, double `pow`, float cap/floor and conditional store | `0x287d35-0x287dc4` |
| Lazy identity cache, complete entity handle comparison and reset writes | `0x287df0-0x287e76` |
| Effective zoom target multiplication | `0x287ecd-0x287ed9` |
| Absent/disabled resource gates, unsigned extents and viewport bounds | `0x288380-0x28847f` |

Wrappers supply declared camera/view/resource values to the original locals.
Resource lookup and settings initialization are excluded, rather than
reimplemented in the probe. The original `f481` standard `pow` executes
unchanged. Imports throw if reached; successful runs require an empty host
call trace. No transport, authorization or protection routine executes.

The high-level candidate driver is
`tests/client/camera-map-owner-probe-driver.cpp`. It uses the typed owner
API with named state and fields. Original addresses and offsets exist only
in the probe and this evidence, not in candidate source.

The 4236 observations cover:

- lazy cache initialization, zero and full generation-bearing handles,
  identity changes and repeats;
- profile identifier equality and enabled-byte conditions, floor/cap order,
  decay and accumulator reset;
- both renderer latch writes, unchanged targets/timestamps/active flags and
  previous-axis reset values;
- signed zero, subnormal, extreme finite, NaN and infinite float inputs;
- portrait, wide, zero, negative and signed-32-bit viewport limits;
- absent and disabled resources, small/equal/large extents and unsigned
  extent-product wraparound;
- deterministic raw-bit samples and a 240-frame chain of prior observed
  owner state with repeated/replaced map identities.

Only NaN payloads are normalized. Every other state/result bit must match,
including signed zero. The test driver projects the typed transition event
onto the two original renderer latch writes; this verifies the event contract,
not a production renderer integration. Each chained frame supplies the prior
original result as the next declared input to both implementations.

Commands:

```sh
node --test tests/client/camera-map-owner-probe.test.mjs
node tools/client/recovery/camera-map-owner-probe.mjs reports/client/camera-map-owner-differential-native-v2-20261231.json
node tools/client/recovery/camera-map-owner-probe.mjs reports/client/camera-map-owner-differential-sanitized-v2-20261231.json --sanitize
node tools/client/recovery/camera-map-owner-probe.mjs reports/client/camera-map-owner-differential-sdk-v2-20261231.json --sdk /opt/homebrew/bin/em++
```

The reports retain compiler identity, pinned SDK executable hashes, candidate
source hashes, observer/slice hashes and every input/output. This differential
does not accept a complete `f2421` frame, resource ownership/lifetimes, browser
pixels or the final camera pipeline. No production caller is added.

| Run | Observations | Mismatches | Report SHA-256 |
| --- | ---: | ---: | --- |
| Native | 4236 | 0 | `9778716197ed557423b0181f8edafdafada96959c3f1196f33a55cd22f1d2870` |
| ASan/UBSan | 4236 | 0 | `06c92d28a64e00729e88a954aaa47a090cc9adc39a8ad1a928f73b13a12b783d` |
| Pinned Emscripten 6.0.10 | 4236 | 0 | `9627b1d1ccc49622096425ab5ca8183b81d707831d264b1bc037f8f1e55c41c6` |

The core test also passes natively, under ASan/UBSan and with pinned
Emscripten. The focused camera-map, wire-camera animation and session-frame
Node regression run passes 3/3. Format and `git diff --check` pass.

## SessionWorldOwner Integration Boundary

The current typed session owner exposes only the following camera inputs:

| Required map-owner input | Current typed source | Status |
| --- | --- | --- |
| view target X/Y | `HomeWorldEntity::view.camera_x/camera_y`, delivered through `WorldViewObserver` into `CameraWireAnimation` | Available as wire interpolation; `sample_wire_camera()` returns the interpolated values. |
| view zoom | `HomeWorldEntity::view.zoom` | Available and already copied into `wire_camera().zoom`. |
| map identity | `HomeWorldEntity::transform.map_handle` is present, but `sample_wire_camera()` currently selects the view owner, not a resolved map-resource owner | Candidate handle exists; first map-resource owner selection and generation semantics are not wired. |
| map extents | no field in `HomeWorldEntity::region`, `HomeWorldTransform` or `WorldViewState` | Missing. `HomeWorldRegion` currently has only `resource_kind` and `seed`. |
| bounds-disabled/hidden bit | no typed field in the decoded world model | Missing. |
| profile zoom mode and decay | `SettingsProfile` has loadout zoom values, but no selected-loadout/decay owner is connected to the camera path | Missing. Do not infer this from `SettingsLoadout::zoom`. |
| viewport width/height | `HomeApplication::scene_.viewport().pixels.width/height` | Available at the browser owner, but not passed by its world-frame callback to `SessionWorldOwner`. |

The safe future call boundary is therefore:

1. keep the first-view and camera-owner selection from
   `SessionWorldOwner::sample_wire_camera()`;
2. add a typed map-resource descriptor to `HomeWorldEntity` only after the
   corresponding original component fields and owner lifetime are recovered;
3. pass an explicit browser viewport and recovered profile-state owner into a
   map-camera stage;
4. call `resolve_camera_map()` only after all of those values are present
   and before sampling the two wire-axis animations;
5. call `resolve_camera_map_bounds()` only when the decoded map descriptor
   supplies both unsigned extent products and the original disabled gate.

Until steps 2-3 are recovered, wiring the independent owner into production
would require inventing extents, profile predicates or decay values. The
unchanged-slice differential proves the owner against its declared typed inputs,
not the missing session/resource lifecycle.

`CameraWireAnimation` currently exposes only a const state view; production
integration needs a named operation that resets previous X/Y to current targets
without resetting timestamps or active flags. The existing full `reset()` is
not equivalent. Likewise, `CameraMapState` lifetime must not be assigned to
`replace_epoch()` by assumption: the original cache in this slice is a lazy
global, not an observed per-epoch member. Its cross-session reset sites and the
two renderer latch owner lifetimes remain unrecovered.
