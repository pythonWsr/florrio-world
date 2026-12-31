# Gameplay Control Sampling

Date: 2026-12-30. This batch is deliberately unwired. It does not change the
browser source list, shared registrations, `HomeApplication`, homepage behavior
or the production client selection.

## Authority

Authority is `reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`,
and its companion JavaScript, SHA-256
`bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
The current server is never a restoration specification.

Evidence is local WABT decompilation, instruction-index inspection, WAT
confirmation and unchanged original-Wasm execution, not REA Evidence.
The local generated decompilation starts f2416 at line 408796. Its sampling
prefix is separate from collision prediction, velocity smoothing and
publication. The temporary decompilation and WAT are navigation artifacts,
not build inputs.

## Production Boundary

New files:

- `client/input/gameplay_controls.hpp`
- `client/input/gameplay_controls.cpp`

The module borrows the existing `Keyboard` owner and consumes named snapshots
of connection/view readiness, UI blocking, cached device detection, settings,
mouse/action surfaces, scene gates and a resolved player/camera transform.
It has no allocation, original address, heap-layout emulation, dynamic
dispatch table, replacement libc function, browser or server dependency.
All sampling work is bounded constant time.

`try_sample_gameplay_input` returns no sample unless both the connection's
current-entry collection and its current-view entry are present. A current
view without a followed entity still samples buttons, rotation and zoom, but
returns positive-zero angle/distance.

`gameplay_analog_mode` preserves the cached detector predicate:
mobile detection, or touch availability/positive signed contact count without
mouse override. Whole original f1560 confirms the keyboard predicate is
`!mobile && (mouse_override || (!touch_available && touch_count <= 0)) &&
keyboard_setting`. The settings-initialized gate is separate and belongs to
the sampling caller. No browser-detector implementation is inferred here.

`GameplayUiBlockState` represents the five original object-equality roles,
the modal bit and a selected object's already-resolved virtual blocker.
The role names intentionally do not guess which incomplete page owns each
original object. Resolving pointers and callbacks remains with the outer
controller; this snapshot does not establish side-effecting callback
equivalence.

Ordinary buttons retain this order:

1. Promote the tutorial byte and shift it left by two.
2. In analog mode, read the active or fallback action surface. Its primary
   byte is ORed without normalizing it; any secondary byte sets bit two.
3. Otherwise, read independent mouse bytes only without pointer capture.
4. Add Space and either Shift only when UI is unblocked and pointer capture
   is absent.
5. Apply the separate, neutrally named supplemental bit-eight scene/mode gate.
6. If settings are initialized, invert attack only when the existing defend
   bit is clear, then invert defend.

The supplemental gate is represented by its resolved source facts rather
than invented gameplay meaning. An available primary scene permits it when
the followed entity is absent or its scene byte is clear. With no primary
scene, the separate fallback scene byte is required. Warp and current-scene
readiness retain their earlier vetoes.

The movement branches preserve:

- Keyboard WASD and physical arrow scancodes, opposite-direction cancellation,
  retained previous angle at zero movement, `atan2f` and distance 1000.
  UI blocking zeros only this movement branch.
- Analog active/fallback angle and magnitude times float 200, without a clamp.
- Pointer screen-to-world arithmetic: signed-i32 pointer coordinates first
  narrow to float, then promote to double for the half-viewport subtraction;
  that difference narrows before float division. Viewport ratios, scale,
  camera addition and angle arguments remain float. Resolved double player
  coordinates narrow only at their original uses. Radial distance uses
  promoted float coordinates, double square-root, float narrowing and
  float minus five/max-zero. Pointer capture sets only the final distance
  to zero and still computes angle.

The existing `gameplay_rotation_control` and `GameplayInputSample` are reused.
This module does not publish, queue or serialize the sample. Those preceding
bounded modules are documented in [Gameplay Input](gameplay-input-evidence.md).

## Original Observer

The observer appends seven instruction slices to the original module without
replacing original instructions. Every one of the 7,572 original defined
function bodies and every unedited section retains exact byte identity.
The original device and transform caches are explicitly initialized in the
fixture, so no browser detector or transform callback is needed.

| Slice | Original f2416 Byte Range | Observation |
| --- | --- | --- |
| Connection | `[0x263f01,0x263f2b)` | Early connection/view exit |
| UI | `[0x263f2b,0x263fac)` | Five roles, modal and virtual blocker |
| Buttons | `[0x264041,0x2642c5)` | Device selection, ordinary buttons, bit eight and inversions |
| Movement | `[0x26468a,0x264983)` | Entity gate and full sampling expression, before prediction |
| Rotation | `[0x263fdb,0x264025)` | Existing normalized setting |
| Keyboard arguments | `[0x2646ed,0x264767)` | Independently captured original `atan2f` inputs |
| Pointer arguments | `[0x2648a4,0x264946)` | Independently captured original `atan2f` inputs |

The connection observer recreates one enclosing exit block. The movement
observer closes its existing outer block immediately after sampling, before
collision prediction. The UI virtual-return fixtures use unchanged original
f434/f461 through their existing table slots, not replacement host callbacks.
Whole original f1560 and f651 execute unchanged. All host imports throw if
reached; the reports contain zero host calls.

WAT confirms the original two movement `atan2f` calls use float arguments,
the pointer subtraction narrows before division, and the analog magnitude
is multiplied by float 200. WAT for f1560 confirms signed `touch_count <= 0`
and the mouse-override selection.

## Validation

Final reports:

- `reports/client/gameplay-controls-differential-sdk-v1-20261230.json`
- `reports/client/gameplay-controls-differential-native-v1-20261230.json`
- `reports/client/gameplay-controls-differential-sanitized-v1-20261230.json`

Each report has 6,606 observations: 2,048 physical key combinations,
960 device/settings/UI combinations, eight early connection cases, eight
virtual/modal/capture cases, 200 action/inversion cases, 1,536 supplemental
scene gates, 96 analog exceptional-float cases, 126 pointer cases, twelve
rotation cases, twelve absent-entity cases and 1,600 deterministic finite
combined cases.

The pinned Emscripten 6.0.10 run has zero mismatches. Float comparison is
bit-exact except equivalent NaN payloads. The reports retain compiler,
toolchain, original-body, slice, harness and candidate-source identities,
and verify that candidate inputs do not drift during a run.

Native Darwin and native ASan/UBSan each retain 368 real `atan2f` angle
differences and zero unexplained differences. These are not zero-mismatch
runs or a weakened SDK acceptance. Each differing angle is reproduced by a
separate direct host `std::atan2(float,float)` call using independently
captured original arguments. Every other sampled field still matches.
For example, positive zero with negative unit X produces original
`0x40490fdb` and Darwin `0x40490fda`. No custom trigonometry implementation
was added to hide this library boundary.

The independent core program passes native, native ASan/UBSan and pinned
Emscripten execution. Both focused Node tests pass, with no skips:
the new control observer and the preceding opcode-73/rotation/publication
observer.

```sh
node --test tests/client/gameplay-controls-probe.test.mjs \
  tests/client/gameplay-input-probe.test.mjs
node tools/client/recovery/gameplay-controls-probe.mjs NEW_REPORT \
  --sdk /opt/homebrew/bin/em++
node tools/client/recovery/gameplay-controls-probe.mjs NEW_REPORT --sanitize
```

## Remaining Boundaries

There is no new automatic-attack/defend toggle-history owner in this batch.
The original direct references inspected for the two inversion bytes lead
to settings/profile decoding, settings serialization and f2416 consumption.
That bounded search does not establish the absence of another indirect UI
or controller mutation. The inversion settings are not renamed into an
unproven auto-toggle mechanism. Shared Keyboard held/pressed/released history
and the preceding publication state remain their existing separate owners.

Administrative flags, their toggle history and commands, collision prediction,
smoothed velocity, natural current-view/player resolution, browser device
selection, complete controller traversal, sample scheduling/publication,
queue acceptance and transport framing remain separate work. This module
must not be treated as a full f2416 replacement.

No CMake, shared test runner, browser, page or registration file changed.
Future explicit linking needs `input/gameplay_controls.cpp`,
`input/gameplay_input.cpp` and `input/keyboard.cpp`. The outer owner must
supply recovered source facts and use the optional early-exit result.
The module is unwired and makes no new browser, homepage, authorization,
gameplay, production-switch or two-artifact delivery claim.
