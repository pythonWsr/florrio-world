# Settings Dropdown Evidence

This is a bounded original-body probe for the Settings Realm, Quality and
Language dropdown controls. It does not claim complete Settings browser
acceptance.

## Identity And Method

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Original Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Original JavaScript SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Probe: `tools/client/recovery/settings-dropdown-probe.mjs`.
- Test: `tests/client/settings-dropdown-probe.test.mjs`.
- Report:
  `reports/client/settings-dropdown-differential-2026-12-29/report.json`.
- Report SHA-256:
  `8a732b356540fcb7ca2aec127a5410eefa61cf352e3802671ef7f9dccda7cfb6`.
- Expanded pointer/edge report:
  `reports/client/settings-dropdown-pointer-2026-12-29/report.json`.
- Pointer/edge report SHA-256:
  `beeb52ff4d6f8460ec55e6e216087d53a718fec676320d8b88dfe36ec54824bb`.

The probe appends the original Settings constructor body with five exact
instruction regions, including the previously omitted
`0x3bc1de..0x3bcbc0` style/Quality/Language block. It checks all 7,572
original function-body hashes and every non-code/non-export section. The
constructor is executed with explicit context and text-metric imports; no
Ready action or gameplay entry is invoked.

## Observed Construction

The original constructor creates three native dropdown wrappers. Their
verified defaults are:

| Control | Options in order | Selected |
| --- | --- | --- |
| Realm | `Automatic` (`""`), `Juliett (US)` (`vultr-miami`), `Romeo (EU)` (`vultr-frankfurt`), `Sierra (ASIA)` (`vultr-tokyo`) | 0 |
| Quality | `Low` (0), `Medium` (1), `High` (2) | 2 |
| Language | `Automatic` (`""`), `English (US)` (`en_US`), `中文（简体）` (`zh_CN`), `中文 (繁體)` (`zh_TW`), `Tiếng Việt` (`vi_VN`), `Português (Brasil)` (`pt_BR`), `日本語` (`ja_JP`), `Русский` (`ru_RU`) | 0 |

All three controls have a 20px height, 16px font and `0.12` outline ratio in
this fixture. The row stores the wrapper identity, not the internal control.

## Typed Measurement Contract

The unchanged row-measure function combines three cells: label, a 5px gap and
the dropdown. Label height is `1.4 * fontSize`; dropdown text uses `0.65 *
height`. With the supplied width metric, the fill-width Realm case measured
`[51, 22.4, 51, 22.4, 51, 22.4]` and left remaining constraints
`[0, 0, 349, 600]`. Other fit-to-options, selected-option and finite-limit
cases are retained in the report produced by the probe.

Focus-release calls for each wrapper and each of its three internal focus
descendants leave the global focus owner clear in the fixture. This confirms
the release boundary. Expanded-popup keyboard navigation initializes hover to
the selected option, decrements with Up and increments with Down, wrapping at
the option count. It does not change selected until the separate pointer/click
selection path runs.

## Keyboard And Pointer Edges

The expanded report retains 45 additional keyboard/focus cases and 36 pointer
cases. The keyboard block performs Up first, Down second, then clamps hover to
zero when the option count is less than or equal to hover using an unsigned
comparison. This preserves wraparound for `0xffffffff`; selected remains
untouched. All four recognized focus identities initialize hover and render;
no focus skips that work.

The pointer fixture explicitly supplies the scroll subsystem's activated-mouse
ownership with a matching frame generation, clears the carried input clip, and
sets the original mouse-held state. With the declared identity transform and
20px control height, pointer `(10,45)` selects the second option and clears
focus; pointer `(10,10)` is outside the popup. Without activated ownership the
same held pointer does not select. This is a subsystem observation, not a
natural browser click acceptance test.

The historical `release` probe parameter is retained for compatibility, but it
aliases the original mouse-held byte rather than a release edge. The new
`pointerHeld` parameter names that behavior directly. The popup body does not
invoke the persistence imports; the enclosing Settings frame observes the
changed selection separately. Those reactions are documented in
`settings-storage-evidence.md`.

## Limits

This evidence does not establish natural browser input, screenshots or server
behavior. The separate storage evidence establishes bounded startup and
changed-value reactions, not full live reconnect acceptance.
Text width is a declared host metric rather than browser font acceptance.
Original coordinates and function identities stay in this analysis/probe only;
the candidate implementation must expose named dropdown state and typed
measurement/render contracts.

## Verification

```sh
node --test tests/client/settings-dropdown-probe.test.mjs
node tools/client/recovery/settings-dropdown-probe.mjs --out /tmp/new-dropdown-report.json
```

The local regression passed 108 row measurements, 15 focus-release cases,
18 primary keyboard cases, 45 keyboard/focus edges and 36 pointer cases. The
adjacent Settings content and outer composition differential tests also pass.
