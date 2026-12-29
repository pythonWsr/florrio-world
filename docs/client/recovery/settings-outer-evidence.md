# Settings Outer Layout Evidence

This is a bounded layout result, not complete Settings browser acceptance.
Progress and remaining work are tracked only in the root `RECOVERY.md`.

## Identity And Method

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Original Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Original JavaScript SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Navigation used the retained `wasm-decompile` output and
  `agent/client-analysis/index.py`; exact expressions were checked with
  `agent/client-analysis/wat.py`.
- The independent original probe appends retained constructor instruction
  regions and exports observation functions. All 7,572 original function
  bodies remain byte-identical. The report retains region, body and section
  hashes. No original coordinates are used by the C++ implementation.

The probe constructs all four real original tabs. Text width is explicitly
defined as codepoints times font size times 0.5. This is not a browser-font or
pixel comparison.

## Observed Semantics

The layout path is f3801 -> f1040 -> f2142, with f1487 supplying the touch
fill adapter. Construction is in f2188; rendering remains in f3800/f1486.

The header reservation and selected-content floor are captured during owner
construction. Switching input mode does not recompute the reserved header.
For the desktop-constructed half-font fixture the values are `(0, 108.6f)`
and `(470, 0)`, respectively.

The outer measurement:

1. Stacks the captured header above the selected content.
2. Subtracts the reserved header height from both height constraints and
   clamps each result to zero.
3. Subtracts six pixels from every remaining constraint, clamped to zero.
4. In touch layout, adapts content minimum/maximum to those constraints and
   raises preferred dimensions to the constraint minimum.
5. Clamps all six content dimensions upward to the captured floor.
6. Adds six pixels to both content dimensions, then stacks it below the
   reserved header.

The original floating-point operand order and unordered comparison choices
are retained in typed operations. The candidate has no pointer layout,
memory bridge, instruction interpreter or replacement standard library.

## Candidate Boundary

- `client/ui/settings_outer.hpp`
- `client/ui/settings_outer.cpp`

`settings_outer_content_constraints` returns the constraints with which the
selected tab must be measured. `measure_settings_outer` consumes that tab's
measurement plus the captured construction sizes and current input mode.
It returns intermediate named measurements as well as the final size.

The differential independently measures the real original tab at those
inner constraints, then supplies that result to the candidate. It verifies
outer composition only; it does not substitute original tab results in the
browser runtime.

## Verification

```sh
node --test tests/client/settings-outer-probe.test.mjs
node tools/client/recovery/settings-outer-probe.mjs \
  --out /private/tmp/settings-outer-new.json
```

Retained report:
`reports/client/settings-outer-differential-2026-12-28.json`.

The `-O2` differential passed 288 cases with zero mismatches: two construction
modes, four current input-mode fact sets, nine constraint sets and four real
tabs. It compares final size, remaining constraints, adapted content,
floor-clamped content and padded content.

The strict native `-O2` core test, native ASan/UBSan core test, and pinned
Emscripten `-O2` core test executed successfully. Native compilation used
`-Wall -Wextra -Werror -fno-fast-math -ffp-contract=off`.
Emscripten used `6.0.10-git`, with all three executable hashes matching
`client/toolchain-lock.json`, SDK libc++, fixed 256 MiB memory, a 1 MiB stack
and `dlmalloc`. The generated module was executed in Node.

## Exclusions

No complete selected-tab implementation, scrolling, clip-path input,
dropdown interaction, focus lifetime, Settings persistence, natural browser
entry, screenshot acceptance or live server result is established here.
The public browser page must not be replaced with an empty outer wrapper.
