# Settings Dropdown Popup Evidence

Progress is tracked only in the root `RECOVERY.md`. This document records
the bounded popup paint, selection and scroll contract.

## Recovered Contract

`SettingsDropdownOwner::render_popup` uses the row's typed origin, scale
and allocated-width anchor, independently of the current parent transform.
It measures the control before checking owned focus. With focus, it retains
the original keyboard transition, complementary border, fill, viewport clip,
fitted content transform, row highlight and text command order. All options
are drawn, including rows outside the clip. The parent context is restored.

Selection uses only the first activated pointer. A qualifying mouse
activation takes precedence over touches; an unheld first mouse activation
does not fall through to a later touch. The original carried clip, popup
viewport and transformed row must all contain a hit. A valid active point
suppresses independent mouse hover, even when that active point misses.
Selection updates the selected index and releases only this popup's focus.
The code does not invoke preference callbacks during paint.

Popup motion and scrollbar behavior reuse `settings_scroll` and
`settings_scrollbars`. The original popup inset is represented by the named
`SettingsScrollbarFrame::padding` field set to `8.0f`; the default remains
zero for Settings pages. No second scrolling implementation, original heap
layout, ABI bridge or standard-library replacement was added.

Original references: popup f3686, scrollbar f639, carried clip f640,
motion f641, rectangle wrapper f418, pointer ordering f837, clip/point f2018
and path containment f949. Function numbers occur only in analysis evidence.

## Differential

- Original build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JS SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Oracle: `tools/client/recovery/settings-dropdown-probe.mjs`.
- Candidate: `tools/client/recovery/settings-dropdown-popup-candidate-probe.mjs`.
- Driver: `tests/client/settings-dropdown-popup-driver.cpp`.

All 6,372 popup cases pass. Complete Canvas bytes are compared, together
with selected/hover/focus state, geometry, float motion/bar state and parent
context float bits. Cases cover the three dropdowns and text metrics,
keyboard/focus descendants, invalid selected/hover values, fill/fit modes,
negative dimensions, mirrored anchor scales, parent transforms, signed zero,
palette/cache/alpha state, mouse generation and activation, touch ordering,
viewport and inherited clip boundaries, wheel/inertia/direct movement,
surface size/render scale, and device/desktop fallback behavior.

All original function bodies and non-code/non-export sections are unchanged.
The original constructor regions and explicit test exports are retained with
their byte identities in the reports. The report is not a replacement client.

| Report under `reports/client/settings-dropdown-popup-candidate-2026-12-29/` | Cases | Mismatches | SHA-256 |
| --- | ---: | ---: | --- |
| `expanded-verified-report.json` | 6372 | 0 | `71f9759848495dd0b66cdd35592ce7c9c13eaf80fc1448d4ae6611c80e333a4b` |
| `asan-report.json` | 6372 | 0 | `624d3cfb3a5da9ebf0d7f37b4535d7070c5e6eddfe8c85ee379d0e6538d2c64f` |
| `sdk-report.json` | 6372 | 0 | `624d3cfb3a5da9ebf0d7f37b4535d7070c5e6eddfe8c85ee379d0e6538d2c64f` |
| `scrollbars-padding-report.json` | 459 | 0 | `302c9916d981365d83d2a432cfe884745be9f647db4403aa0a438aaae3ae597a` |

The native sanitizer and SDK reports include the current source manifest;
their identical hashes reflect byte-identical observations. The standalone
scrollbar suite retains the existing 367 zero-padding cases and adds 92
popup-padding painting, drag, capture and hit-geometry cases.

## Preserved Failures

- `initial-report.json`: 153 cases, 48 mismatches. The popup shared a
  zero-padding scrollbar before the original eight-unit inset was recovered.
- `expanded-initial-report.json`: 6372 cases, 852 mismatches.
  `expanded-normalized-report.json`: 6372 cases, 24 mismatches. These exposed
  analysis-fixture device and normalized-movement setup errors, not a new
  production scroll algorithm. Physical touch mode includes the original
  device flag. Nonempty touches without desktop ownership select touch
  physics; absent touches retain desktop fallback. Normalized movement also
  requires a held mouse in this fixture.
- `carried-clip-fixture-failure.json`: the analysis fixture passed a
  rectangle wrapper to a function expecting its internal path. Original
  f418 allocates a 436-byte wrapper and the path begins four bytes later.
  WAT and decompilation were checked before correcting only the probe's
  allocation and argument. Production uses `input::Rectangle`.

All witnesses remain separate files. The report writer uses exclusive
creation and does not replace an earlier report.

## Reproduction

```sh
node --test tests/client/settings-dropdown-candidate.test.mjs \
  tests/client/settings-dropdown-paint-candidate.test.mjs \
  tests/client/settings-dropdown-popup-candidate.test.mjs \
  tests/client/settings-dropdown-probe.test.mjs \
  tests/client/settings-scrollbars-probe.test.mjs
node tools/client/recovery/settings-dropdown-popup-candidate-probe.mjs \
  --out /tmp/new-dropdown-popup-report.json
```

All five Node tests pass. `tests/client/settings-dropdown-core.test.cpp`
also passes native ASan/UBSan and the locked Emscripten `6.0.10-git`
compiler with frozen cache, strict float flags, no exceptions/RTTI, a 1 MiB
stack and stack-overflow checking. The core test exercises actual popup
painting, selection/focus release, text caches, clipping, wheel movement,
no-focus measurement and parent-state restoration.

For compiler-specific full differentials, build the same popup driver and
run the candidate probe with one of the mutually exclusive environment
variables `CLIENT_DROPDOWN_POPUP_NATIVE_DRIVER` (native executable) or
`CLIENT_DROPDOWN_POPUP_DRIVER` (SDK Node module). The probe records all
candidate source hashes in either mode.

## Integration Boundary

The complete typed popup API is ready for the Settings owner to supply
focus/capture, activation ordering, carried clipping and scroll input. The
owner must apply a resulting selected-index change through its established
preferences path after painting. This work does not introduce browser
focus routing or expose a partial Settings route.

These are Canvas-command and state contracts, not actual-font pixel or
natural browser acceptance. Browser Settings navigation, focus lifetime,
preferences/storage, locale propagation, server authorization, reconnect and
Ready were not invoked by these tests. No claim of a complete homepage or
completed stage 1A/1B is made.
