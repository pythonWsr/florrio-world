# Settings Widget Tree

This is a bounded static recovery record for the original Settings screen.
It establishes the native content tree, conditional Controls rows, local
dropdown values, and shared panel placement. It does not establish a complete
candidate Settings screen or pixel/animation equivalence in a browser.

## Identity And Method

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Glue: `reference/52618cae/client.js`, SHA-256
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Decompiled text: `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.

The prior artifact-identity record is
`ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.
This pass used the existing local WABT output and the read-only
`agent/client-analysis/out/index.sqlite`. REA tools were unavailable; the
additional observations below are ordinary static evidence, not new REA
Evidence records. Decompiled line numbers refer only to the identified text.
Original addresses and function numbers are analysis coordinates, not a
candidate object model.

## Entry And Dispatch

The Settings portion of main-frame `f3969` (`f_rve`) starts near line 580729.
It is selected when the native main-page value is `1`.

Four content roots are constructed lazily. Their native virtual dispatch has
the following confirmed table entries:

| Tab | Construction Lines | Measure | Render | Invalidate | Table Slots |
| --- | --- | --- | --- | --- | --- |
| Game | 581403-582379 | `f3693` | `f3692` | `f3690` | 16882-16886 |
| Graphics | 582381-583153 | `f3699` | `f3698` | `f3697` | 16887-16891 |
| Controls | 583155-584824 | `f3705` | `f3704` | `f3703` | 16892-16896 |
| Credits | 584825-586281 | `f3711` | `f3710` | `f3708` | 16897-16901 |

Each five-entry range contains two destruction operations, measurement,
rendering, and cache invalidation, in that order. `f2423` is a generic
hash-table rehash operation, not checkbox registration.

Lines 586294-586411 construct four descriptors in the order Game, Graphics,
Controls, Credits. `f882` (`f_yga`) owns the descriptor's two strings, content
pointer, and boolean. All use `UI/Settings/Title` as the shared title; their
second title identifies the tab. Credits receives boolean `true`, the other
three receive `false`; this pass does not assign that boolean a broader
meaning.

`f2189` (`f_ffc`) collects the descriptors, `f2188` (`f_efc`) constructs their
shared wrapper, and `f2186` (`f_cfc`) measures/places/renders it. The wrapper
calls the selected content root through native dispatch. A typed recovery
should express this as tab selection and owned widgets, not recreate virtual
table slots or original object storage.

## Content Tree

The lists below preserve native construction order. They do not replace the
conditional layout rules in the next section.

### Game

1. Language dropdown, `UI/Settings/Language`, 16-pixel text.
2. Language warning, `UI/Settings/Language/Warning`, 14-pixel text.
3. Realm dropdown, `UI/Settings/Realm`, 16-pixel text.
4. `UI/Settings/AutoJoinSquads`.
5. `UI/Settings/ReceiveSquadInvites`.
6. `UI/Settings/HideOtherPetals`.
7. `UI/Settings/EquipDrops`.

The dropdown/label construction starts at lines 581410, 581456, and 581471.
Checkbox construction starts near 581563, 581643, 581723, and 581803.

### Graphics

1. Quality dropdown, `UI/Settings/Quality`, 16-pixel text.
2. `UI/Settings/ShowDamageNumbers`.
3. `UI/Settings/ScreenShake`.
4. `UI/Settings/LiveIcons`.

Construction starts near lines 582388, 582480, 582560, and 582640.

### Controls

1. `UI/Settings/TouchControls`.
2. `UI/Settings/KeyboardMovement`.
3. `UI/Settings/MovementHelper`.
4. `UI/Settings/AutoSearchPetals`.
5. `UI/Settings/FixedJoystick`.
6. `UI/Settings/InvertAttack`.
7. `UI/Settings/InvertDefend`.
8. `UI/Settings/AutoSaveLoadout`.

The last row also has `UI/Settings/AutoSaveLoadout/Help` in 14-pixel text.
Checkbox construction starts near lines 583208, 583290, 583372, 583452,
583625, 583945, 584025, and 584105; help construction is near 584143.

All fifteen standard checkbox labels use 16-pixel white text with an outline
ratio of `0.12`. Their row/indicator algorithms are already covered by
[Checkbox Row Placement](checkbox-row-evidence.md). Their account-owned
boolean fields are covered by
[Settings Profile And Metadata](settings-profile-evidence.md). The native
selectors in that construction are settings fields, not indirect table slots.

### Credits

- `UI/Credits/MadeBy`, 18-pixel text, with `Matheus Valadares`.
- `UI/Credits/SomeIcons`, 16-pixel text, once with `game-icons.net` and once
  with `twemoji.twitter.com`.
- `UI/Credits/SomeTiles`, 16-pixel text, with `kenney.nl`.
- `UI/Credits/SpecialThanks`, 18-pixel text.
- Sixteen-pixel names: Furaken, geo, kt6543, Nickon775, Primrose, NerdyAuk,
  IOMAN, SizzleGames, Dre4dful, GiraR487, TechCourse, -Sam8375.
- `UI/Credits/Translators`, 18-pixel text.
- Localized `UI/Language/Credits` content with a separate multiline layout.
- `UI/Settings/PrivacyPolicy` and `UI/Settings/TermsOfService` link controls.

`f2191` (`f_hfc`) constructs the links. In `f3710`, the privacy click at
line 547618 supplies `pp.txt`, and the terms click at line 547777 supplies
`tos.txt`, to glue constant `4615539`. The original JS implements this as
`window.open(url, "_blank").focus()` inside a try/catch that logs errors.
These are relative URLs resolved by the browser; this evidence does not
authorize substituting an account action or an in-client popup.

## Controls Visibility

`f2026`/`f2027` (near lines 332208-332585) and rendering `f3704` preserve
the same conditional branches. The browser's mobile predicate is exactly
the JS glue test for any of `iPhone`, `iPad`, `Android`, `Mobile`, or `Tablet`
in `navigator.userAgent`; it is cached after first use.

The relevant native state has now been bounded more precisely:

- The count at analysis coordinate `6568132` is the number of registered
  touch devices. `f1788` registers devices; `f3041` registers device ID `1`
  for browser touch events. The native reset path uses the literal errors
  `Unknown touch id %d, resetting` and
  `Unknown touch device id %d, cannot reset`. An optional synthetic mouse
  touch device is named `mouse_input`.
- The boolean at `5775536` becomes true on native finger event types
  `1792`, `1793`, or `1794` in `f1927` (lines 317942-318188). In the searched
  artifact its explicit write is true, so it records observed touch use
  rather than the current number of down fingers.
- The branch boolean at `5775537` is updated in `f1925` only after the
  settings profile is initialized. Its expression is
  `!mobile && (!touch_available || !profile.touch_controls)`, where
  `touch_available` means observed touch use or a positive touch-device
  count. It is a derived input-mode branch, not a second profile setting.

With the stored native branch state preserved, the layout is:

| Content | Native Visibility |
| --- | --- |
| TouchControls | not mobile and touch available |
| KeyboardMovement | not mobile and (stored desktop branch or no touch available) |
| FixedJoystick | mobile, or (touch available and stored desktop branch is false) |
| MovementHelper + AutoSearchPetals group | the alternative to FixedJoystick |
| InvertAttack | unconditional |
| InvertDefend | unconditional |
| AutoSaveLoadout + help | unconditional |

The last three controls are separated by explicit 10-pixel spacers.
Before profile initialization, the stored branch can retain its earlier
state; replacing every read with the steady-state expression would change
that lifecycle. The synthetic mouse touch-device registration means the
touch-device count must not be reinterpreted as physical touchscreen
capability.

## Dropdown Ownership

These selections do not all belong to the server Settings profile.

| Dropdown | Native Options, In Order | Persistence |
| --- | --- | --- |
| Language | empty, `en_US`, `zh_CN`, `zh_TW`, `vi_VN`, `pt_BR`, `ja_JP`, `ru_RU` | `florrio_lang` |
| Realm | empty, `vultr-miami`, `vultr-frankfurt`, `vultr-tokyo` | `florrio_realm` |
| Quality | `UI/Settings/Quality/Low`, `/Medium`, `/High` | native local-quality setting |

Language construction at lines 581178-581335 iterates exactly eight entries
from the native language pointer table. The empty option is localized through
`UI/Settings/Language/Automatic`; other labels come from the language-name
registry. The initial selection matches the stored code. Each frame compares
the current choice to storage; an empty choice removes `florrio_lang`,
otherwise a different code is stored. This pass does not establish immediate
translation reload behavior.

Realm construction starts near 580754. Labels use `UI/Settings/Realm` with
numeric arguments `0` through `3`. Its change path stores the selected realm,
updates world-selection state, and invokes `f839` (`f_hfa`), which is a
reconnect-related boundary. The complete reconnect effects were not traced
in this pass and must not be replaced with an assumed account reset.

Quality construction at lines 581035-581177 uses dropdown `f1451`
(`f_vcb`). Its initial selection reads the saved local quality, and the
change path at 581335-581399 updates that setting and triggers its local
dirty callback. This is distinct from server checkbox-profile updates.

## Measurement And Animation

Game `f3693`, Graphics `f3699`, and Controls `f3705` measure their content at
fixed width `400`, subtract `20` from available height with a zero clamp,
and return width `420` plus content height `20`. Their renderers translate
by `(10, 10)`, clip to the viewport, preserve/restore Canvas state, and use
the shared scroll-container path. A frozen screen coordinate is not the
definition of any checkbox row.

Credits `f3711` differs: it subtracts `20` with a zero clamp from all four
input constraints, measures its content, then adds `20` to all six returned
measurement fields. It must not be forced into the fixed-420-width rule.

There are two animation values:

1. Main-frame Settings visibility is stored as a float. The expression
   promotes that value and the float frame delta to double, uses
   `expm1(delta * -0x1.5ea0304af4705p-6)`, applies the bounded interpolation
   weight, uses `nextafter` when positive weight makes no progress, and
   finally demotes the result to float. WAT lines 1722142-1722201 retain
   the exact constant, unlike the decompiler's rounded `-0.0214`.
2. Shared panel `f2186` independently stores double alpha. It uses the
   same exact rate and float-delta promotion, without the final float
   demotion (Wasm byte range starting `0x1e9775`).

Each path skips only for alpha `< 0.00001`. Each disables interaction when
closed/not selected or alpha `< 0.9`. These are ordered comparisons:
rewriting them as `alpha >= threshold` would change NaN behavior. The
main-frame value also controls the Settings Canvas opacity.

With the shared panel alpha clamped to `[0, 1]` for placement:

- Desktop measures at width `uiWidth`, height `uiHeight - 65`. For measured
  width `w`, translation is
  `x = (-50 - w) * (1 - alpha) + 10 * alpha`, `y = 65`.
- The mobile/touch-mode branch translates by
  `x = 0`, `y = -uiHeight * (1 - alpha)` and uses the full UI extent.
- The same mobile/touch-mode branch condition is used by Controls'
  FixedJoystick selection.
- The wrapper invokes its tab-change callback after rendering when the
  newly selected tab differs from the prior tab.

## Remaining Boundaries

- The complete shared-wrapper tree in `f2188`, including tab-strip metrics,
  selected-content constraints, close/navigation handling, and its focus
  lifetime, is not recovered by this note.
- Scroll-container state, input clipping lifetime, dropdown expanded-popup
  behavior, language reload, and realm reconnect effects need their own
  traces before browser acceptance.
- The content-tree observations do not prove Credits multiline rendering,
  every font/translation measurement, or cross-viewport equivalence.
- Old fixture clicks such as `(45, 247)`, `(45, 279)`, and `(45, 310)` are
  not native Settings layout evidence.
- The retained natural original sample
  `build/client/browser-derived-settings-native-drained` is an original
  observation, not same-scenario original/original calibration or
  original/candidate equivalence. See
  [Settings Natural-Entry Preflight](settings-natural-entry.md).

The safe implementation boundary is a typed tree with owned dropdowns,
settings fields, tab selection, touch-input state, measurement constraints,
and independent animations, composed through the recovered Canvas/widget
algorithms. Original heap coordinates and handwritten library substitutes
are not needed.
