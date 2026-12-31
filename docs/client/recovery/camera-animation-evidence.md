# Camera Wire Animation And Follow

This is a bounded recovery of view-camera interpolation and camera-follow
smoothing. It does not accept the complete world camera or a gameplay renderer.
No server source was used as a specification.

## Original Identity

- Wasm: `reference/52618cae/client.wasm`.
- Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JS SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Static navigation: `/private/tmp/florr-client-52618cae.dcmp`,
  original `f1568` full/sparse view decode and `f2421` camera block,
  decompile 429832-430148.

These are local WABT/static and execution observations, not new REA Evidence
records. Original function numbers and numeric locators are confined to
analysis/probes; production uses typed animation and camera fields.

## Wire State

`world::CameraWireAnimation` observes camera X/Y updates through the typed
`net::WorldViewObserver`. Every update, including a repeated target, advances
only that axis's interpolation state. Each view entity must own an independent
instance, and removing/replacing the view removes its instance.

Original `f1568` updates the float previous/target pair and double timestamp.
An already initialized axis first samples its old target using
`clamp((now - timestamp) / 120, 0, 1)`, stores that sampled previous value,
then replaces timestamp and target. A first full value snaps previous to the
new target. A first sparse value begins from the existing previous value
(zero in the constructed view), rather than taking the full-value snap path.
Full and sparse updates both establish initialized state.

The observer receives already normalized wire floats through `PacketReader`;
the animation must not independently reinterpret protocol bytes. Wire negative
zero, subnormals and nonfinite numbers normalize to positive zero before it.
The animation itself preserves ordinary float subtraction before promotion
to double, then narrows the final interpolated result to float.

The clock during all fields of one decoded snapshot is constant, selected by
the snapshot playback schedule. `f1568` installs that clock before parsing and
restores the prior clock after consuming the snapshot. Sampling outside decode
uses the world frame's current clock. Thus raw wall-clock reads during each
observer callback would not reproduce a backlog's animation timestamps.

## Follow Smoothing

`advance_camera_follow` restores the acquisition and position subexpressions
from `f2421`, but not the intervening shake, zoom or map-bound branches.
Its inputs are the already selected/clamped target and followed predicate:

- Follow acquisition approaches blend `1` with exact rate
  `-0x1.93630aa0b9d5ap-9` per millisecond, after float narrowing of frame delta.
- Absence of a followed entity resets blend to `0.2f`.
- The first followed frame snaps blend and position; later blend above
  `0.99999` also snaps the position weight.
- Otherwise position weight is
  `-expm1(log(1 - blend) * 0.06 * float_delta)`, with original clamp order.
- Positive weights that cannot progress in double use standard `nextafter`
  toward the target before narrowing to float.

Standard `expm1`, `log` and `nextafter` are reused. No standard-library
implementation, vtable or original heap layout is reproduced.

## Differential

`tools/client/recovery/camera-animation-probe.mjs`:

1. Checks both original artifact identities.
2. Adds exports for unchanged original `f1514`/`f1568`, which construct a world
   and decode declared view records. No transport codec is executed.
3. Appends read-only wrappers containing unchanged `f2421` ranges:
   X sample `0x287e76..0x287ecd`, Y sample `0x287ed9..0x287f30`,
   acquisition `0x287f55..0x287fde`, position `0x28847f..0x28861a`.
4. Verifies all 7,572 original function bodies are unchanged and retains their
   aggregate identity, preserved sections and each copied range identity.
5. Compares original/candidate state bits, sampled values and per-axis sample
   clock reads. NaN payloads only are normalized.

Each toolchain passes **1,236 observations, zero mismatches**:

- `reports/client/camera-animation-native-v2-20261230.json`.
- `reports/client/camera-animation-sanitized-v2-20261230.json`.
- `reports/client/camera-animation-sdk-v2-20261230.json`.

The SDK report verifies the pinned Emscripten toolchain. The sanitized run uses
ASan/UBSan. Cases cover first/repeated full and sparse updates, independent
axes, deterministic sequences, clock boundaries, signed zero and normalized
wire extremes; follow cases additionally cover negative/nonfinite delta,
blend extremes, exceptional coordinates, and acquire/release sequences.

Reproduce:

```sh
node --test tests/client/camera-animation-probe.test.mjs
node tools/client/recovery/camera-animation-probe.mjs /tmp/camera-native.json
node tools/client/recovery/camera-animation-probe.mjs /tmp/camera-sanitized.json --sanitize
node tools/client/recovery/camera-animation-probe.mjs /tmp/camera-sdk.json --sdk /opt/homebrew/bin/em++
```

## Remaining Scope

Map identity changes, zoom-wheel settings, zoom smoothing/reporting, shake and
hit effects, map bounds, resource selection, render layers and the final camera
owner remain unaccepted. Interpolated wire coordinates are not the final world
camera. No Ready action, gameplay frame, server exchange or browser-pixel
equivalence is claimed by these probes.
