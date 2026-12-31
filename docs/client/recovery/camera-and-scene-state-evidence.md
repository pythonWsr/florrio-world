# Camera Projection And Scene State

This batch restores independent high-level boundaries. It does not restore the
complete camera owner, the original inactive-context initializer, gameplay
rendering or a browser acceptance path.

## Identity

Authority: `reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
The paired JS SHA-256 is
`bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
Local WABT 1.0.41 produced the decompile and WAT identities recorded in
[stage2-entry-boundary-20261230.md](stage2-entry-boundary-20261230.md).
Their identities were rechecked for this batch. These are local observations,
not REA Evidence records.

## Socket Animation

`browser::advance_session_socket_progress` restores the distinct socket-present
animation in original `f1925`, byte range `0x1a165e..0x1a16ee`. It is not the
linear scene transition.

The elapsed frame delta is narrowed to float and then promoted to double.
The exponential rate is the exact double `-0x1.1acd906473930p-6`
(`0xbf91acd906473930`). The target is one for socket-present and zero otherwise.
The amount is `raw > 0 ? 0 : min(-raw, 1)`, where
`raw = expm1(elapsed * rate)`. The original `f392` is the standard exponential
minus-one operation; candidate code uses `std::expm1`, not a recreated runtime
math implementation. If the amount is positive but the double addition makes
no progress, original `f388` steps with `nextafter`; candidate code uses
`std::nextafter`. The result is narrowed to float.

`SessionFrameOwner` now stores this separately from `scene_progress`. Its
explicit logical reset clears both; a physical reconnect alone does not reset
the partial typed owner. Full original session/context lifetime is unaccepted.

## Root UI Latches

`browser::advance_session_scene_latches` restores only the state-producing
prefix in original root UI `f3969` (decompile 567576-567616,
byte range `0x39d403..0x39d52a`). The original function starts at decompile
566550; the previously ambiguous enclosing function number is now confirmed.

The typed inputs distinguish dense-view collection count, a non-null first
view, its resolved followed entity, presence of the scene-flags component, and
its first byte. These are separate facts, including states that are normally
unreachable in a normalized owner. Existing neutral latch names are retained.

When the transition latch is set, a missing collection, null first view, owner
flag or resolved followed entity bypasses primary/fallback production. It clears
only when a non-null first view has no followed entity and owner flag is false.
An already-set primary latch also bypasses fallback writes.

A resolved followed entity writes fallback according to the scene component's
presence/first byte. It sets primary when that byte is nonzero or warp is
inactive. A view without a followed entity writes fallback and can set primary
only through the owner flag while warp is inactive. Missing view/collection
does not overwrite fallback.

The subsequent conditional automatic reliable-command branch is deliberately
excluded. The helper must run during root UI after the world frame, not before
the main frame's scene-target observation. It is not automatically invoked by
`SessionFrameOwner::observe`, which receives the earlier latch snapshot.
Other latch setters/resets remain unaccepted.

## Camera Projection

`world/camera.hpp/.cpp` adds `CameraPose`, `CameraViewport` and
`CameraVisibleRectangle`. There are no original heap addresses, offsets,
anonymous camera slots or manual runtime objects in candidate code.

`camera_visible_rectangle` restores the bounded viewport tail of original
`f2421`, decompile 430154-430170, byte range `0x288796..0x288826`.
It computes the scale as
`zoom * (height / 1080 > width / 1920 ? height / 1080 : width / 1920)`
with original float conversions/divisions. The half-size subtraction is done
in double before narrowing. No new dimension or zoom clamp is introduced.

`camera_to_canvas` restores complete original `f797` (decompile
162296-162360; body bytes 573129-573705): translate by viewport half-size,
scale, then translate by negative camera position. It accepts arbitrary parent
affines. Explicit affine composition retains zero cross-products and original
parenthesization so signed zero, infinities and NaNs follow the same arithmetic.
The original dirty byte is represented by the caller's transform update
contract; the pure candidate function returns the updated matrix.

This does not restore `f2421` camera follow acquisition, 120ms view animation
ownership, zoom-wheel settings, map replacement reset, shake, bounds clamp,
zoom reliable command or their frame lifecycle.

The later [camera animation batch](camera-animation-evidence.md) separately
accepts wire interpolation ownership and the acquisition/position smoothing
subexpressions. Its [snapshot playback dependency](snapshot-playback-evidence.md)
restores the per-snapshot clock schedule. Neither accepts the final camera,
intervening map/zoom/shake branches or complete world rendering.

## Differential Verification

`tools/client/recovery/session-frame-probe.mjs` appends unchanged original
instruction slices and exports unchanged original `f891` and `f797`. All 7,572
original bodies and every untouched section are verified unchanged. Layouts and
numeric locators exist only inside the evidence harness. Undeclared host calls
throw, and no host imports were observed.

The socket wrapper supplies the narrowed/promoted elapsed delta. The latch
wrapper copies the original three opening blocks and their unchanged prefix,
then closes the outer exit block without entering the later automatic action.
The viewport wrapper supplies the camera local and saves its final scale to an
unused fixture field for observation.

Each runtime passed 4,872 comparisons with zero mismatches:

| Observation | Count |
| --- | ---: |
| Scene gate/target | 1,024 |
| Root UI latch combinations | 1,024 |
| Linear progress boundaries/sequence | 976 |
| Surface threshold | 14 |
| Socket animation boundaries/sequence | 976 |
| Full camera-to-canvas matrix | 429 |
| Visible rectangle and canvas scale | 429 |

Camera coverage includes signed/zero/extreme dimensions, portrait/landscape
ratios, arbitrary parent affines, zoom zero/negative/infinite/NaN and special
float values in every pose/matrix field. NaN payloads are normalized; all other
output bits and booleans are compared exactly.

Reports:

- `reports/client/session-frame-differential-native-v4-20261230.json`
- `reports/client/session-frame-differential-sanitized-v4-20261230.json`
- `reports/client/session-frame-differential-sdk-v4-20261230.json`

The probe SHA-256 is
`432ba3e81cde808e1d7192c1cfe1847efb779eb1971e3088e39816eff6c6d80f`.
Native and ASan/UBSan use Apple Clang 21.0.0. The pinned Emscripten runtime is
6.0.10-git, lock SHA-256
`0796fdf0d7ab6a4cdb9f0b5074b17841a34d2c5ee547ff80c003dda6d8d552c4`.
The SDK compiler and linker hashes are recorded in its report. Candidate source
identities are checked before compilation and after execution.

Reproduce with new report paths:

```sh
node --test tests/client/session-frame-probe.test.mjs
node tools/client/recovery/session-frame-probe.mjs reports/client/session-frame-differential-native-v5.json
node tools/client/recovery/session-frame-probe.mjs reports/client/session-frame-differential-sanitized-v5.json --sanitize
node tools/client/recovery/session-frame-probe.mjs reports/client/session-frame-differential-sdk-v5.json --sdk /opt/homebrew/bin/em++
```

The browser runtime source list, production switch and host integration are not
changed by this batch. No Ready action, server exchange, browser frame or
homepage equivalence is claimed by these local comparisons.
