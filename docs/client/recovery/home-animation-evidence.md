# Homepage Toolbar Fade Evidence

This is a bounded static recovery of one homepage animation. It covers the
per-toolbar-item visibility/availability alpha transition in `f3969`; it does not claim
the complete homepage renderer, tooltip text, notification pulse, or browser
pixels.

## Artifact

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Decoded WAT:
  `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.

All conclusions below are from static WAT inspection. The frozen client was not
executed for this slice.

## State And Update

`f3969` iterates the toolbar descriptor table beginning at WAT line 1719157.
Each descriptor is skipped when its descriptor-local `+4` field is nonzero
(1719165-1719169). The animation value is a descriptor-local `f32` at `+160`:

- read and promote to `f64`: 1719170-1719173;
- write the narrowed result back: 1719224-1719228.

The frame delta is already the current frame's `f64` value in local `295`.
The update reuses the clamped weight in `local 294`, computed at
1718858-1718871 from `expm1(delta * -0x1.b6b7d3a7ff01ep-7)`
(approximately `expm1(-0.0133886 * delta)`). The nearby
`local 291 = delta * -0x1.5ea0304af4705p-6` belongs to the later `+800`
transition, not this `+160` update.

For each item, the exact transition is:

```text
current = f64(promote_f32(descriptor.alpha))
target   = 0 or 1
raw      = expm1(delta * -0x1.b6b7d3a7ff01ep-7)
weight   = raw > 0 ? 0 : min(-raw, 1)
next     = current + (target - current) * weight
if weight > 0 and next == current:
    next = nextafter(current, target)
descriptor.alpha = f32(next)
```

The weight computation precedes the loop; its use and writeback are at
1719198-1719228. `call 392` is the Wasm math
implementation of `expm1`; `call 388` is the nextafter fallback. The transition
therefore moves toward the target with an exponential time constant, clamps
negative elapsed time to zero movement through the `raw > 0` select, and
applies `nextafter` if the double-precision intermediate equals the promoted
current value. The final float32 narrowing can still leave the stored value
unchanged.

There is no explicit descriptor-`+160` initialization write in the bounded
`f3969` update or in the inspected toolbar-constructor excerpts. The first
value is read at 1719171. A candidate should therefore make the initial
progress an explicit semantic field (normally supplied as zero by the owning
toolbar model), but this document does not present that zero as a directly
observed constructor fact.

## Target And Gates

The target is assembled immediately before the loop:

1. A broad homepage/renderability gate must pass before this whole block is
   entered. The gate checks global flags at 1718400-1718474, then samples the
   frame delta and prepares the toolbar loop at 1718475-1719157.
2. The exact mask assigned to `local 6` is
   `(load8(4655592) | (load8(5650720) == 1) |
   ((load8(5650632) | load8(4655652)) != 0)) &
   (load8(5455692) ^ 1)` at 1719054-1719074.
   It is reduced to `local 9 = local6 & 1` at 1719159-1719162. When
   `local 9 == 0`, the item target remains zero.
3. When `local 9 != 0`, `call 664` receives the descriptor's `+12` category
   at 1719176-1719184. A false result leaves the target zero.
4. If the descriptor's `+28` callback is absent, the target becomes one
   (1719185-1719192). If present, its indirect result is the target
   (1719193-1719196).

Thus the closed target predicate for this slice is:

```text
live_gate = (local6 & 1) != 0
category_gate = f664(descriptor.category)
target = live_gate && category_gate &&
         (descriptor.eligibility absent || descriptor.eligibility())
```

The candidate receives the already-resolved live and category gates. The
source-level meanings of the global flags are not established here; they must
not be replaced with guessed hover, login, or Ready booleans. The eligibility
callback remains a typed predicate, not an original heap-layout dependency.

The fade update itself is not gated on the predicate being true. When the
predicate becomes false, the same update runs toward zero. The item is only
skipped by the descriptor `+4` check or by the broad outer gate.

## Render Consumers And Ordering

After updating alpha, `f3969` immediately uses the value as `local 255` in the
toolbar-item transform and draw path (1719234-1719420). The update precedes
the per-item draw and input registration.

The same function updates a separate `+800` tooltip/hover fade in the first
pass at 1719349-1719419 and uses that state in a second layout/draw pass
beginning at 1721183. It reads input generation, hover state and current page,
unlike the `+160` availability transition. It uses the same
`expm1`/clamp/nextafter shape but the faster `local 291` rate. Its complete
layout and rendering contract remain outside this implementation.

The outer block also updates a global transition at 1718850-1718894. It shares
the clamped `local 294` weight, but has a different target and owned state; that
global transition is intentionally excluded from this implementation.

## Unknowns

- The complete category-gate and eligibility-callback consumers are not
  established by this static slice.
- The constructor/owner that supplies the first descriptor `+160` value is not
  closed here; zero is an implementation default, not an observed write.
- The separate `+800` fade, notification pulse fields (`+804` and globals around
  `5702916`, `5702920`, `5703564`), and tooltip text/rendering remain separate.
- No runtime or pixel comparison was performed.

## Candidate Verification

`HomeToolbarModel` owns the candidate animation values. The pure alpha helper
is tested at the exact float32 outputs for a 16 ms opening and closing step,
outer-gate hold, NaN propagation, and a tiny duration whose double-precision
fallback still narrows to the same float. The browser fixture exercises the
same helper through the generated Emscripten module; it does not bind that
helper to a homepage renderer.
