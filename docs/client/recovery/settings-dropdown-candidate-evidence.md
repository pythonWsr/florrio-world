# Typed Settings Dropdown Evidence

Progress is tracked only in the root `RECOVERY.md`. This document bounds
the candidate component and its reproducible evidence.

## Scope

`client/ui/settings_dropdown.*` owns the original ordered Realm, Quality
and Language options using `std::vector`, `MeasuredText` and typed variant
values. Translated titles, Automatic and quality names are supplied by the
caller. The selected index is explicit: the probe's quality index 2 is not
treated as a universal startup default.

Recovered behavior is limited to construction, the three-cell row measure,
expanded-popup keyboard hover and focus-subtree membership. The focus
children are the scroll area and horizontal/vertical scroll controls.
Original pointer selection, callbacks, storage, reconnect and drawing remain
separate work. This component has no original memory layout or numeric
function dispatch.

## Original Differential

- Original build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Original Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Oracle: `tools/client/recovery/settings-dropdown-probe.mjs`.
- Candidate runner:
  `tools/client/recovery/settings-dropdown-candidate-probe.mjs`.
- Driver: `tests/client/settings-dropdown-candidate-driver.cpp`.
- Report: `reports/client/settings-dropdown-candidate-2026-12-29/report.json`.
- Report SHA-256:
  `7ad484e6d43e67c8d6ada549d385f2a6aef74c88bff05c61bef213ca6af7cd1d`.

The retained report compares 13,374 cases with zero mismatches: 9
construction snapshots, 7,560 measures, 45 focus releases and 5,760 keyboard
state cases. It covers three text-width fixtures, all three size modes,
finite/NaN/infinite widths and heights, negative zero, invalid unsigned
indices, both arrow keys together and all focus descendants. Measures
compare every final min/preferred/max component, remaining constraints and
the constraints/size of each label, gap and control cell.

The unchanged original constructor regions preserve all 7,572 function
bodies and non-code/non-export sections. Original popup drawing is used
only as a state oracle. A true popup focus initializes hover from selected,
applies Up then Down, and finally clamps an unsigned out-of-range hover
to zero. It never changes selected in these keyboard-only cases.

## Float Correction

The first run found 14 one-ULP differences. A retained first-mismatch
witness is `reports/client/settings-dropdown-candidate-2026-12-29/initial-failure-witness.json`;
it is explicitly not the full initial in-memory report.

The decompiler flattened nested additions. Exact WAT in original row
measurement adds text width and quantized outline before adding the control
base. Instruction ordinals 361-388 cover all-option sizing; ordinals
452-479 cover selected-option sizing. The candidate reuses
`measure_checkbox_text`, retaining that grouping without another quantizer
or standard-library replacement.

```sh
python3 agent/client-analysis/index.py reference/52618cae/client.wasm fn 1446 361 39
python3 agent/client-analysis/index.py reference/52618cae/client.wasm fn 1446 452 28
node --test tests/client/settings-dropdown-candidate.test.mjs
node tools/client/recovery/settings-dropdown-candidate-probe.mjs --out /tmp/new-dropdown-candidate-report.json
```

## Native And SDK Checks

`tests/client/settings-dropdown-core.test.cpp` passed strict native O2,
ASan/UBSan and the locked Emscripten `6.0.10-git` SDK at
`/opt/homebrew/Cellar/emscripten/6.0.10_1/bin/em++`. The SDK test used the
prepared frozen cache, `-fno-exceptions -fno-rtti`,
`-fno-fast-math -ffp-contract=off`, 1 MiB stack and stack-overflow checking.
The core test also checks copied label ownership and existing text-cache
reuse.

Compile dependencies for either the core test or candidate driver:

```text
client/ui/settings_dropdown.cpp
client/render/text_measurement.cpp
client/ui/checkbox.cpp
client/render/canvas_commands.cpp
client/input/registry.cpp
client/input/rectangle.cpp
```

Use `-std=c++20 -Iclient -DCLIENT_CLEAN_BROWSER_RUNTIME=1` and the strict
floating-point flags above. Shared CMake, browser runtime and semantic
harness integration are not changed by this component.

## Remaining Limits

These are deterministic local contracts, not browser font or pixel
acceptance. No natural Settings frame, closed/popup rendering, pointer
selection, local-storage startup, protocol, server authorization or complete
homepage acceptance is established. Native-only unrelated-focus behavior is
a membership check; original differential focus cases include only none and
the four owned nodes. NaN classifications are compared, not NaN payloads.
