# Client Recovery

Requirements: [agent/AGENTS.md](agent/AGENTS.md), version 4.
Authority: original build `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
Updated: 2026-12-31, Asia/Shanghai.

The active user goal is stages **1A, 1B and 2**: complete homepage,
operations/animations, original authorization/communication and entering
playable gameplay through Ready, compiled as only `client.mjs` and
`client.wasm`. Independent subsystem recovery does not replace whole-stage
browser acceptance.

## Acceptance

| Stage | Status | Current Boundary |
| --- | --- | --- |
| 1A Homepage And I/O | In progress | Independent Emscripten homepage, Settings, Changelog, partial Account, natural mouse/touch and persistence have bounded browser regressions. Complete pages, visuals and arbitrary input remain unaccepted. |
| 1B Hello And Authorization | In progress | Native Guest/Hello/same-owner resume interoperability exists. Original stored-account verification, complete Passkey/account ownership and full original startup remain open. Preview HTTP policy/verify is an explicit adapter, not original authorization. |
| 2 Enter Game | Not passed | Typed session playback, scene transition/latches and wire-camera animation are connected. Full map resources, final camera, world commands, entity/layer dispatch and gameplay operations are not connected or accepted. |
| 3 Complete Rendering | Not passed | Isolated renderers are not whole-scene acceptance. |
| 4 Remaining Semantics | Not passed | Pages, callbacks, lifetimes, failures and library-equivalence gaps remain. |

Production still selects the frozen client. No overlay or new display is added
to it. Subsystem probes, fixtures and server interoperability do not establish
complete original visual/protocol equivalence.

## Current Batch

`SessionWorldOwner` now owns queued snapshots, playback time, view-camera
animation owners and scene-frame state. A frozen decode clock gives every
update within one consumed snapshot the same selected timestamp. Registry
replacement retains logical playback, transition progress and scene latches;
logical-session replacement resets them.

The original order is preserved at the recovered boundary:

```text
physical receipt callback
consume existing snapshot queue
logical message/epoch dispatch
append snapshot and attempt consumption

main frame:
observe transition
consume snapshots -> flush -> world frame -> flush -> root UI
```

Current tick and acknowledgment mutate only when a snapshot is consumed,
before entity-body validation/new-tick gating. Acknowledgment is assigned
directly, not maximized; acknowledged request prefixes are erased. Physical
receipts echo arriving epoch/value, including stale epochs; reliable zero
receipts are suppressed. Browser receipts call the send host synchronously
before logical consumption. Unsent requests flush after application effects.

`world_frame` currently samples **wire camera coordinates only**. It is not a
placeholder game renderer or the final followed/clamped/shaken camera.
`input/gameplay_input`, its command writer, and `ui/petal_card_layer_owner` are
typed recovered modules, not complete integrated gameplay or Inventory.

Latest candidate generation and concentrated browser verification completed
without selecting production:

| Configuration | Directory | Wasm SHA-256 | JS SHA-256 |
| --- | --- | --- | --- |
| Diagnostic | `build/client/session-world-diagnostic-20261231-v3` | `8f5b4bf52fdc30d6a6b903a4863fc1ccb028010669de7a0013162bd2bddc2e0f` | `8177f2d6c50f63de81d0c62276e3ae31316aeb19074ca665ff751c2c484cfcb8` |
| Release | `build/client/session-world-release-20261231-v3` | `1ba524b32845911589db51de188d63160841334d244a1333850840238302090f` | `05e6e47de070b67ac255c9143c051e8645a094bad8061248277be847ab62ca00` |

Verified in this batch:

- transport core native, ASan/UBSan and pinned Emscripten: pass;
- retained browser owner suite: 72/72, both diagnostic and release;
- real native-host homepage network check: 3 viewports, zero page errors;
- authorization rejection and HTTP/native isolation: pass;
- session-world core native, ASan/UBSan and pinned Emscripten: pass.

Earlier candidates and failed runs remain retained as history. The browser
owner run is intentionally a concentrated regression, not complete homepage
visual equivalence.

## Independent Work

- `TransformOwner` retains stable nodes and complete generation-aware
  parent/selection identities with iterative frame-cached resolution.
  Pinned Emscripten matches 192 original scenarios / 576 observations exactly.
  Native/sanitizer portability checks retain 72 exact coordinate-bit
  differences from native libm and use explicit position-only tolerance.
  Map-reference lifetime and original same-frame structural invalidation
  remain unaccepted; the owner is not yet wired into the browser.
- `input/gameplay_controls` is an isolated input-sampling draft under
  original comparison, not registered or connected to live command sending.
- `CameraMapState` is an independent typed owner for map identity/reset,
  profile zoom and viewport bounds. Its original unchanged-slice differential
  is recorded in the Camera Map Owner evidence. It has no production caller
  and does not establish final camera or homepage acceptance.

## Evidence

- [Session Entry Boundary](docs/client/recovery/stage2-entry-boundary-20261230.md)
- [Snapshot Playback And Receipt Timing](docs/client/recovery/snapshot-playback-evidence.md)
- [Camera And Scene State](docs/client/recovery/camera-and-scene-state-evidence.md)
- [Camera Map Owner](docs/client/recovery/camera-map-owner-evidence.md)
- [Camera Animation](docs/client/recovery/camera-animation-evidence.md)
- [View Reference Lifetimes](docs/client/recovery/home-world-lifetime-evidence.md)
- [Transform Owner](docs/client/recovery/transform-owner-evidence.md)
- [Authorization Gaps](docs/client/recovery/authorization-next-boundary-20261230.md)
- [Homepage Coverage](docs/client/recovery/homepage-coverage.md)
- [Two-Artifact Packaging](docs/client/recovery/two-artifact-packaging-evidence.md)

## Constraints

Browser CMake explicitly selects high-level C++20 sources and Emscripten-owned
runtime/bindings. Generated `client.mjs` embeds browser adapters and resources;
`client.wasm` is the only second client artifact. Production code does not use
original heap coordinates, hand-built vtables or frozen-client fallback.

No protection verifier is reconstructed or bypassed. Missing trusted
capabilities remain explicit failures. Server code is an interoperability
reference, never the behavior specification.

## Next

Finish concentrated validation of the physical-open/shared-storage transport
batch against exact new artifacts, inspect browser screenshots, and retain a
usable preview. Continue the remaining homepage page owners, original
visual/input behavior and authorization boundaries, alongside typed map,
transform, camera and gameplay integration. Ready must enter the original
server-driven lifecycle, not act as a local scene toggle.

Earlier implementation inventories, candidate hashes and reports are preserved
in [December 31 History](docs/client/recovery/progress-history-20261231.md) and
[December 30 History](docs/client/recovery/progress-history-20261230.md).
