# Settings Shared Chrome

This is an evidence document, not the recovery progress ledger. The accepted
boundary is the shared Settings title, close control and four-tab subtree.
Selected page contents and the outer wrapper are not accepted here.

## Artifact Identity

Original build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.

| Input | SHA-256 |
| --- | --- |
| `reference/52618cae/client.wasm` | `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42` |
| `reference/52618cae/client.js` | `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef` |
| Retained WABT 1.0.41 decompile | `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e` |
| Retained WABT 1.0.41 WAT | `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5` |

The decompile at `/private/tmp/florr-client-52618cae.dcmp` is a navigation aid,
not recovered source. `agent/client-analysis/index.py`, its instruction index
and the retained WAT supply exact branch, constant and operation-order checks.
Original offsets are confined to independent probes.

## Original Evidence

| Function | Observed Responsibility |
| --- | --- |
| `f2188` | Construct descriptors, logical selection and shared wrapper. |
| `f2186` | Advance panel motion, draw, then commit requested tab and notify. |
| `f882`, `f2189`, `f842` | Own descriptor strings and copy selected title text. |
| `f2139`, `f3784`, `f3785` | Measure and draw tab cells, including per-cell culling. |
| `f2140` | Measure the title and right-aligned close control. |
| `f2141`, `f3789`, `f3790`, `f3791` | Invalidate, measure and draw the shared stack. |
| `f759` | Draw the close button and immutable mirrored path geometry. |
| `f3799`, `f3800`, `f3801` | Outer wrapper, observed separately with empty content. |

The unchanged original `f3790` invokes the close renderer before checking the
current input generation, completed release/touch state and wrapper page
identity. It only clears the current page when that identity still matches.
Tab cells store a requested index before drawing their current selected state.
`f2186` commits it only after the complete wrapper render.

The independent original fixture constructs four descriptors with an original
empty child and controlled source color `[80,120,160]`. It exports selected
functions without changing any of the 7,572 original bodies. Its report is
`reports/client/settings-wrapper-original-20261229/report.json` (32 cases).
It establishes neither natural Settings entry nor full page behavior.

## Candidate Boundary

`client/ui/settings_chrome.{hpp,cpp}` expresses this subtree with named C++
state, owned `MeasuredText`, `ButtonControl`, `InputRegistry` and
`CanvasCommands`. It does not recreate original object layouts or virtual
tables. Its public render input carries an affine transform, surface, colors,
interactivity and an optional local culling clip.

The title uses 24px text with the existing 0.12 outline measurement/drawing
path. The close side is 25px on the desktop branch and 50px on the touch
branch. The shared title row is padded by 10px; the tab strip is 50px tall.
Tabs are 100x30, separated by a 110px cell advance, with a leading 5px offset
inside each cell. The trailing stack spacer is 5px. The narrow/inverted
constraint expressions and their float ordering are retained.

Close curves are immutable extracted resource data. The candidate uses the
existing typed path API and native Canvas/Path2D execution, not a handwritten
curve, clipping or stroke engine. The path is created once and reused.
`release()` forgets all five caller-owned input targets and releases its path.
The component is deliberately not copyable or movable because the registry
keeps target pointers.

`commit_tab_selection()` returns a new selection only after drawing.
`take_close_request()` consumes the pending close edge. `close_settings_page`
contains the current-page identity gate. The integrating owner remains
responsible for panel animation, global focus suppression, selected content,
page invalidation and calling these methods in the original order.

## Differential Validation

Command:

```sh
node tools/client/recovery/settings-chrome-probe.mjs \
  --out reports/client/settings-chrome-differential-20261229-v2.json
node --test tests/client/settings-chrome-probe.test.mjs
```

The report passes 82 original/candidate cases with zero mismatches:

- Desktop and touch branches, all four selected tabs.
- Nine fixed, narrow and inverted min/max constraint sets.
- Five culling clips for each input-layout branch.
- All six measured floats, normalized outlined text and rounded rectangles.
- Close resource geometry, nonzero fill rule and both affine transforms.
- The tab-strip backdrop geometry and color.

It uses an explicit text metric of Unicode codepoint count times half the font
size. It is not a browser font or pixel comparison. The source command streams
and candidate source hashes are retained in the report.

The first differential is retained as
`settings-chrome-differential-20261229-v1.json`: 78 of 82 cases failed. Most
resource differences were the original mirror's positive zero versus unary
negation's negative zero. Three drawing differences exposed missing per-cell
culling. The candidate now retains `0.0f - axis` and culls each measured tab
cell. Padded title-row height, not unpadded child height, is subtracted before
measuring remaining tab constraints.

Passing v2 report SHA-256:
`f07c4bdefd8017706b1f0cf6605948685cb4f0387b90e1942992009f23b24cba`.

## Core And Lifetime Checks

`tests/client/settings-chrome-core.test.cpp` passes strict native O2,
ASan/UBSan and pinned Emscripten O2/Node with a 1MiB stack, stack-overflow
checks and `EM_FROZEN_CACHE=1`. Coverage includes owned labels and refresh,
desktop/touch geometry, affine natural mouse press/release, delayed selection
commit, consumed close requests, current-page identity, disabled and culled
controls, repeated-frame path reuse and registry teardown.

Compile this test with `CLIENT_CLEAN_BROWSER_RUNTIME=1` and these sources:

```text
client/ui/settings_chrome.cpp
client/ui/button.cpp
client/ui/checkbox.cpp
client/render/canvas_commands.cpp
client/render/text_measurement.cpp
client/render/vector_icon_path.cpp
client/input/registry.cpp
client/input/rectangle.cpp
```

The same list is exported as `settingsChromeSources` by the differential tool.
The native tests exercise candidate pointer routing; an original-function
release fixture has not yet compared this interaction path dynamically.

## Open Boundaries

This does not accept the complete Settings page or homepage. Remaining work
includes the full outer wrapper and background/focus lifetime, Game/Graphics/
Controls content, Credits, scrolling, expanded dropdowns, local persistence,
settings/server synchronization from natural controls and realm reconnect.
There is no new Settings browser screenshot, natural menu click or production
selection in this evidence.

The smallest next integration is to retain an owner for the recovered panel
motion and chrome, finish the original outer wrapper and selected content,
then connect it to the existing typed toolbar action. A chrome-only screen
must not be presented as a recovered complete Settings page.
