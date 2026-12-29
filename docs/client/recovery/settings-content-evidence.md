# Settings Content Stack Evidence

This is a bounded semantic differential for the real Game, Graphics and
Controls content stacks. It is not complete Settings browser acceptance.
Progress and remaining work are tracked only in the root `RECOVERY.md`.

## Identity And Method

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Original Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Original JavaScript SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Current differential report SHA-256:
  `76b39b0b641d14ce12c6c18bf8680d865037f1b68910abbf04690e838fbf60a0`.
- Retained report:
  `reports/client/settings-content-stack-differential-2026-12-29-v2.json`.

The original probe appends only its retained Settings-constructor regions and
observation exports. It verifies all 7,572 original function bodies remain
byte-identical. The C++ implementation uses named content-cell, constraint and
measurement types; it does not model original addresses, heap offsets or
instruction execution.

Plain checkbox rows are measured with finite and nonfinite constraint/text
fixtures. The three real content stacks are measured with the original
constructor-derived text dependencies, dropdown/warning dependency values,
input-fact combinations, selected tab and four constraint sets.

## Observed Semantics

`measure_settings_content_stack` returns no content for Credits. Game,
Graphics and Controls append their original ordered dropdown, warning,
checkbox and gap cells. Each append updates the aggregate minimum/preferred/
maximum size and subtracts the measured cell height from the remaining
constraints. Controls preserves the original conditional groups for touch,
observed-touch, touch-device count and stored desktop-controls state. The
auto-save row carries its separate help measurement.

## Verification

```sh
node --test tests/client/settings-content-probe.test.mjs
```

The current run passed in 4.6 seconds:

- 2,052 original/candidate observations
- 0 mismatches
- 7 retained original-constructor transformations
- 7,572 original function bodies unchanged in every transformation

The corresponding strict native core test is
`tests/client/settings-content-core.test.cpp`. The probe driver is
`tests/client/settings-content-probe-driver.cpp`.
The earlier report remains retained as
`reports/client/settings-content-stack-differential-2026-12-28.json`; it has
the same 2,052 zero-difference scope before the extra original scroll and
Credits observation exports were added.

## Exclusions

The dropdown and language-warning dimensions are explicit measured
dependencies; their option construction is not recovered here. This result
does not establish scroll-owner dynamics, wheel/input clipping, clipping
paths, dropdown interaction, focus lifetime, Credits rendering, persistence,
natural browser entry, screenshots or live server behavior. Text widths use
declared per-codepoint fixtures rather than browser font/pixel acceptance.
