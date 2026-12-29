# Home Title Readiness Evidence

This records the original title-stage selector, the network-owned view flags
that distinguish Loading from Ready, and the selected title widgets. It is
not proof of a complete restored homepage or permission to enter gameplay.

## Source Identity

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JS: `reference/52618cae/client.js`, SHA-256
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Navigation artifact: `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.

The source artifact already has REA identity record
`ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.
The findings below are ordinary local static observations using the existing
WABT/index artifacts, not new REA Evidence or observed browser execution.
All addresses and original function numbers in this document are analysis
locators only; candidate runtime code must use owned domain state.

## Ordered Title Stages

`f665` / `f_py`, C-style lines 144226-144291, returns the following stage
numbers. The order is significant:

1. Lazily initialize the stored identity selection once.
2. If no stored OAuth2 data, no pending OAuth2 result, no Passkey login mode
   `1`, and no guest-selection flag are present, return `-1`.
3. Otherwise begin with `1`. Require the selected owner's view collection
   and its first view entry before proceeding.
4. Begin with `2`. Require the fresh-profile flag and installed account data.
   The original also lazily initializes its account-data owner while checking.
5. If the profile **nickname** is empty and either of the two subsequent
   profile flags is set or displayed level is at least `11`,
   return `3`. While a name submission is pending and elapsed time is less
   than `2000` milliseconds, return `4` instead.
6. Otherwise, if the browser exposes `PublicKeyCredential`, the remembered
   prompt-skip flag is false, fresh profile/account data exist, displayed
   level is at least `50`, and the profile's fourth packed flag is false,
   return `6`.
7. Otherwise, return `0` when the first view's flags have mask `4`, or `5`
   when they do not.

| Stage | Confirmed Native UI |
| --- | --- |
| `-1` | Login choices |
| `0` | Ready widget |
| `1` | `UI/Title/Connecting`, 48 logical pixels |
| `2` | `UI/Title/LoggingIn`, 48 logical pixels |
| `3` | Nickname-entry widget |
| `4` | Pending nickname submission; no separate row in the examined stack |
| `5` | `UI/Title/Loading`, 48 logical pixels |
| `6` | `UI/Login/PasskeyRequired/Title` widget |

The empty-name check is **not** `HomeProfileHeader.public_handle`.
The checked native string begins at `5650760`: its heap-string length is at
`5650764`, and short-string length at `5650771`. This is the third profile
string, already recovered as `HomeProfileHeader.nickname`. The public account
handle is the first profile string at `5650736`. See
`home-profile-evidence.md`, header order and native nickname consumer.

Displayed level is the existing experience projection: `f2545` passes the
second signed header value to `f2544` (C-style 451933). `f2544`, C-style
451317-451429, updates total experience, displayed level (initially 1,
maximum 200), and remainder.

The four packed profile flags are read after the 1190 inventory counters and
142 progress bytes by `f2545`:

| Wire Order | Existing Typed Field | Native Locator | Write Line |
| --- | --- | --- | --- |
| First | `packed_flags[0]` | `5662360` | 452179 |
| Second | `packed_flags[1]` | `5662361` | 452194 |
| Third | `packed_flags[2]` | `5662362` | 452213 |
| Fourth | `packed_flags[3]` | `5662363` | 452222 |

The second and third flags bypass the level-11 threshold for requiring a
nickname. The fourth suppresses the level-50 Passkey prompt. These consumer
roles are proven; broader entitlement/provider names are not established
here. A high-level stage API can take the derived domain facts
`nickname_required` and `passkey_prompt_required`; it must not expose anonymous
flag slots or make unsupported claims about identity providers.

The browser capability is exact JS ASM_CONST `4616670`:

```javascript
() => "undefined" !== typeof window.PublicKeyCredential
```

This is API presence, not proof that a credential has already been saved.

## View State And Ready

`f729` / `f_bba`, C-style 150642-150803, creates the view component, initializes
its flags to zero, and appends it to the owner's view collection. This is
the first view used by `f665`; it is not the account profile.

The world-state reader `f1568` installs the raw view-flags byte:

- Full view state: C-style 257120 onward, flags write at 257522.
- Sparse field `52`: C-style 265328-265345, branch `B_xgb`, calling `f729`.
- The sparse switch at 263004 uses accumulated field minus two; the branch
  index is 50, corresponding to wire field 52.
- `reference/52618cae/evidence/entity/f1568.wat` has the full write at line
  9791 and the sparse component/write at lines 35710-35755.

Both read paths substitute zero when the byte is absent. Existing protocol
names independently corroborate the field: `view_flags = 52`, alongside
`view_follow = 44` and `view_zoom = 51`.

The selector's readiness condition is **mask `4`**, not "some snapshot was
received." A recovered implementation must obtain the actual first view's
state. Profile presence, profile freshness, scene visibility, socket open, and
Ready are distinct facts.

The Ready button's checked state is a separate flag, **mask `2`**:

- `f3674`, C-style 531940-532090, especially 532005-532023, reads this checked
  value and calls `f1501` with its inverse on activation.
- `f1501` / `f_teb`, C-style 244682-244785, uses a recent optimistic value
  during its 1000-millisecond pending window; otherwise it reads view mask 2.
- If desired and effective current values match, it returns without queuing.
- With an owner, it queues reliable command `93` with one boolean byte and
  retains the requested value until `now + 1000`.

These observations establish Ready-toggle behavior, not successful gameplay
entry. Clicking Ready remains outside the present homepage acceptance scope.

## Nickname Submission

The stage-3 widget is constructed in `f2238` at C-style 366552-367289 and uses:

- `UI/Title/Name/Title`.
- `UI/Title/Name/Button`.
- `UI/Title/Name/Rules1` through `UI/Title/Name/Rules4`.

Its original name renderer is `f3664` / `f_yje` (vtable render slot 2820).
At C-style 530965-530967 it rejects a duplicate submission while the pending
latch is set and elapsed time is below 2000 milliseconds, then saves the
submission time and sets the latch. At 531025 onward it queues reliable
command `2` and the owned submitted string.

The server-command dispatcher `f2418`, command `39`, branch `B_eb`, reads
localized/string feedback at 414252 onward. Its fresh-effects path clears
the pending-name latch at 414370 and stores feedback time/string state.
The profile command alone is not the proven feedback-clear operation.

This pass has not recovered every nickname validation detail. The original
widget must not be reduced to an unvalidated bare input or invent a spinner
for stage 4.

## Widget Rows And Animation

`f2234`, C-style 362061-362440, stacks these rows in order:
title, login choices, Connecting, LoggingIn, Loading, nickname entry,
Passkey-required prompt, Ready, then 60 logical pixels of bottom padding.
The corresponding stage targets are selected in `f2238` at 368540-369034.

| Widget | Measure | Render | Update |
| --- | --- | --- | --- |
| Nickname | `f3666` adapter to `f_dyb` | `f3664` | `f3661` |
| Ready | `f3675` adapter to `f_kyb` | `f3674` | `f3672` |

Name, Passkey-required, and Ready rows use these exact WAT double constants:

- Visual rate: `0x1.5ea03163d2cb2p-6`.
- Layout rate: `0x1.8600503bf58c7p-5`.

Do not copy rounded C-style values such as `.0214` and `.047608`.
The nickname row is visible in WAT 944130-944385, Ready in 944625-944885.
Both values snap to the target on the first update. Subsequent frame deltas
are narrowed to float before double arithmetic. Opening advances layout
first, clamps it to 1 beyond `.9999`, then advances visual scale. Closing
advances visual scale first, clamps it to 0 below `.0001`, then layout.
The step uses bounded `expm1` weight, a double `nextafter` fallback, and float
storage. Visual progression scales about the measured widget center; it is
not opacity. See `title-selection-animation-evidence.md` for the first four
rows' different rates and the shared layout/render geometry.

Ready construction also includes `UI/Title/GuestLimitation` in addition to
`UI/Title/Ready`; complete recovery must retain that branch.

## Scene And Warp Are Separate

The homepage scene gate is `f891`; its ordered checks are documented in
`home-authorization-gates-evidence.md`. It must not be replaced by profile
readiness or by the title-stage selector.

The native state at `5455692` is warp-active:
`f2418` command `10` sets it on its fresh-effects path (412017-412024), and
command `6` clears it (411830-411833). This agrees with the recovered protocol
commands `warp_start` and `warp_end`.

`f2238` at 363469-363493 sets a separate latch during warp and may call
`f1501(true)` and suppress drawing depending on that latch and `f891`.
`f891` returning true clears the latch. Its broader business name remains
unproved; do not name it authorization/profile readiness.

## Remaining Boundaries

- Broader meanings of the packed flags need further native consumer evidence.
- Full nickname validation, feedback layout, and focus behavior remain open.
- Passkey-required child tree and its registration/skip callbacks remain open.
- These static findings do not establish transition timing in a live browser.
- No claim is made that every title or homepage child has been recovered.
