# Home Ready Composite Evidence

This records the Ready widget's child tree, measurement order, conditional
children and original biome gates. Ready is not a standalone button.
It does not establish complete homepage rendering, successful entry into a
game, natural startup or browser timing acceptance.

## Identity And Scope

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JS: `reference/52618cae/client.js`, SHA-256
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- C-style navigation artifact:
  `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.

The original artifact's existing REA identity is
`ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.
The static observations below use local WABT artifacts. The executable
gate observations are from the original Wasm with appended exports, not
new REA Evidence. Original function numbers and addresses are analysis
locators only and must not become candidate runtime object layout.

The relevant functions are:

| Responsibility | Original Function | C-Style Lines | WAT Start |
| --- | --- | --- | --- |
| Ready child construction | `f2238` | 367419-368404 | Within the title renderer |
| Full Ready measurement | `f2012` / `f_kyb` | 329817-330074 | 793291 |
| Primary horizontal row measurement | `f2011` / `f_jyb` | 329744-329815 | Immediately before `f2012` |
| Nickname or Guest label update | `f2010` / `f_iyb` | 329678-329742 | After 792638 |
| Biome group measurement | `f2008` / `f_gyb` | 329558-329612 | After 792297 |
| Biome group visibility | `f2009` / `f_hyb` | 329614-329676 | 792638 |
| Biome option enabled gate | `f2007` / `f_fyb` | 329530-329556 | 792297 |
| Locked-in-Hel label update | `f1442` / `f_mcb` | 238418-238474 | 484966 |
| Ready cache invalidation | `f3672` / `f_gke` | 531549-531557 | 1522317 |
| Complete Ready rendering | `f3674` / `f_ike` | 531645-533220 | 1522631 |
| Measure adapter | `f3675` / `f_jke` | 533222-533224 | After `f3674` |

## Child Tree And Measurement

The full vertical composite has this ordered structure:

1. A 50-logical-pixel spacer.
2. A horizontal primary row: 50-pixel spacer, nickname/Guest label,
   15-pixel spacer, Ready toggle.
3. A 30-logical-pixel spacer.
4. Conditional biome-choice group.
5. Conditional Locked-in-Hel text.
6. Conditional GuestLimitation text.

These are measured children, not canvas additions. `f2012` removes each
child's required extent from remaining constraints in order, clamping
remaining values to zero, and aggregates all three extent variants.
Its final aggregate contains the literal `50 + primary + 30 + biome +
locked + guest` sequence (WAT 794020 onward). Removing a hidden child
means zero measurement, not preserving an invisible fixed-height row.

The primary row calls `f2010` before measuring nickname text. It uses
the account profile's nickname when nonempty, otherwise
`UI/Title/GuestName`. The font is exactly 32 logical pixels.
The checked string is the third profile string, not the public handle.
The row includes text stroke expansion and multiplies text height by
the exact double `1.4`, narrowing the result to float.

The original Ready toggle is constructed at height 50. Its initial
label font is 27.5; rendering updates it to `height * 0.55f` when the
height changes (C-style 532033-532043, WAT 1524375). Its width includes
the measured localized Ready label, stroke expansion and 50 pixels
reserved by the original composition.

The main toggle uses the recovered original checkbox-style drawing
operation and two original vector resources. Its label is positioned
using `height * 0.22` and its icon is scaled by `height * 0.25`.
Its checked state and reliable command 93 behavior are distinct from
title-stage readiness and are recorded in `home-readiness-evidence.md`.
No new rectangular DOM or canvas button is a faithful replacement.

## Biome Choices

The constructor creates exactly five choice objects, indexed 0 through 4,
using `UI/Title/Biome` with a typed integer formatting argument.
The English resource explicitly maps these to Garden, Desert, Ocean,
Jungle and Hel (C-style data lines 15192-15194).

All five localized labels contribute to a shared maximum measured label
width, plus 20 pixels. Group constraints subtract 10 pixels, clamp at
zero and cap the horizontal extent at three shared choice widths plus
their spacing. The individual buttons have height 24 and a 5-pixel
translation inside their wrapper. `f1443` owns the wrapping grid rows;
this is not a fixed one-row list or a hard-coded five-button strip.
The precise generic grid cache and clipping behavior remain part of
that separate layout recovery.

The option gate has these proven semantics:

- With a present deadline strictly later than the supplied world time,
  only choice 4 is allowed.
- Otherwise choices outside the unsigned domain 0 through 4 reject.
- Choice 0 is allowed when any of the low five mask bits is set,
  including when bit 0 itself is clear.
- Choices 1 through 4 require their corresponding mask bit.
- Upper mask bits do not create choices.

`f2009` first requires installed account data and the selected owner's
world object. It rejects immediately when all low five mask bits are
clear. Otherwise it counts allowed choices and shows the group only
when the count exceeds one. Consequently a bit-0-only mask hides the
group, bit 1 alone exposes choices 0 and 1, and an active Hel lock hides
the chooser even with every bit set.

The full renderer has an additional action gate: fresh profile,
installed account data and the world object must exist before a
permitted choice can submit command 75 with an unsigned biome index.
After submission it retains the requested selection optimistically
until `monotonicNow + 2000` milliseconds. The selected styling uses that
pending selection before falling back to the profile selection, or
choice 4 during an active Hel lock. This is not the Ready toggle's
separate 1000-millisecond pending interval.

The mask, selected index and lock deadline consumer locators are
`5661164`, `5661168` and the optional double at `5661288` with presence
`5661296`. Broader entitlement names for individual bits are not
established by this pass.

## Locked And Guest Text

The packed resource constant `85899731501` resolves to the 20-byte key
`UI/Title/LockedInHel` at `385581`. This is confirmed by read-only access
to initialized original data; it is not an inferred label.

`f1442` and both Ready measure/render paths require installed account
data, the selected owner's world, a present deadline and
`deadline > worldTime`. The world follows the selected owner at
`5440336 + 1396`, then reads its Unix-seconds timeline at `+536`.
That is the same sparse-field-92 timeline recovered in
`home-world-evidence.md`, not browser wall time or frame milliseconds.
The localized text receives `deadline - worldTime` as its formatting
argument. At equality the row is absent.

The GuestLimitation row requires all of:

- Installed account data.
- Empty nickname.
- Both subsequent packed flags are false.
- Displayed level is at most 10.

The two flags are the existing profile `packed_flags[1]` and
`packed_flags[2]`; broader provider/entitlement names remain unproved.
The constructor localizes `UI/Title/GuestLimitation` with integer
argument 10. Its child measurement first adds a 20-pixel spacer, then
the rich-text measurement, including stroke expansion and
`float(double(fontSize) * 1.4)`. The renderer uses the same gate.
This branch must not be replaced by a permanent paragraph or omitted
because the initial account is usually unnamed.

## Animation And Invalidation

Ready is one title-stage row, selected only at original raw selector
value 0. This numbering is not the candidate `HomeTitleStage` enum
(`HomeTitleStage::ready` is 7). Nickname entry and Passkey-required prompts
are separate original raw-selector-3 and raw-selector-6 rows,
not children of the Ready composite. Their construction, validation and
callbacks must not be silently replaced by the Ready row.

The title owner applies these exact double rates independently to all
three rows:

- Visual: `0x1.5ea03163d2cb2p-6`.
- Layout: `0x1.8600503bf58c7p-5`.

Ready's WAT range is 944625-944885. These are two scalar transitions:
visual scale about the measured center and layout extent, not alpha.
The initial update snaps to target. Later opening updates layout before
visual scale; closing updates visual scale before layout. Float frame
delta conversion, bounded exponential weight, nextafter fallback,
float storage and snap thresholds are described in
`home-readiness-evidence.md` and
`title-selection-animation-evidence.md`.

`f3672` invalidates the full composite measurement, primary-row
measurement, biome-wrapper measurement, referenced wrapping-grid
measurement, timed-text measurement and GuestLimitation measurement.
Named dependent caches can recover those semantics; copying its native
byte locations into a new object is not an acceptable implementation.
This pass does not prove a separate fade/transition for each internal
child.

## Original Executable Gate Probe

`tools/client/recovery/home-ready-widget-probe.mjs` appends exports for
the unchanged `f2007` and `f2009`, using the existing original runner.
Code and data section digests remain unchanged. Its explicit fixture
sets initialized resource/profile guards, installed profile and owner
world inputs, and a world Unix-seconds value of 100. It does not claim
to observe how those inputs become initialized naturally.

The probe asserts:

- All 256 low-byte masks.
- Absent, earlier, equal and later deadlines.
- Five valid choices plus negative and oversized integer choices.
- Four profile/world-presence combinations.
- 9216 option-gate calls and 1028 chooser-visibility calls.
- Zero host imports.

`tests/client/home-ready-widget-probe.test.mjs` passed on December 29,
2026. The complete compact observations are in
`reports/client/home-ready-widget-observation-20261229.json`.

```sh
node --test tests/client/home-ready-widget-probe.test.mjs
node tools/client/recovery/home-ready-widget-probe.mjs --out /private/tmp/florr-home-ready-widget-observation.json
```

## Complete Constructor And Drawing Probe

`tools/client/recovery/home-ready-composite-probe.mjs` appends the unchanged
Ready-construction instruction slice from `f2238`, then directly exports
the complete unchanged measure, invalidation and draw functions. It
preserves all 7572 original function bodies by individual SHA-256 checks.
Sections other than function declarations, exports and code are preserved.
The copied constructor slice is `[0x20d8f2, 0x20fd44)`, with the original
local declaration and its own 4112-byte stack allocation/restoration.
This is original-only observation; no candidate runtime uses these
locations or replays these instructions.

The complete retained report is
`reports/client/home-ready-composite-20261229/report.json`, SHA-256
`621929ffcd2c82d7c946e6e46acb5434a8ad8c6a0bbcad818a228de4e01c42d8`.
It records twelve cases: masks 0, 2 and 31, deadline equality or one-second
Hel lock, and named or guest-limited profile. Constraints are
`[640, 608, 640, 608]`. The selected biome is 1 and world time is 100.
All account, active-owner and time fields are explicit fixture inputs,
not evidence that natural authorization initialized them.

The declared measurement host returns `fontSize * codepointCount * 0.5`.
These are controlled layout observations, not browser font acceptance:

| Mask | Named, Unlocked | Guest, Unlocked |
| --- | --- | --- |
| 0 | 225.75 by 130 | 558 by 172.39999389648438 |
| 2 | 225.75 by 194 | 558 by 236.39999389648438 |
| 31 | 262 by 228 | 558 by 270.3999938964844 |

Every locked named case measures 278 by 152.39999389648438.
Every locked guest case measures 558 by 194.79998779296875.

Each observation retains raw command bytes and their digest, decoded
commands, native measurements, declared host calls and normalized
`drawCommands`. The normalization replays per-surface transform, save and
restore, alpha, fill/stroke color, font size, alignment and line width.
It preserves local text coordinates and rounded-rectangle geometry,
including the transform under which each path was constructed. It does
not replace paths with approximated screen-space bounding boxes.
The drawing context is reset before each observed draw, so each stream is
self-contained.

For named mask 31 with no lock, the primary group starts at `(18.125, 50)`.
Nickname text has transform translation `(68.125, 52.599998474121094)`,
then local coordinates `(15, 33.599998474121094)`. Ready text has
translation `(124.125, 55.75)`, then local coordinates
`(40.375, 28.875)`. The Ready face uses translation `(113.125, 50)`,
outer rectangle `[-3, -3, 136.75, 56]` with radius 12 and inner rectangle
`[3, 3, 124.75, 44]` with radius 6.

The biome background is a black rounded rectangle translated to
`(0, 130)`, with size 262 by 78, radius 5 and alpha
`0.23529411852359772` (the float representation of 60/255). The five
74-by-24 choices begin at `(10, 140)`, `(94, 140)`, `(178, 140)`,
`(52, 174)` and `(136, 174)`. The wrapper's measured height is 98,
including its additional vertical spacing. The lock label is red
`[255, 51, 51]`, and its wrapper begins at y 130. Guest-limitation text
retains its separate 20-pixel leading spacer after preceding children.

```sh
node --test tests/client/home-ready-composite-probe.test.mjs
node tools/client/recovery/home-ready-composite-probe.mjs --out /private/tmp/florr-home-ready-composite.json
```

This probe never invokes a Ready action or enters gameplay. Vector path
creation and fills remain in its raw command stream; `drawCommands`
deliberately summarizes only text and rounded-rectangle fills.

## Activation Edges

The action block in `f3674` (C-style 531986-532010) first checks the
one-frame pressed states of native keys 88, 40 and 158. `f1927`
(C-style 317942-317975; WAT 751942-752034) proves the pressed-array base
and first-keydown edge behavior. The installed Emscripten SDL scancode
header names those indices `KP_ENTER`, `RETURN` and `RETURN2`.
The original DOM keypad mapping remains separately recovered; in
particular its keypad-location Enter event maps to 99, not 88.

The original global shortcut gate skips that key check exactly when
the current registration context is present and its byte-vector count
is zero. The broader meaning of that context is not established by this
slice. The typed `home_ready_activation` accepts the caller's
`shortcuts_allowed` decision; deriving the complete original gate and
focus policy remains an integration boundary.

A keyboard shortcut can activate before checking target generation.
Otherwise the target generation must match, after which primary mouse
release or a nonzero released-touch count activates it. No additional
profile, title-stage, `interaction_registered` or time-presence check
occurs in that action predicate. The request model applies its own
active-owner rule afterward.

`f1925` (C-style 315770-315860) sets target byte 440 on primary mouse
release while that target was held. Bytes 436 and 437 are primary held
and pressed. Bytes 438 and 439 are keyboard held and pressed, set by
the focused-target Enter handling at 316363-316372. The touch-up path
at 316160-316190 appends the released identifier to the target's
release list, whose count is read by Ready. These offsets are analysis
locators only. Earlier direct-button probe labels for 438/440 must not
be used to infer their names.

`client/ui/home_ready_activation.{hpp,cpp}` preserves that ordered
predicate using `Keyboard`, `ButtonControl` and `InputGeneration`.
It does not consume key edges, mutate control state or send a command.
The focused core test covers each shortcut, edge clearing, stale and
current target generations, mouse release, touch-release counts,
ignored held/pressed feedback, and absence of additional registration
gates. It passes natively with ASan/UBSan and through Emscripten.

Remaining boundaries include full pointer/touch/focus ownership,
Passkey-required child callbacks and live browser image/timing
comparison. These probes establish bounded original behavior, not
complete homepage visual acceptance.
