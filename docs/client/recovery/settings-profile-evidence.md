# Settings Profile And Metadata

This slice restores the fifteen checkbox values owned by the original Settings
screen, their constructor order and tab ownership. It does not accept the full
Settings screen, dropdowns, saved-loadout data, storage, or natural account
workflow as complete.

## Original Identity

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Artifact: `reference/52618cae/client.wasm`.
- SHA-256: `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Decompiled text: `/private/tmp/florr-client-52618cae.dcmp`.
- Decompiled text SHA-256:
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- Snapshot decoder: `f1281` (`f_hwa`), starting at decompiled line 217985.
- Settings command writer: `f2421` (`f_doc`), starting at line 426823.
- Checkbox row: `f2224` (`f_ogc`), starting at line 356855.
- Settings construction in `f3969`: Game near line 581390, Graphics near
  582380, Controls near 583130, Credits near 584820, and four tab descriptors
  near 586294-586401.

These are local WABT/static observations plus an export-only original-Wasm
probe. They are not REA Evidence records.

## Snapshot Boundary

The settings snapshot has **25 ordered length-prefixed fields**, not sparse
tags. Fields 2 and 4 hold nested data. The recovered candidate consumes those
two fields at their bounded wire extent and does not reconstruct their objects.
Unowned boolean fields are consumed but not retained.

The original decoded object occupies 967 bytes. That is not a wire payload
length and is not modeled as a candidate byte array. Original object offsets
appear only in the isolated probe.

The boolean reader retains the first payload byte's low bit, consumes the
complete declared field extent, and preserves the original reader boundary on
truncation and alignment cases.

| Wire Field | Named Value | Default |
|---:|---|---|
| 3 | `equip_drops` | true |
| 6 | `auto_join_squads` | true |
| 7 | `show_damage_numbers` | true |
| 8 | `receive_squad_invites` | true |
| 11 | `hide_other_petals` | false |
| 12 | `fixed_joystick` | false |
| 13 | `screen_shake` | true |
| 16 | `invert_attack` | false |
| 17 | `invert_defend` | false |
| 18 | `auto_save_loadout` | true |
| 19 | `live_icons` | false |
| 20 | `auto_search_petals` | true |
| 21 | `movement_helper` | true |
| 22 | `keyboard_movement` | false |
| 23 | `touch_controls` | false |

The original checkbox constructor's integer selectors refer to these profile
booleans. They are **not indirect-call table slots**.

## Typed Runtime

`net::read_settings_profile(PacketReader&)` returns `SettingsProfile`.
`ui::install(SettingsModel&, const SettingsProfile&)` installs all fifteen clean
toggles, clears the aggregate dirty flag and marks initialization complete. It
preserves page, animation alpha, tab selection, readiness, sequence and pending
commands. Call it only for an actually received settings payload.

`settings_checkboxes()` supplies the original constructor order and translation
keys, grouped as follows:

- Game: AutoJoinSquads, ReceiveSquadInvites, HideOtherPetals, EquipDrops.
- Graphics: ShowDamageNumbers, ScreenShake, LiveIcons.
- Controls: TouchControls, KeyboardMovement, MovementHelper, AutoSearchPetals,
  FixedJoystick, InvertAttack, InvertDefend, AutoSaveLoadout.
- Credits: no checkbox among these fifteen.

Command 43 retains the existing queue and emits modified fields in ascending
wire-field order. Each field uses the recovered delta tag, one-byte length,
boolean byte, and the final terminator. The command storage is 64 bytes so a
single batch of all fifteen toggles fits. No original object layout or host
memory interface is used by this candidate path.

## Generic Panel Placement

Static `f2186` (`f_cfc`), decompiled lines 351333-351503, supplies the panel
placement below. This is evidence for subsequent panel recovery, not a new
rendering implementation.

- Its own animation alpha is double precision, with the recovered
  `expm1(-0.0214 * float_delta)` transition and nextafter fallback.
- It is skipped below alpha `0.00001`. Interaction is blocked when closed or
  alpha is below `0.9`.
- Desktop sidebar measurement uses available width `uiWidth` and height
  `uiHeight - 65`.
- With clamped alpha `a` and measured width `w`, desktop translation is
  `x = (-50 - w) * (1 - a) + 10 * a`, `y = 65`.
- The separate full/mobile branch uses `x = 0` and
  `y = -uiHeight * (1 - a)`.

`f2188` constructs the shared widget tree. That tree, dropdown measurements,
Controls visibility rules, Credits content, clipping and focus ownership must
be recovered before accepting full panel geometry. Existing legacy fixed
coordinates in `settings_input.cpp` are not an authoritative native panel
layout.

## Verification

```sh
node --test tests/client/settings-profile-probe.test.mjs
c++ -std=c++20 -Wall -Wextra -Wno-unknown-attributes -Iclient \
  tests/client/settings-core.test.cpp client/ui/settings.cpp \
  client/input/settings_input.cpp client/input/rectangle.cpp \
  client/net/packet_writer.cpp -o /private/tmp/florr-settings-core-expanded
/private/tmp/florr-settings-core-expanded
```

Both passed. The profile probe compiles/runs the native core test, calls
unchanged original `f1281`, and compares all fifteen values plus reader cursor
and bit position. It covers defaults, complete and partial snapshots, low-bit
semantics, multibyte lengths, opaque nested payloads, trailing bytes, nonzero
cursor, packed alignment and oversized/truncated lengths. It asserts unchanged
original code/data and zero host calls.

The candidate `failed()` diagnostic is deliberately not compared: the original
reader has no equivalent flag. Saved-loadout semantics, browser rendering,
profile persistence and live-server acceptance remain outside this test.
