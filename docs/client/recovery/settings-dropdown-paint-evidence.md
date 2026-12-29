# Settings Dropdown Paint Evidence

Progress is tracked only in the root `RECOVERY.md`. This document records
the bounded closed-control and row-paint contracts.

## Scope

`SettingsDropdownOwner::render_closed` retains the original background,
stroke, selected-text clipping and flipped focus arrow. `render_row`
retains label/gap/control alignment, coarse cell culling, constrained
control clipping and the typed popup anchor. Input routing supplies the
owned-focus fact; this work does not implement focus acquisition.

Measured option and title text reuse the common checkbox text painter and
`TextMeasurer`. The new measured-text overload preserves save, width
measurement, transform synchronization and font command order. Existing
checkbox output is unchanged.

## Differential

- Original build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Oracle: `tools/client/recovery/settings-dropdown-probe.mjs`.
- Candidate: `tools/client/recovery/settings-dropdown-paint-candidate-probe.mjs`.
- Driver: `tests/client/settings-dropdown-paint-driver.cpp`.
- Report:
  `reports/client/settings-dropdown-paint-candidate-2026-12-29/verified-report.json`.
- Report SHA-256:
  `547da844a13ec77899efff1e3c31067db87b63c44c3f6a732991cfbab1e05677`.

All 15,498 cases pass: 6,750 closed controls and 8,748 complete rows.
Complete Canvas byte streams are compared without filtering measurement
commands. Row popup-anchor coordinates and scales compare float bits.
Fixtures cover three text metrics, all three dropdowns, invalid selected
indices, negative/zero dimensions, signed zero, skew and mirrored parent
transforms, focus descendants, fill/fit/selected size modes, all three row
alignments and clipped/cull-only rows. Text caches persist across cases.
Original function bodies and non-code/non-export sections are unchanged.

The first closed-control run retained 225 failures in
`initial-report.json`, SHA-256
`0a47829bcf8c075c693a76e5daf9a73495aabbfe38e2d1ae4291498f4565bfd3`.
Zero-size controls without a background exposed signed-zero transform
differences. Synchronization now compares all six float bit patterns,
including a previously synchronized zero matrix.

The decompiler's apparently maximum-constrained row extent is actually a
minimum selection in the original WAT. The candidate retains that branch
and preserves the affine zero multiplications and arithmetic order.

```sh
node --test tests/client/settings-dropdown-paint-candidate.test.mjs \
  tests/client/settings-dropdown-candidate.test.mjs \
  tests/client/settings-dropdown-probe.test.mjs
node tools/client/recovery/settings-dropdown-paint-candidate-probe.mjs \
  --out /tmp/new-dropdown-paint-report.json
```

## Native And SDK

`tests/client/settings-dropdown-core.test.cpp` now executes actual closed
and row drawing, verifies parent-state restoration, focus arrow changes,
anchor values, total culling and invalid-index zero-height behavior. It
passes ASan/UBSan and the locked Emscripten `6.0.10-git` compiler with the
frozen cache, strict float flags, no exceptions/RTTI, 1 MiB stack and
stack-overflow checking. The driver keeps its 1 MiB command buffer in
static storage.

The existing strict native checkbox core regression also passes with
`text_measurement.cpp` linked. The shared text painter is not a copied
standard-library or separate rendering implementation.

## Limits

These are local Canvas-command and state contracts, not browser font or
pixel acceptance. Native font-bound callback timing is not independently
differential-tested; these cases use the established fallback bounds.
Popup drawing and selection, focus/capture lifetime, natural Settings
navigation, storage callbacks, reconnect and server authorization are
separate acceptance items. No partial Settings page is exposed.
