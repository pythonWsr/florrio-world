# Passkey-Required Prompt

## Identity And Scope

This evidence concerns the existing homepage Passkey-required child and its
parent row. It does not establish account linking, WebAuthn completion, or the
complete natural homepage.

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- `reference/52618cae/client.wasm` SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Matching `client.js` SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Decompiled text SHA-256:
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- WAT SHA-256:
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.

Static line references below use
`/private/tmp/florr-client-52618cae.{dcmp,wat}`. Function numbers, pointer
locators and byte ranges are original-only analysis evidence, not a candidate
ABI or build dependency.

The constructor observer appends the unchanged `f2238` instruction range
`[0x208e12,0x20b3dc)`, with unchanged local declarations and a terminal `end`.
Its instruction SHA-256 is
`bd925ac8c29d8263af8fd2e2354aa1382bbac35d697a2decdd4b2238a8cf7ffe`;
the appended body SHA-256 is
`ecd05f938afe37672f39077aaeb023082983b74bf62cdcf5ed442509742f9022`.
All 7,572 original function bodies remain hash-identical. Only function
declarations, exports and code append are changed. The instrumented module
SHA-256 is
`4bce4c1bfa7f356899da40dddfe1d47332348348d70854f239df3539f2eae096`.

The isolated probe calls unchanged measure, draw and invalidation methods.
Its browser capability, profile, account, clock, clipping and completed-input
facts are explicit fixtures. Declared width is Unicode codepoint count times
font size times `0.5`; native font bounds are disabled. These widths are not
browser/font acceptance.

## Source Anchors

| Contract | Decompiled Source | WAT / Indexed Instructions |
| --- | --- | --- |
| Constructor and owned text tree | `f2238`, 365463-366404 | Constructor range above |
| Natural measurement and constraint propagation | `f1977`, 326330-326510 | WAT 781424 onward |
| Measurement invalidation only | `f3616`, 526248 | WAT 1503602 |
| Prompt draw and local actions | `f3618`, 526256-526979 | WAT 1503622 |
| Measurement dispatch | `f3619`, 526981 | WAT 1506676 |
| Session skip/countdown reset | `f1535`, 247633 onward | WAT 518275 |
| Parent measurement | `f2234`, 362061-362430 | WAT 918483 onward |
| Parent nickname/Passkey/Ready row updates | `f2238`, 368825-369035 | Stage predicates `3`, `6`, `0` |
| Parent Passkey placement and drawing | `f2238`, 369875-370055 | Child measure and draw dispatch |
| Prompt destruction | `f3915`, 566045 onward | WAT 1668099 |

The supplied analysis tools were used directly:

```sh
python3 agent/client-analysis/index.py reference/52618cae/client.wasm fn 1977 0 140
python3 agent/client-analysis/index.py reference/52618cae/client.wasm fn 3618 2280 430
python3 agent/client-analysis/flow.py reference/52618cae/client.wasm 3618 2382
```

The last command identifies the countdown expression inside its enclosing
draw/clip regions and writes lexical control evidence under `out/f3618`.
The indexed instructions resolve a decompiler ambiguity: level comparison is
`i32.lt_u`, and the countdown uses `f64.ceil`, not floor.

## Content And Layout

The original child contains:

1. White outlined title, font20:
   `Add a Passkey to keep playing`.
2. A shared login-provider-width yellow button, height35, font18:
   `Add a Passkey`, with the existing Passkey icon.
3. White font14 two-line explanation.
4. Danger-red `(255,51,51)` font14 two-line warning.
5. Font14 Skip button, height27.

All outlined text uses the shared `0.12f` ratio and black stroke. The
explanation and warning use centered lines, vertical alignment enum2, and
minimum line heights `[0,12]`. Their English strings and all seven translated
resource versions are retained in the existing localization catalog.
The warning resources wrap the two literal lines in one danger-color tag;
the component does not introduce a general markup parser.

The vertical sequence is title, gap6, padded primary, gap6, explanation,
gap6, warning, gap15, padded Skip. Both buttons have5 logical pixels of
padding on each side. The natural width is the maximum child width. Children
are horizontally centered without stretching to the supplied minimum width.
Remaining minimum/maximum height constraints are decreased in sequence,
with a zero floor after each child and spacer.

Under the declared text metric, shared provider width is248 and the padded
button is258 by45. Skip reserves the maximum outlined width of `Skip` and
`Skip (10)`, plus10, so its button is79 by27 and its padded row is89 by37.
The resulting prompt extent is378 by`221.39999389648438`. These numbers are
fixture results, not hardcoded runtime dimensions.

The original height additions start with primary height plus title height,
then add zero, both first gaps, explanation, gap6, warning, gap15 and Skip.
Placement independently advances in visible stack order. The component
preserves that float operation order.

The Passkey glyph is the existing login icon path (`f1452`) and shared
`VectorIconRenderer`, not a new drawing. Its frame is centered at
`(20.5,17.5)` inside the primary button, scaled by
`double(min(button_width,35))*0.6`. Cached icon rasterization is reused.

## Parent Row

The parent stack order is title, login wrapper, Connecting, LoggingIn,
Loading, nickname, Passkey-required, Ready, then a60-pixel final spacer.
The Passkey child has no separate outer leading spacer or padding.

The parent invalidates this child measurement each frame before updating its
row. Target visibility is native stage6, and its two-phase animation uses
the existing `title_prompt` timing:

- Visual rate: `0x1.5ea03163d2cb2p-6` per millisecond.
- Layout rate: `0x1.8600503bf58c7p-5` per millisecond.

When `!(double(layout) < 0.0001)`, the child receives the remaining parent
constraints. The returned minimum and preferred width/height are multiplied
by layout; the maximum pair is not multiplied. Its maximum pair participates
in the parent's maximum size and remaining maximum-height calculation only
while native stage is6. The row's minimum height is subtracted from remaining
minimum height regardless of target stage while the row remains included.

The parent's horizontal alignment uses the layout-scaled measured minimum
width. Rendering requires `double(visual) > 0.0001`. While visual is at most
`0.9999`, the child is measured naturally again and scaled about its unscaled
natural minimum-width/height center. There is no independent opacity fade.
See `title-selection-animation-evidence.md` for the differential row core.

## Countdown And Skip

The countdown is updated only after the Skip row's own culling checks pass.
A fully hidden prompt does not start or reset it. A title/primary-visible
frame with the Skip row clipped also does not start it.

The countdown policy requires all of:

- Browser Passkey API availability.
- No session Skip latch.
- Fresh profile and installed account.
- Unsigned displayed level at least50.
- No profile prompt-suppression flag.

A failed policy during a visible Skip draw clears only the timer-started
latch. It leaves the previous timestamp untouched, uses remaining10000ms,
shows `Skip (10)` and disables the button.

On the first policy-passing visible draw, the current clock is captured.
Remaining milliseconds are computed as `start - now + 10000.0`, in that
order and in double precision. Skip is enabled exactly when remaining is
at most zero. Otherwise the count is `ceil(remaining / 1000.0)`.
The guarded signed conversion requires `abs(count) < 2147483648.0`; failure
selects `INT32_MIN`. No clamp is inserted.

Consequences observed in the original:

- Start20000, current19000 shows `Skip (11)`.
- NaN and positive-infinite remaining show `Skip (-2147483648)` disabled.
- Negative-infinite remaining shows enabled `Skip`.
- The final positive fraction still shows `Skip (1)`.

Disabled Skip is grey `(119,119,119)`. Enabled Skip is blue
`(90,159,219)`. Both use the existing button feedback and geometry.

An enabled Skip activates only for the current input generation and a primary
release or nonzero completed-touch count. It sets the session Skip latch and
does not send a Ready or network request. A subsequent parent stage selection
owns the transition. The reset path clears the Skip and timer-started latches
without zeroing the old start timestamp. Per-frame measurement invalidation
does not reset the timer.

The SHA-pinned direct-call index finds reset `f1535` in `f1539` and `f5333`.
The broader `f1539` reset is called by two completed-control branches
(`f2230`, decompile360844; `f3611`, decompile524560) and by an incoming-command
branch (`f2418`, decompile422970). `f5333` clears the latches when its mode1
completion is absent or no longer matches the installed owner. These are
bounded static caller observations. They do not establish that every physical
WebSocket reconnect or owner recreation resets the prompt. The component
therefore exposes an explicit reset operation; its integrator must not attach
it to an unverified connection lifecycle.

## Main Button Boundary

The main label changes to `Linked` and the button becomes grey/noninteractive
when an installed account has the source provider flag set. Operation mode2
also makes it grey/noninteractive but retains `Add a Passkey`. An in-flight
flag by itself does not change the yellow presentation. No spinner or new
pending label was found in this branch.

The unchanged draw branch's static activation conditions are:
interactive appearance, current generation, release or completed touches,
selected owner, fresh profile, installed account, no provider flag, no operation
in flight, and operation mode not1. It sets mode2 and calls the selected
owner's identity operation. There is no extra level or capability gate here.

The recovered component emits only the typed `link_passkey` action at that
boundary. It does not encode requests, invoke WebAuthn, infer the called
operation's protocol, or claim successful account linking. The `other`
operation enum value denotes the specifically blocking competing operation;
it must not be used as a catch-all for unknown source modes.

## Candidate And Verification

`client/browser/home_passkey_prompt.{hpp,cpp}` uses named state/session fields,
RAII-owned text, the existing localization catalog, `TextDocument`, button
control/rendering, Passkey icon path and icon raster cache. Countdown rounding
uses `std::ceil` and `std::abs`; no standard library implementation is copied.
The shared provider width is injected from the existing provider-width owner.
The parent continues to own `RowTransition` and stage selection.

The native core tests cover32 policy combinations,64 action-gate
combinations, unsigned high levels, visible/clipped timer behavior, reset
timestamp preservation, clock reversal, NaN/infinity, and natural routed
mouse press/release for both buttons.

```sh
node --test tests/client/home-passkey-prompt-probe.test.mjs \
  tests/client/home-passkey-prompt-scene-probe.test.mjs
node tools/client/recovery/home-passkey-prompt-scene-probe.mjs \
  --out reports/client/home-passkey-prompt-scene-20261229/report.json
```

The original-only report is
`reports/client/home-passkey-prompt-20261229/report.json`.
The scene differential compares28 cases: all six measured float32 size
components; outlined text and rounded button fills including order, transforms,
geometry, color, font, stroke width and alignment; countdown state; and the
Passkey icon's composite transform/source/destination geometry.
The combined original-only and candidate suite passes all6 tests after the
icon-comparison extension; the retained differential report has zero mismatches.

The retained reports do not accept browser font pixels, natural touch routing,
the complete parent stack, Emscripten homepage startup, authentication
communication, or a live authorized account. These remain separate integration
and browser-validation work.
