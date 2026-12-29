# Settings Screen Clip Evidence

## Artifact And Scope

This is an independent local Wasm investigation, not REA Evidence. The artifact is
`reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.

The reusable probe is
`tools/client/recovery/input-screen-clip-evidence.mjs`. Its current report is
`reports/client/input-screen-clip-original-20261229-0721.json`.
`tests/client/input-screen-clip-evidence.test.mjs` passes 3/3, with retained TAP at
`reports/client/input-screen-clip-evidence-tests-20261229-0724.tap`.

The report records original section/body identities, copied instruction ranges,
the helper epilogue, exact f32 point bits, hit observations, and limitations.
No production files or browser entry points are changed by this probe.

## Observations

1. `f426` registers the target even when its clipped path is empty. When current
   clipping is enabled it intersects the supplied region with the current clip;
   ordinary routing must use the current registration list.
2. In the eleven bounded axis-aligned cases, the live point vector matches a
   strict-positive-area rectangular intersection bit-for-bit. Positive output
   is ordered top-left, top-right, bottom-right, bottom-left. The cases include
   containment, partial intersection, positive scale 0.75 and 1.25 with
   translation, and the real Credits Privacy Policy partial height.
3. Rectangles touching only at an edge/corner, zero width/height clips, and a
   NaN-width clip produce empty live paths. Inclusive membership in each
   independent rectangle is not sufficient to model intersection degeneracy.
4. The real retained `f3710` sequence
   normal -> partial -> zero -> zero -> normal -> NaN layout width -> normal
   distinguishes an unregistered target from a registered empty target. At a
   640x510 viewport the Terms target is unregistered, although directly testing
   its old path still hits. At zero size both links register, but both live paths
   are empty and `f949` rejects all sampled old corners/centers and screen points.
5. Zero-size rendering leaves old inline coordinate bytes in the target.
   Those bytes are not the live path. The probe reads the path's current point
   vector and calls original hit functions instead of treating inline bytes as
   live geometry.
6. NaN layout width in this retained-constructor fixture does not produce a NaN
   transformed viewport: it retains normal live geometry. It must not be
   conflated with constructing a NaN clip.

## Capture And Cache Lifecycle

`f471(cache16, path, 0)` prepares a path snapshot. `f949(cache16, point8)` returns
the hit result; point8 contains two f32 coordinates. `f471` does not accept
`(target, x, y)`.

The capture observer appends an analysis-only helper containing original
`f1925` instructions at `[0x19d8e5,0x19d8ef)` and
`[0x19ef0b,0x19f004)`. All original function bodies remain unchanged. It restores
its own stack and returns the selected target. With the target first registered
normally and then re-registered under an empty clip, original `f949` returns zero
but the retained-capture block yields:

| State | Selected | Effect |
| --- | --- | --- |
| Current generation, held, capture enabled | Yes | Hovered, still down |
| Stale generation, held, no release | No | No capture update |
| Stale generation, release, capture enabled | Yes | Released, down cleared |
| Capture disabled | No | No capture update |

Fresh temporary cache snapshots are released after each observation. Their first
word owns a `SkPathRef` reference: decrement its refcount, and if the old count
was one, call original `f371(storage + 4)` then `f362(storage)`. The probe then
frees cache storage through `f362`. This follows the original cleanup pattern in
`f1925` and `f471`; it is analysis-only artifact access.

## Limits And Historical Reports

These observations support a high-level axis-aligned screen scissor for the
Settings scale/translation domain, not a general Skia path engine. They do not
establish behavior for arbitrary rotated/sheared polygons, extreme coordinates,
full natural frame routing, touch capture, account flow, or rendered pixels.
The copied capture block runs with press/secondary flags false and caller-owned
empty release-touch storage. No browser or account request is executed.

The initial wider 18-group/785-point exploration is retained unchanged at
`reports/client/input-screen-clip-review-initial-20261229.json`; its broader final
limitation about invalid paths preserving state is superseded by the live-path
observations above. The initial real-Credits sequence is retained at
`reports/client/input-screen-clip-credits-lifetime-initial-20261229.json`.

Reproduce with a new output path:

```sh
node tools/client/recovery/input-screen-clip-evidence.mjs /private/tmp/screen-clip.json
node --test tests/client/input-screen-clip-evidence.test.mjs
```
