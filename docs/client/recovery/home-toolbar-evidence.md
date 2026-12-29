# Home Toolbar Descriptor Evidence

This is a static recovery record for the homepage toolbar. It does not add a
renderer, HTML controls, or a second display surface. The goal is to preserve
the original descriptor semantics so the existing Emscripten/client display
path can be reconnected without hard-coded heap offsets.

## Source Identity

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JS: `reference/52618cae/client.js`, SHA-256
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Decoded WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
- Existing independent REA identity evidence:
  `ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.

The descriptor initializer is `f1633` (WAT lines 639056 onward), not `f588`.
The twelve descriptor copies are built in WAT lines 641990-645900. All
conclusions in this file are static observations from the original Wasm/JS;
the original functions were not executed.

## Descriptor Schema

Each entry is a typed toolbar descriptor. The original object stride is 808
bytes, but that layout is evidence only and is not an implementation contract.
The recovered semantic fields are:

| Semantic field | Original role |
| --- | --- |
| `page` | Page ID selected by the toolbar. |
| `group` | Toolbar group: `1` for the first three entries, `0` for the remaining nine. |
| `title` | Rich-text/title provider returning the localized label. |
| `category` | Eligibility category passed to `f664`. |
| `color` | RGB color provider writing the current color. |
| `icon` | Icon renderer receiving the drawing context and icon parameters. |
| `visibility` | Group-1 visibility/keep-open predicate. |
| `eligibility` | Additional per-entry eligibility predicate. |
| `attention` | Attention/notification predicate used by Changelog. |
| `pulse` | Attention/pulse predicate used by Craft and Talent. |
| `activate` | Optional command callback. |
| `count` | Optional count/badge provider; this is not an activation callback. |
| `shortcut` | Native shortcut scancode, when enabled. |
| `shortcutEnabled` | Whether the shortcut is active. |
| `alpha` | Animated visibility alpha. |
| `input` | Button/input state object used by pointer and keyboard activation. |
| `attentionPhase` | Animated attention phase used by the icon/label animation. |

`f3969` consumes these fields in the root toolbar loop. Group 0 is iterated
from WAT line 1719157 and skips entries whose `group` is not zero. Group 1 is
iterated from line 1721183 and uses `visibility`, `category`, and
`eligibility` before drawing or activating an entry.

## Exact Twelve-Entry Mapping

`slot` is the original element-table order. Function numbers are Wasm function
indices and are included to make the evidence auditable; candidate code should
expose the typed semantics above instead of depending on those indices.

| Slot | Name/key | Page | Group | Category | Title | Color | Icon | Other callbacks | Shortcut |
| ---: | --- | ---: | ---: | ---: | --- | --- | --- | --- | --- |
| 0 | Craft (dynamic title) | 5 | 1 | 0 | `f7807` | `f7814` | `f7817` | visibility `f2559`; eligibility `f7782`; pulse `f7787` | `C` (native 6), enabled |
| 1 | Talent, `UI/Talent/Title` | 7 | 1 | 0 | `f7748` | `f7755` | `f7766` | visibility `f7743`; eligibility `f7729`; pulse `f7733`; count `f7738` | `X` (native 27), enabled |
| 2 | Inventory, `UI/Inventory/Title` | 4 | 1 | 0 | `f7701` | `f7711` | `f7722` | visibility `f2559`; eligibility `f7690` | `Z` (native 29), enabled |
| 3 | Settings, `UI/Settings/Title` | 1 | 0 | 0 | `f7669` | `f7677` | `f7679` | none | none |
| 4 | Account/Login, `UI/Login/Title` | 2 | 0 | 2 | `f7641` | `f7652` | `f7662` | none | none |
| 5 | Achievements, `UI/Achievements/Title` | 10 | 0 | 1 | `f7609` | `f7620` | `f7630` | none | none |
| 6 | Guild, `UI/Guild/Title` | 9 | 0 | 1 | `f7578` | `f7588` | `f7599` | none | none |
| 7 | Mob Gallery, `UI/MobGallery/Title` | 6 | 0 | 1 | `f7557` | `f7568` | `f7548` | eligibility `f7538` | none |
| 8 | Shop, `UI/Shop/Title` | 8 | 0 | 1 | `f7519` | `f7528` | `f7509` | visibility `f7500`; eligibility `f7491` | none |
| 9 | Changelog, `UI/Changelog/Title` | 3 | 0 | 2 | `f7471` | `f7481` | `f7460` | attention `f7450` | none |
| 10 | Discord, `UI/Social/Discord` | 0 | 0 | 2 | `f7429` | `f7440` | `f7422` | activate `f7412` | none |
| 11 | QQ, `UI/Social/QQ` | 0 | 0 | 2 | `f7393` | `f7403` | `f7383` | eligibility `f7363`; activate `f7373` | none |

The first three entries are the only group-1 entries. The remaining entries
are group 0, including the two page-0 social commands. Page 0 therefore means
“run a command without changing the selected page,” not “open a page named
home.”

### Dynamic Craft Title

`f7807` obtains the current craft strategy object and calls its virtual title
provider. The initial strategy installed by `f1633` uses vtable entry `f7038`,
which resolves `UI/Craft/Title`. Other strategy replacements are present in
the binary, so a candidate should model the title as a strategy/provider, not
as a permanently hard-coded string.

### Social Actions

- `f7412` opens `https://discord.com/invite/TRMtDSE` in a new browser window via
  the original JS selector `4615539`.
- `f7373` opens `https://qm.qq.com/q/5dMiUwLocg` through the same selector.
- `f7363` calls JS selector `4632750`, whose implementation is
  `window.navigator.language.slice(0, 2) == "zh"`. QQ visibility therefore
  follows the browser language prefix, not the selected in-game locale.

## Keyboard Shortcuts

The shortcut names are proven from the original host translation, not inferred
from a candidate enum:

1. JS callback `Nb` stores the DOM `event.keyCode`.
2. WAT keyboard registration installs `f3039`.
3. `f3039` indexes the original DOM-key table and passes the resulting native
   code to `f1134`.
4. `f1134` creates native keydown/keyup events; the native scancode is stored
   in the event.
5. `f1927` turns the first keydown into held and one-frame pressed state.
6. `f3969` consumes the pressed state while evaluating toolbar activation.

The exact mappings are:

| DOM key | Native code | Toolbar behavior |
| --- | ---: | --- |
| `C` (`keyCode` 67) | 6 | Activates Craft. |
| `X` (`keyCode` 88) | 27 | Activates Talent. |
| `Z` (`keyCode` 90) | 29 | Activates Inventory. |
| `Escape` (`keyCode` 27) | 41 | Global settings shortcut. |

The settings shortcut is handled separately at WAT lines 1718499-1718509:
current page `0` becomes settings page `1`, and any nonzero current page becomes
home page `0`.

## Root Activation And Rendering Semantics

The root toolbar code has two related paths:

- Group 0 activation (WAT lines 1719718-1719772) first checks input
  generation/activation and global focus/current-page gates. A nonzero page
  selects itself when closed and returns to home when already selected. A
  page-0 descriptor does not change selection; its optional `activate` callback
  still runs.
- Group 1 activation (around lines 1721350-1721420) applies the same
  page-toggle/command rule after `f664(category)` and `eligibility` checks.
  `visibility` can suppress the group-1 entry before those operations.

For rendering, the root calls `title`, `color`, and `icon` providers only after
the entry passes the relevant group and alpha checks. `alpha` is updated with
time-based interpolation. Group 0 advances `attentionPhase` from the
`attention` predicate (`+32`), with selected nonzero pages suppressing it;
Changelog uses this path for scale and rotation. Group 1 separately uses the
`pulse` predicate (`+36`, Craft and Talent) to request the `f763` overlay after
its icon, badge, and shortcut label. Group 0 does not call descriptor
`visibility`, even for Shop's populated `f7500` callback.

The recovered easing, geometry, provider order, and attention update are in
[home-root-evidence.md](home-root-evidence.md). Exact callback/table slots and
the icon/provider recovery boundaries are in
[home-toolbar-provider-map.md](home-toolbar-provider-map.md).

## Eligibility And Notification Boundaries

The following facts are observed but intentionally not renamed beyond their
stable roles:

- `f664` dispatches category `0`, `1`, or `2`. Category 0 returns true.
  Category 1 depends on `!f891()`. Category 2 returns true when `f891()` is
  true; otherwise it applies additional latch/current-scene checks.
  [home-authorization-gates-evidence.md](home-authorization-gates-evidence.md)
  records the exact typed predicates and a 512-snapshot original-Wasm
  differential. The underlying flags' full domain meanings remain unresolved.
- `f2559`, `f7743`, `f7729`, `f7782`, `f7690`, `f7538`, `f7491`, and `f7500`
  read world, profile, tutorial, inventory, gallery, and shop state. Their
  high-level predicates are only partially named by the shipped code, so they
  must not be replaced with guessed “ready” or “in game” booleans.
- `f7738` writes an optional count/badge result through `f906`; it is not an
  action callback.
- `f7450` reads persisted `changelog` data and compares current changelog
  strings. Its group-zero attention consumer is recovered; complete
  persistence ownership and other page consumers still need a focused trace.
- The descriptor table contains animated alpha and attention phase values, but
  this evidence does not establish the complete frame clock, interpolation
  chain, or icon-specific animation geometry. The bounded root transition
  constants are now recorded separately in `home-root-evidence.md`.

## Candidate Implementation

`client/ui/home_toolbar.*` implements the twelve-entry metadata registry,
nullable typed provider interfaces, page-toggle dispatch, page-0 command
semantics, and candidate-owned animation values. The title keys and social
URLs are data, not installed localization/icon providers or browser actions.
`client/ui/home_root.*` now provides the bounded group-zero attention update,
tooltip transition, and toolbar placement/button adapter. It is not a full
root renderer and is not frame-loop bound.

The activation contract keeps pointer and keyboard paths separate. A pointer
release requires a matching input generation. A shortcut activation instead
requires that descriptor's enabled shortcut; it does not depend on the
pointer generation. The caller must first resolve root focus/current-page
gates and the category gate. Group-1 visibility and per-item eligibility
callbacks are checked by the model. Native-code lookup uses the model's
current descriptors, including changed or disabled shortcut assignments.

The standalone core test and generated Emscripten browser-runtime tests cover
the metadata, activation gates, provider callback dispatch, reset, shortcut
configuration, and bounded group-0 alpha helper. The browser fixture also
queries these exports without adding visible controls.

## Remaining Integration

Actual localized title/icon providers, QQ browser-language predicate, social
`window.open` actions, full category and notification predicates, frame-loop
binding, and all page renderers remain unimplemented by this registry. Fixed
color providers and bounded root animation/layout now have separate semantic
modules. The provider map distinguishes statically identified original
callbacks from installed candidate behavior. No toolbar or homepage is
displayed by this registry alone.

The next integration must recover those consumers and wire the original
display semantics through the Emscripten runtime. It must not invent page
renderers or collapse unresolved predicates into guessed Ready/login flags.
