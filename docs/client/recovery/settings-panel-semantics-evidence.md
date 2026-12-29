# Settings Panel Semantics

This is a bounded expression/component recovery. It is not a complete
Settings widget tree, natural Settings entry, screenshot comparison, or
browser persistence acceptance.

## Identity And Method

- Original build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JS SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Retained WABT 1.0.41 decompile:
  `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- Exact instructions were checked with the supplied `index.py` and
  `flow.py`; `flow.py` produced `agent/client-analysis/out/f2186/`.

The differential appends isolated original-expression slices plus bounded
observation setup. All 7,572 original function bodies remain byte-identical,
and every section except function/export/code sections is hash-checked.
The report names every copied range and its digest. The expressions are
executed outside natural startup, with explicit native state.

## Typed Component

`client/ui/settings_panel.{hpp,cpp}` contains named types and high-level
operations, without original heap layout or addresses:

- `SettingsPanelMotion` retains the shared wrapper's independent **double**
  alpha. The existing `SettingsModel::alpha` is the separate float main-page
  opacity; these must not be collapsed.
- `advance_settings_panel` uses the exact
  `-0x1.5ea0304af4705p-6` rate, promoted float delta, ordered clamp,
  `nextafter` no-progress correction, and double storage.
- Visibility and interaction use negated ordered comparisons. NaN is not
  rewritten into an ordinary `>=` test.
- `SettingsInputFacts` separates cached mobile detection, observed touch use,
  and registered touch-device count. Synthetic mouse registration is not
  reinterpreted as physical touchscreen capability.
- `reconcile_settings_input_mode` changes the stored desktop-control branch
  only after profile initialization. Before then its previous value survives.
- Desktop placement measures against `(uiWidth, uiHeight - 65)` and uses
  `(-50 - measuredWidth) * (1-alpha) + 10*alpha`, with `y=65`.
- Touch/mobile placement uses the full UI extent and
  `y=-uiHeight*(1-alpha)`.
- Game/Graphics/Controls share 400-pixel content width, available heights
  inset by 20 with Wasm-compatible nonnegative maxima, and a 420-pixel outer
  width. Credits is explicitly excluded.

`settings_content` retains the evidenced construction order, label keys,
font sizes and field/dropdown identity for Game, Graphics and Controls.
It is an inventory, **not a layout recipe**. Credits deliberately returns
an empty span until its separate multiline/link tree is implemented.

## Original Coordinates

Analysis-only coordinates:

| Behavior | Original Location |
| --- | --- |
| Wrapper double-alpha update | `f2186`, `0x1e9775..0x1e97f2` |
| Mobile placement | `f2186`, `0x1e98d2..0x1e99c2` |
| Desktop placement | `f2186`, `0x1e9aad..0x1e9bae` |
| Stored input-mode update | `f1925`, `0x1a10b3..0x1a1150` |
| KeyboardMovement visibility | Complete unchanged `f2026` |
| Content constraints | `f3693`, `0x3550ab..0x3550ff` |
| Outer content size | Complete unchanged `f3693`, supplied measured cache |

The content inventory and the other visibility branches retain the static
anchors in [Settings Widget Tree](settings-widget-tree-evidence.md).
The probe independently executes the mode update and KeyboardMovement
function; the TouchControls and FixedJoystick predicates also retain static
branch evidence rather than claiming full-page execution.

## Verification

```sh
node --test tests/client/settings-panel-probe.test.mjs
node tools/client/recovery/settings-panel-probe.mjs \
  --out reports/client/settings-panel-semantics-20261229/report.json
c++ -std=c++20 -O2 -fno-fast-math -ffp-contract=off \
  -Wall -Wextra -Werror -Iclient \
  tests/client/settings-panel-core.test.cpp client/ui/settings_panel.cpp \
  client/ui/settings.cpp client/net/packet_writer.cpp \
  -o /private/tmp/florr-settings-panel-core
/private/tmp/florr-settings-panel-core
```

The differential passes 518 cases: 240 alpha steps, 128 input-mode/visibility
cases, 110 placement cases, and 40 content-constraint/size cases. Finite
numbers, infinities and signed zeros compare exact stored bits; NaNs compare
classification. Native strict O2 and ASan/UBSan core tests pass.

The first local probe run had a four-byte mistake in its supplied child-cache
fixture. That harness bug produced mismatched content heights; the candidate
operation was unchanged when the fixture was corrected. It is not evidence
of an original-client discrepancy.

## Integration And Acceptance Gaps

The root owner must explicitly compile `client/ui/settings_panel.cpp` before
using this component. No browser owner, runner, CMake file, production route,
or progress ledger was edited in this bounded change.

Still required: shared wrapper tab-strip/close layout, selected-content
constraints, scrolling and input clips, popup lifecycle, local language/
realm/quality storage, realm reconnect effects, full Credits tree, and
cross-viewport natural-input screenshots. There is no browser screenshot for
this expression-only component, and no Settings browser acceptance is claimed.
