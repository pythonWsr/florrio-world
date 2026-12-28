# Runtime String Constants

## Sources

Static inspection only. No original Wasm was instantiated or executed, and no
candidate/original comparison was performed.

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- `reference/52618cae/client.wasm` SHA256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Archived decoded WAT:
  `reference/52618cae/evidence/protocol/new.wat.gz`, uncompressed SHA256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
- REA `inspect_wasm_artifact` Evidence:
  `ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`,
  WABT 1.0.42, no glue/candidate paths, no execution or network fetch.

The following values are NUL-terminated strings in active data segments, not
registry roots. Function bodies are single `i32.const` returns. Element slots
and vtable entries establish their indirect use; there are no direct callers.
Addresses are source navigation evidence only, never candidate runtime values.

| Getter | Data Address | String | Element Slot | Vtable Address |
| --- | ---: | --- | ---: | ---: |
| f3371 | 416743 | `SkTrimPE` | 17707 | 4560072 |
| f7138 | 370556 | `init` | 17651 | 4559156 |
| f7142 | 370151 | `start` | 17641 | 4559076 |
| f7144 | 423051 | `ach0` | 17634 | 4558992 |
| f7146 | 422556 | `ach1` | 17627 | 4558908 |
| f7148 | 421621 | `ach2` | 17620 | 4558824 |
| f7150 | 421198 | `ach3` | 17614 | 4558740 |
| f7152 | 419964 | `ach5` | 17609 | 4558656 |
| f7154 | 419271 | `ach6` | 17605 | 4558572 |
| f7156 | 418936 | `ach7` | 17602 | 4558488 |
| f7167 | 394306 | `complete` | 17595 | 4558408 |
| f7177 | 418716 | `ach8` | 17571 | 4558160 |

Each tutorial getter is the third function in its vtable. `SkTrimPE` is the
fifth function in its separate vtable.

## Tutorial Persistence Consumer

Observed static chain:

1. f451 creates the `init` stage, reads key `florrio_tutorial` (data address
   385933) through f610, then performs exact length-and-byte comparisons.
2. `start` selects its stage; `ach0`, `ach1`, `ach2`, `ach3`, `ach5`, `ach6`,
   `ach7`, and `ach8` select f643-backed objects with the matching numeric
   achievement argument. There is no `ach4` resume case in this function.
3. `complete` keeps the initial stage object and clears the tutorial-active
   flag. Missing and unrecognized strings retain the initial stage and active
   flag. The missing-key path also enables the completed-achievement chain;
   an existing unrecognized key does not. Other f451 side effects are outside
   the recovered persistence slice.
4. f3969 replaces the active stage, calls its third vtable method, and passes
   the returned string to f706 with `florrio_tutorial`. Its completion path
   writes `complete` explicitly. f7166 also clears the active flag and calls
   f706 with the same key and completion marker.
5. f1596 calls the third vtable method and compares the result with `complete`
   to select a display branch. This confirms string semantics, but does not
   recover that renderer.

`tutorial_progress` restores the persisted-name selection and these flags.
Its enum values are candidate-owned identities, not original pointer values,
vtable offsets, or achievement indices. An inactive progress serializes as
`complete`; other valid progress states serialize as their exact stage names.
No stage object layout or renderer is recreated.

## Bounded Achievement Transitions

The achievement-stage vtables share update method f7172 and have the following
next-stage constructors as their nineteenth method:

| Current Stage | Constructor | Next Stage |
| --- | --- | --- |
| `ach0` | f7143 | `ach1` |
| `ach1` | f7145 | `ach2` |
| `ach2` | f7147 | `ach3` |
| `ach3` | f7149 | `ach5` |
| `ach5` | f7151 | `ach6` |
| `ach6` | f7153 | `ach7` |
| `ach7` | f7155 | `ach8` |
| `ach8` | f7169 | `complete` |

f7172 advances when the completed-achievement-chain flag is set, cached account
data is ready, and the current achievement byte is at least 100. Otherwise it
clears that flag and advances only when the stage's activation latch is set.
f7176 sets the latch when f1596 returns activation. New stage constructors reset
the latch; f7153 additionally enables the completed-achievement chain upon
entering `ach7`. This is why a direct `ach7` restore and a transition into `ach7`
have different flag initialization.

The source-ready flag is at 5662544, current achievement bytes are indexed from
5662400, the chain flag is at 5716229, and the activation latch is the source
achievement object's field 1300. These locations are static navigation evidence,
not candidate memory layout. f394's initializer reads `cached_account_data`;
the achievement constructor f643 uses `UI/Achievements/Name` and
`UI/Achievements/ExtraDescription`. These strings corroborate the account and
achievement interpretation.

For the active `complete` stage, f7164 deactivates and persists `complete` when
the chain flag is set. f7166 does the same following f1596 activation. The
candidate's `finish_tutorial` exposes only that post-activation action and the
chain condition; it does not implement input dispatch or f1596.

`advance_tutorial_achievement` consumes only semantic account readiness,
the current achievement's completion byte, and the stage activation latch.
It does not guess the `init`/`start` world prerequisites, f7170/f7171 visibility
predicates, rendering, or account-data decoding. Those remain separate work.

## Skia Name And Limits

f901 and f3373 allocate an object with vtable 4560072 and two clamped float
endpoints. This supports the `SkTrimPE` path-effect class-name interpretation.
Only its immutable name is recovered here; trimming, flattening, and virtual
dispatch are not implemented by this change.

The former catalog/petal/mob/rarity/color/map/drop/effect/world/social/settings/
feedback registry labels had no supporting static evidence and were removed.
The 12 compatibility getter names now return `std::string_view` directly.
No exported pointer ABI consumed these candidate getters, so no fabricated
integer handle or frozen-address adapter is retained.
