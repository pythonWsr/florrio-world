# Title And Login Scene

## Source Identity

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Frozen Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Frozen JavaScript SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Decoded WAT SHA-256:
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
- `wasm-decompile` text SHA-256:
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- Original artifact identity evidence:
  `ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.

The static observations below refer to
`/private/tmp/florr-client-52618cae.dcmp`. The retained original-browser
observation is
`/private/tmp/florr-original-home-resume/observation.json`, final command batch
241, frame 119, at a 1280 by 720 framebuffer. These temporary analysis files
are not build or runtime dependencies.

| Contract | Original source locator |
| --- | --- |
| Homepage composition and copyright | `f2238`, decompiled lines 363374 onward; copyright 364010-364070 |
| Account/title parent layout | `f2234`, lines 362061 onward |
| Literal `florr.io` title | `f2238`, lines 366375-366414 |
| Title/login stack centering | `f2238`, lines 369036-369133 |
| Six-label shared width | `f702`, lines 147625-147920 |
| Login widget measurement | `f1975`, lines 326117-326280 |
| Gap after guest row | `f1500`, lines 244623-244695 |
| Passkey staged transition | `f3610`, lines 524270-524358 |
| Login widget rendering | `f3611`, lines 524360 onward |

## Recovered Layout

The initial homepage title is `florr.io`, not the localized account-page
heading. It uses an 80px font, or 60px when the original mobile-user-agent
predicate or active touch mode is true. Selecting the phone viewport alone
does not imply the title-size predicate. The parent stack height is
`titleHeight + 20 + loginWidgetHeight + 60`, with
`titleHeight = float(double(titleFont) * 1.4)`.

Login labels use 18px. All six labels participate in the common width even
when their buttons are not displayed: `Linked`, `PlayAsGuest`, `SignInDiscord`,
`SignInApple`, `SignInPasskey`, and `LinkPasskey` under `UI/Login/`. The inner
button width is `max(150, all six outlined label widths) + 60`. Each row adds
a 5px inset on all sides around a 35px-high inner button, so its nominal height
is 45px. Border width and inner radius are both 3px. The title and all simple
labels reuse the existing outlined-text renderer with white fill, black
outline, and outline ratio `0.12`.

The initial choices are guest, optional Passkey, Discord, and Apple. They do
not require any identity-selection flag to have been set first. There is a
20px gap after guest. The button palettes are guest `(29,209,41)`, Passkey
`(255,231,99)`, Discord `(88,101,242)`, and Apple black. Their derived border
colors are respectively `(23,169,33)`, `(207,187,80)`, `(71,82,196)`, and black.

`UI/Login/GuestInfo` follows the buttons in 16px outlined text. All seven
recovered translations contain only literal text and `<n/>`; this key's
limited splitting is not a replacement rich-text parser. It is measured and
rendered with the recovered `TextDocument`. The widget width is the maximum
of the row width and the widest raw GuestInfo line.

The copyright is drawn before the centered stack. Its literal UTF-8 text is
`Copyright-sign 2026 M28 Games`, with the actual copyright sign in the
rendered string, 12px font, the same outline ratio, and top coordinate
`logicalHeight - 30`. Horizontal placement centers its outlined extent.

### Passkey Transition

The initial update snaps both layout and visual progress to the capability
boolean. Later updates first narrow elapsed milliseconds to float.

- Opening expands layout at rate `0x1.6e26234af5fe9p-4`. Once layout exceeds
  `0.9999`, it is clamped to one and visual progress approaches one at
  `0x1.c260105f69a1cp-5`.
- Closing first approaches zero visual progress at the slower rate. Once
  visual progress is at most `0.0001`, it is clamped to zero and layout
  approaches zero at the faster rate.
- Each interpolation uses the original `expm1`, nonnegative bounded weight,
  double `nextafter` fallback, then float storage.
- Visual progress scales the full row about its center. It is not opacity.
  Layout progress scales only the 45px row advance. A row is rendered only
  when its visual progress, promoted to double, is greater than `0.0001`.

The browser capability selector is
`typeof window.PublicKeyCredential !== "undefined"`. It does not establish
that a user has a saved credential.

### Guest Selection Transition

The typed title state now includes a separate Connecting target and owned
localized text. Guest selection hides the target login choices and starts the
Connecting row; it does not set profile readiness or claim an authorized
session. The original four login buttons and GuestInfo remain drawn while the
login wrapper geometrically collapses, but they no longer register input
targets once the login-choice target has closed.

Login, Connecting, and Passkey use the same recovered two-stage row
transition. Login's natural wrapper includes its leading 20px title gap.
Layout measurement includes a row when
`!(double(layoutProgress) < 0.0001)`; drawing requires
`double(visualProgress) > 0.0001`. The full login wrapper and the 48px
Connecting row scale about their respective natural centers. Recentring the
combined animated stack produces the title movement, with no independent
title-position animation.

Exact source locations, rates, thresholds, and original frame measurements
are recorded in
[title-selection-animation-evidence.md](title-selection-animation-evidence.md).
The title test now checks original frame 8, the first visible Connecting
frame 15, the login omission at frame 18, the layout collapse at frame 19,
and the stable title/Connecting coordinates from frame 25. It separately
checks that an initially Connecting scene snaps both row values to their
targets on its first update, and that hiding login alone does not invent
Connecting.

### Original Frame Check

At 1280 by 720, desktop scale is `0.7f` and the logical viewport is
1829 by 1029. The original final frame records:

| Output | Font | Transform translation in framebuffer pixels |
| --- | ---: | --- |
| Copyright | 12 | `(600.9206543, 699.2999878)` |
| Title | 80 | `(536.9979858, 207.2700043)` |
| Guest label | 18 | `(610.0485840, 306.6000061)` |
| Passkey label | 18 | `(589.6051025, 352.1000061)` |
| Discord label | 18 | `(590.8084106, 383.6000061)` |
| Apple label | 18 | `(595.5018921, 415.1000061)` |
| GuestInfo first line | 16 | `(507.5028381, 439.6700134)` |
| GuestInfo second line | 16 | `(491.1732483, 455.3500061)` |

The inner button width is `239.4138794`. Inner button top coordinates are
`303.1700134`, `348.6700134`, `380.1700134`, and `411.6700134`.
The 18px outlined-text extent adds 8px to its raw measured width. These
measurements are runtime observations, not estimates from character counts.

## Typed Candidate Boundary

`client/browser/title_scene.*` owns layout, animation, text style, owned
localized strings, input targets, and `TitleLoginAction` callbacks. Text width
and font bounds are typed host providers. With no width provider the scene
reports not-ready and emits no drawing or interaction targets. It does not
invent font metrics. Optional missing font bounds use the already recovered
font-bound fallback in `TextMeasurer`, not a guessed string width.

The icon provider receives the recovered icon affine frame: inner-button
center `(20.5,17.5)` and scale
`float(double(min(buttonWidth,35)) * 0.6)`. Icon resources and browser
credential or URL operations are outside this module. No icon is fabricated
when the provider is absent. Parent integration may install the separately
recovered resources:

| Icon | Original resource/drawing chain |
| --- | --- |
| Guest | Triangle paths initialized by `f2238`, lines 364146-364251; paths `4662964` and `4663396`. Rendering applies a further `0.4f` scale before both paths. |
| Passkey | `f1452` / `f_wcb`, line 239185. White SVG text at original data pointer `421799`, length 550, then exact `1.0f / 512.0f` scale and `(-256,-256)` translation. |
| Discord | `f1578` / `f_shb`, lines 274199-275425. Constructed vector path, then exact `0x1.cd8568p-7f` scale and `(-35.5,-27.5)` translation. |
| Apple | `f2037` / `f_jzb`, line 334037. SVG path text at `316762`, then `0.002f` scale and `(-421,-500)` translation. The login caller additionally scales by `0.5f`. |

Those original addresses and indices are analysis locators only. The candidate
does not encode object layouts, read original memory, or dispatch original
function indices. The independently recovered resource renderer and extraction
checks are recorded in [login-icons-evidence.md](login-icons-evidence.md).

## Verification And Gaps

`tests/client/title-scene-core.test.cpp` checks the retained original-frame
metric fixture, outlined text coordinates, all eight text outputs, palettes,
button rectangles, GuestInfo lines, icon frames, and guest pointer-release
dispatch. It also checks all-six-label width contribution, missing measurement
provider behavior, mobile title sizing, and the two-stage Passkey transition.
The test host has explicit metric fixtures; its unrelated fallback values
are test inputs, not candidate rendering metrics.

Native compilation and execution pass with
`-std=c++20 -O1 -g -Wall -Wextra -Werror -Wno-unknown-attributes`.
AddressSanitizer and UndefinedBehaviorSanitizer compilation and execution also
pass with `-fsanitize=address,undefined -fno-omit-frame-pointer`.
The focused title test also passes through Emscripten at `-O2`, with
`-fno-fast-math -ffp-contract=off`, and executes under Node using the generated
Emscripten runtime.

### Mobile Host Surface

The title scene itself retains its natural, unwrapped GuestInfo lines on phone.
The original browser swaps the internal canvas dimensions when a phone is in
portrait orientation and the host rotates the canvas with its established
`data-fake-landscape` CSS. See
[guest-transition-evidence.md](guest-transition-evidence.md) for the exact
390x844/DPR3 observation and report.

This does not establish full homepage parity. The module does not yet own
post-selection logging-in/Ready/name-entry/Passkey states, locale
startup selection, background or floating-petal composition, selected toolbar
pages, or server authorization. `login_choices_visible` is an explicit
integration boundary, and `connecting` is the bounded first post-selection
state, not a recovered general login-stage machine. Browser
screenshots and end-to-end authorization remain separate integration checks.
