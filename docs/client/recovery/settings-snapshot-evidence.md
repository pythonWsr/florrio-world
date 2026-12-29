# Complete Settings Snapshot

Accepted scope: the complete ordered settings snapshot, its full command-90
writer, and initialized-state comparison/reconciliation. This extends the
fifteen-checkbox projection in `settings-profile-evidence.md`; it does not accept
widget rendering, browser storage, or natural authenticated browser behavior.

## Identity

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Input: `reference/52618cae/client.wasm`.
- Wasm SHA-256: `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Local WABT `wasm-decompile --version`: `1.0.41`.
- Decompiled C-like text: `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- Exact WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
- Reproducible function indexing:
  `python3 agent/client-analysis/index.py reference/52618cae/client.wasm fn 1281`.

The local tool version is an observation, not an identification of the original
compiler or a claim that decompiled text is original source.

## Ordered Fields

Every field is a length-prefixed byte range, with no sparse tag between fields.
The decoder always attempts the first field. Later fields are decoded only while
outer bytes remain. Omitted fields retain constructor defaults; a present empty
field is decoded and can therefore differ from omission.

| Field | Recovered Domain Value | Default |
| --- | --- | --- |
| 1 | `auto_activate_bonus` | true; absent input becomes false on mandatory read |
| 2 | `loadouts`: twenty saved loadouts | empty descriptors, zoom 1 |
| 3 | `equip_drops` | true |
| 4 | optional `tracked_achievement` | absent |
| 5 | `track_achievements_automatically` | true |
| 6 | `auto_join_squads` | true |
| 7 | `show_damage_numbers` | true |
| 8 | `receive_squad_invites` | true |
| 9 | `inventory_stack` | false |
| 10 | `anonymize_scoreboard_names` | false |
| 11 | `hide_other_petals` | false |
| 12 | `fixed_joystick` | false |
| 13 | `screen_shake` | true |
| 14 | `local_chat` | true |
| 15 | `whispers` | true |
| 16 | `invert_attack` | false |
| 17 | `invert_defend` | false |
| 18 | `auto_save_loadout` | true |
| 19 | `live_icons` | false |
| 20 | `auto_search_petals` | true |
| 21 | `movement_helper` | true |
| 22 | `keyboard_movement` | false |
| 23 | `touch_controls` | false |
| 24 | `squad_chat` | true |
| 25 | `guild_chat` | true |

All twenty loadouts are decoded in sequence. Each contains exactly twenty petal
descriptors followed by little-endian f32 zoom. Existing `PacketReader` descriptor
semantics normalize invalid type/rarity pairs. A present empty loadout field
produces zoom zero, unlike an omitted loadout field.

The optional achievement reads one presence bit, then an aligned varuint32 only
when present. Zero is a present value. This is not a selected-loadout index:
downstream achievement progress has 142 entries, and the related automatic flag
uses the translation `UI/Achievements/TrackAutomatically`.

## Static Evidence

The following function numbers, addresses and offsets are analysis coordinates
only. They do not occur in the restored runtime.

- `f1281` (`f_hwa`), decompile lines 217985-218943: full ordered constructor and
  decoder. `f2536` reads the bounded optional achievement, and `f2537` reads each
  set of twenty descriptors through `f479`.
- `f1562` writes twenty descriptors through `f493`; nonzero type determines
  whether rarity is written. Empty descriptors do not write inactive rarity.
- `f2418` (`f_aoc`), lines 423037-424285: command-90 reader, complete comparison,
  current-value conflict reply, and first installation.
- `f2415` serializes the current optional achievement.
- `f2421` writes sparse dirty command 43. It is distinct from this ordered
  complete command-90 writer.
- `f1281` WAT instructions 1233-1236 use `abs(zoom) < 0x1p-126`, while decompiled
  C-like output misleadingly prints a zero threshold. The existing
  `read_finite_float32` matches the WAT: exponent zero or 255 becomes positive
  zero, all other f32 values, including negative normal values, survive.

Meaning evidence for the newly named flags:

- Decompile line 613820 uses settings selector 924 and packed translation
  146029252206, which selects `UI/Achievements/TrackAutomatically`.
- Line 591390 uses selector 932 and translation 77309798009:
  `UI/Inventory/Stack`.
- Lines 576151, 576231, 576311 and 576391 select the Local, Squad, Guild and
  Whisper chat-channel translations respectively.
- `f2242`, lines 375718-375833, reads the boolean at original global 6245050.
  For a non-local scoreboard entry that does not match its four relationship
  filters, enabling it replaces names for IDs at least 32768 with the
  translation `UI/Scoreboard/HiddenName`, passing `id & 32767`.
  The English translation is `Player #{0}`. Lower IDs, local entries and
  matching relationship filters keep their stored names. The individual
  relationship filters are not yet named. No corresponding visible Settings
  checkbox label is claimed.

## State And Writer

On first receipt, the complete decoded value becomes current and settings become
initialized. This does not make account data or profile readiness true.

Once initialized, all descriptors, zooms, optional presence/value and booleans are
compared. Equal input causes no replacement and no reply. A conflict keeps
current values and queues the complete current snapshot as opcode 90, varuint
payload length, then ordered fields. Signed zeros compare equal but retain
current bits. A NaN stored by a test-only edit compares unequal; the writer
preserves its f32 payload rather than applying decoder normalization.

The writer uses bounded protocol storage and existing `PacketWriter`, not an
original-memory structure. Maximum payload is 1335 bytes for the complete uint8
descriptor domain and a maximum optional varuint32; its command envelope is at
most 1338 bytes.

## Differential Verification

```sh
node --test tests/client/settings-snapshot-probe.test.mjs
node --test tests/client/settings-profile-probe.test.mjs
```

Both passed on 2026-12-28. The focused test compiles only the typed settings
module and existing packet reader/writer with C++20, `-Wall -Wextra -Werror`.

The original-Wasm driver appends exports for `f1281` and `f2418` only. Every
non-export section, including original code and data, is verified unchanged.
Only the observed original `a.Ka` memcpy import is implemented; all other imports
throw. Object/queue memory access exists exclusively in this offline observer.
Replies come from the original dispatcher's actual queued command bytes, not
from a second JavaScript reimplementation of the writer.

- 1078 parse cases compare all 23 flags, 400 descriptors, twenty exact zoom bit
  patterns, optional presence/value, outer cursor/bit cursor, and the actual
  original conflict writer output.
- 855 reconciliation cases cover first installation, equality, every boolean,
  every descriptor type and rarity position, every zoom position, achievement
  presence/value, signed zero, NaN/infinity writer bits, inactive rarity and the
  maximum uint8 writer domain.
- Resolution counts: 2 installed, 3 unchanged, 850 reply-current.
- Original account-data and profile-ready flags remain zero throughout.
- Original allowed import observations: 6366 memcpy calls; no undeclared import.
- Existing fifteen-checkbox differential regression remains passing.

Driver SHA-256:
`f610c67033d91daf3f4e8f2412362c5f76e59f56b8b4090025a35934af04fb3e`.
Parsed observation-array SHA-256:
`026f145862033b534b6af6acb0fe2ad8a3cc108844095440c88ea6d1c2a0d453`.
Reconciliation observation-array SHA-256:
`1134da53149db00d33e872a36711b0b02530d8837a2c9fa8446a157c10edb7ac`.

Remaining boundaries: browser integration, persistent storage, native server
command framing, complete Settings widget composition and the natural account
workflow require separate acceptance. This module does not interpret or rename
the unresolved scoreboard relationship filters.
