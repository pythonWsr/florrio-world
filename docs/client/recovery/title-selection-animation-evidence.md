# Title Selection Animation

## Source And Observation Identity

This note records the natural title/login-to-Connecting transition and the
recovered two-phase row animation shared by later homepage rows. It does not
establish account authorization, complete Ready rendering, or playable UI.

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Frozen Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Frozen JavaScript SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Decoded WAT SHA-256:
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
- Decompiled text SHA-256:
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- Existing independent artifact evidence:
  `ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.

Static source references below name
`/private/tmp/florr-client-52618cae.{dcmp,wat}`. They are analysis locations,
not candidate memory contracts or build dependencies.

The retained natural-input original-browser capture is
`reports/client/original-desktop-login-guest-20261228`:

| Artifact | SHA-256 |
| --- | --- |
| `observation.json` | `a42af1d4a34961941d13fd9b4dd05f50d8516a93b0dcfc9e2dce06af1fd2cb27` |
| `report.json` | `40d0d3d69a12986f8c239ebaad2c32d3c73a043a21f41d015a92106674f76fe9` |
| Probe driver at capture | `8ef779b8f692e13eee9f80fa82e5644553851fc49888147af0188d1090c55549` |
| Browser executable | `e0c92936cb30387f11e6e008f8b488c32fdc806ca8b322ad3860b0c6eec2c468` |

The capture uses Chromium `159.0.8154.113`, 1280x720, DPR1, desktop input,
`en-US`, UTC, and a controlled native discovery failure. Guest is moved to on
frame 5, pressed on 6, and released on 7. Settings is moved to on frame 30,
pressed on 31, and released on 32. Escape is pressed on 60 and released on 61.
Screenshots are retained at frames 4, 15, 40, and 80.

## Exact Source Contracts

| Contract | Decompiled lines | WAT lines |
| --- | --- | --- |
| Title and row measurements | `f2234`, 362061-362430 | 918483 onward |
| Login wrapper with leading 20px | `f1500`, 244631-244695 | The `f2234` call is at 918599 |
| Login widget measurement, including the separate gap after Guest | `f1975`, 326117-326280 | Function 1975 |
| Login stage transition, target `stage == -1` | `f2238`, 368540-368610 | 943182-943421 |
| Connecting transition, target `stage == 1` | `f2238`, 368611-368683 | 943422-943657 |
| Logging-in text transition, target `stage == 2` | `f2238`, 368684-368754 | Immediately after 943657 |
| Later text transition, target `stage == 5` | `f2238`, 368755-368825 | Function 2238 |
| Parent stack centering | `f2238`, 369036-369133 | Function 2238 |
| Login wrapper visual scaling | `f2238`, 369193-369248 | 945735 onward |
| Connecting visual scaling and drawing | `f2238`, 369450-369512 | 947057 onward |

Each animated row has two separate float progress values:
layout and visual. Its first update snaps both values to the current target
and clears its first-update latch. Each later update stores the new clock,
narrows the elapsed milliseconds to float, and follows this order:

1. Opening: while `double(layout) <= 0.9999`, approach layout one. On a later
   update with `double(layout) > 0.9999`, clamp layout to one and approach
   visual one.
2. Closing: while `double(visual) > 0.0001`, approach visual zero. On a later
   update at or below that threshold, clamp visual to zero and approach layout
   zero.

The exact double rates from the WAT are:

| Timing | Visual Rate Per Millisecond | Layout Rate Per Millisecond |
| --- | --- | --- |
| Status: login wrapper, Connecting, LoggingIn, Loading, passkey-capability | `0x1.c260105f69a1cp-5` | `0x1.6e26234af5fe9p-4` |
| Prompt: nickname, passkey-required, Ready | `0x1.5ea03163d2cb2p-6` | `0x1.8600503bf58c7p-5` |

For each approach, the original computes
`raw = expm1(double(float(delta_ms)) * -rate)`, then
`weight = raw > 0 ? 0 : min(-raw, 1)`. It computes the next double value as
`(target - current) * weight + current`. If weight is positive and the
intermediate equals current, it applies double `nextafter(current, target)`.
Only then does it store float. These are standard math-library consumers,
not justification for copying the original library implementations.

Measurement includes a row when `!(double(layout) < 0.0001)`. This includes
equality and preserves the original unordered-comparison behavior. Rendering
instead requires `double(visual) > 0.0001`. Rendering uses the unscaled natural
row when visual exceeds `0.9999`, and otherwise scales the whole natural row
about its center. The animation is geometric, not a text-opacity fade.

## Stack Geometry

The title is always first. The animated order is login wrapper, Connecting,
LoggingIn, Loading, nickname, passkey-required, and Ready. The total animated
stack height is the title's natural height plus
the included rows' layout-scaled heights, followed by 60 logical pixels.
`f2234` performs the additions in that order.

The login wrapper includes a leading 20px before the login widget. The login
widget itself has its own separate 20px gap after Guest. The wrapper's leading
20px therefore participates in both the layout-height transition and the
wrapper-center visual scaling. It is not an independent title-to-Connecting
gap.

Connecting is 48px outlined text, with natural height
`float(double(48.0f) * 1.4)`. There is no extra gap between the title and
Connecting when the login wrapper has disappeared.

The title does not have an independently eased y coordinate. The parent
recenters the whole animated stack each frame. While login's visual scale
collapses but its layout remains full, the new Connecting layout expands
below it and moves the title up. Once login's visual value reaches its
threshold, login's layout collapses and moves the title down.

At 1280x720/DPR1, the root scale is `0.699999988079071`, and the logical
viewport is 1829x1029. The stable post-selection rows are:

| Output | Font | Local Text Origin | Framebuffer Translation |
| --- | ---: | --- | --- |
| `florr.io` | 80 | `(147.3599854, 86)` | `(536.9979858, 276.4299927)` |
| `Connecting...` | 48 | `(158.5279541, 51.5999985)` | `(529.1804199, 354.8299866)` |
| Copyright | 12 | `(56.0419388, 12.8999996)` | `(600.9206543, 699.2999878)` |

The title/Connecting stack is `112 + 67.2 + 60` logical pixels high. Its top
is 394.9 logical pixels. The stable title and Connecting translations match
that calculation after the original float operations. Text retains white fill,
black outline, and the original outlined-text renderer.

## Observed Transition Frames

The table records decoded canvas transforms, not the local argument values
in `state.labels`. Each frame uses its last nonempty command batch from
`state.commands` and the existing `decodeCanvasCommands` format decoder.
Local text origins alone do not establish final screen placement.

| Frame | Title Translation Y | Login Visual Scale | Connecting Scale | Connecting Translation Y |
| ---: | ---: | ---: | ---: | ---: |
| 7 | 207.2700043 | 0.699999988 | absent | absent |
| 8 | 189.3770447 | 0.290452808 | absent | absent |
| 9 | 185.0962524 | 0.120518349 | absent | absent |
| 10 | 184.0720825 | 0.050006997 | absent | absent |
| 11 | 183.8270721 | 0.020749534 | absent | absent |
| 12 | 183.7684326 | 0.008609658 | absent | absent |
| 13 | 183.7544250 | 0.003572428 | absent | absent |
| 14 | 183.7510681 | 0.001482317 | absent | absent |
| 15 | 183.7500000 | 0.000615062 | 0.409547180 | 457.2691956 |
| 16 | 183.7500000 | 0.000255209 | 0.579481602 | 451.5593872 |
| 17 | 183.7500000 | 0.000105895 | 0.649993002 | 449.1902161 |
| 18 | 183.7500000 | omitted | 0.679250479 | 448.2071533 |
| 19 | 254.2568207 | omitted | 0.691390336 | 377.2924500 |
| 20 | 271.1251831 | omitted | 0.696427584 | 360.2548218 |
| 21 | 275.1608582 | omitted | 0.698517680 | 356.1489563 |
| 22 | 276.1263733 | omitted | 0.699384928 | 355.1542969 |
| 23 | 276.3573608 | omitted | 0.699744761 | 354.9112244 |
| 24 | 276.4126282 | omitted | 0.699894071 | 354.8509216 |
| 25 onward | 276.4299927 | omitted | 0.699999988 | 354.8299866 |

The original also reveals four top-left group-zero toolbar items during this
transition: Settings, Account/Login, Changelog, and Discord. Their stable
framebuffer squares are 31.5px, corresponding to the recovered 45px logical
size. Stable center x coordinates are 22.75, 61.25, 99.75, and 138.25.

| Frame | First Center Y | Center X Coordinates |
| ---: | ---: | --- |
| 15 | 4.67852 | `22.75, 55.65038, 88.55077, 121.45115` |
| 18 | 13.24630 | `22.75, 58.30519, 93.86038, 129.41557` |
| 25 | 20.62843 | `22.75, 60.59261, 98.43523, 136.27783` |
| 30 | 22.02308 | `22.75, 61.02475, 99.29951, 137.57426` |
| 80 | 22.74998 | `22.75, 61.24999, 99.74998, 138.24997` |

The buttons are clipped while sliding down through the canvas top edge.
Settings' 16px tooltip has local origin `(35.0879745,17.2000008)`. Its alpha
is `0.1449707597` on frame 30, `0.02074237` on frame 40 with Settings selected,
and `0.49962318` on frame 80 after Escape closes the page while hover remains.
The frame-80 command stream can still contain nearly transparent/offscreen
Settings-panel output; screenshot appearance, not command presence alone,
establishes whether the page is visibly open.

## Recovered Row Core

`client/ui/row_transition.{hpp,cpp}` expresses the two progress values,
first-update latch, thresholds, operation order, and timing categories with
typed fields and standard `std::expm1` / `std::nextafter`. It is used by the
browser title scene. Original clocks and stage selection remain separate
consumer responsibilities.

`tools/client/recovery/row-transition-probe.mjs` appends seven observers from
unchanged complete update instruction slices of `f2238`, and exports the
unchanged capability updater `f3610`. All 7,572 original function bodies and
all sections outside function declarations, exports, and code are
hash-preserved. No original function is redirected or replaced. The
controlled clock, selected stage, first-view flags, and account/passkey
preconditions are explicit fixture inputs.

The 25,680 original-vs-native and original-vs-Emscripten cases cover all eight
rows, float neighbors of both thresholds, signed zero, first update,
out-of-range and nonfinite progress, zero/negative/tiny/nonfinite elapsed
time, float narrowing of elapsed time, and 120-frame open/close reversals.
The comparisons normalize only NaN payload bits; all finite float bits match.
Native compilation uses `-ffp-contract=off`, matching the separate multiply
and add operations in the original Wasm. Enabling native fused multiply-add
can change a tiny prompt result by one float ULP.

Retained report: `reports/client/row-transition-20261229/report.json`, SHA-256
`f9d8e34111dcec6be2914b81a6eff7eb5fbbcac82b3553264267224df3fe207e`.
The report contains observer instruction/body identities, case digest, and
all observations. Tests are `row-transition-core.test.cpp` and
`row-transition-probe.test.mjs`.

This differential scope is row updates only. It does not accept complete
parent geometry, child rendering, pointer/key actions, browser clock
lifecycle, or account authorization. In particular, a parent's horizontal
alignment uses the layout-scaled measured width; its inner visual transform
uses the child's unscaled natural center. A generic center transform must
not silently replace that two-step composition.

## Validation Boundary

The natural original-browser run has no browser errors
and no opened WebSocket. Discovery failures/retries occur on frames
0, 8, 25, 54, and 97. Native profile readiness remains false. The observed
title/toolbar transition and Settings open/close behavior must not be reported
as successful authorization, a complete homepage, or production replacement.

See [guest-transition-evidence.md](guest-transition-evidence.md) for the
immediate native Guest intent and stage-selector boundary, and
[home-root-evidence.md](home-root-evidence.md) for the toolbar's exact static
placement/tooltip contracts.
