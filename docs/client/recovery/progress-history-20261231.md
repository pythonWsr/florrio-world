# Historical Client Recovery

Archived on 2026-12-31. This preserves the preceding progress record, including
superseded scope and candidate statements. See the repository-root `RECOVERY.md`
for current status. Paths in this historical record are relative to the
repository root unless explicitly stated otherwise.

Active requirements: [agent/AGENTS.md](agent/AGENTS.md), version 4.
Target: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
Last update: 2026-12-30, Asia/Shanghai.
Current user scope is the complete homepage and original authorization flow.
Ready/gameplay entry is not required for this homepage acceptance.

## Acceptance

| Stage | Status | Verified Boundary |
| --- | --- | --- |
| 1A: Offline Homepage And I/O | In progress | Clean candidate startup, title/login text, scrolling grass, natural Guest click and resize passed at desktop, DPR2 and phone. Settings passes its four tabs, scrolling, checkboxes, Quality persistence, Realm reconnect preparation, Credits links and close. Changelog now has a shared lazy source owner, parser/reveal/read-state differentials and three-viewport natural-input regression, not complete original-page equivalence. Complete homepage and the other pages have not passed. |
| 1B: Hello And Authorization | In progress | The current server independently accepted fresh Hello, Guest initialization, homepage snapshots and same-owner resume at three viewports. Project-preview HTTP verification, real 401 rejection and HTTP/native isolation passed. Original OAuth2 startup, discovery and complete Account UI remain incomplete; server interoperability does not establish original authorization equivalence. |
| 2: Enter Game | Not passed | Deferred by current homepage scope: Ready entry, map/self/other-entity drawing, movement, camera following, removals and disconnect behavior. |
| 3: Complete Rendering | Not passed | Existing bounded renderer tests are not full-scene acceptance. |
| 4: Remaining Semantics | Not passed | Unknown callbacks, pages, lifetimes and library equivalence remain. |

Production still selects the frozen client. No new display is added to it.
Subsystem fixtures, simulated inputs and isolated original-function probes do
not establish homepage or live server acceptance.

## Latest Semantic Continuation

The shared registry now owns independent wheel and non-text focus targets,
with activation edge/held flags distinct from focus identity. Settings,
Changelog and dropdown scrolling use these routed facts. Dropdowns retain
their four-owner subtree, Enter commit/focus advance, expanded latch,
new-click activation order and deferred-popup clip ownership. The old global
Enter commit, mouse-release popup selection and geometric dismissal paths
are removed. Native C++ containers and named state remain the production
model; original memory coordinates exist only in analysis fixtures.

The unchanged-original observer passes 42 scenarios / 159 frames, and the
whole original dropdown control passes 2,880 cases, each with zero mismatches
under native, ASan/UBSan and pinned Emscripten. Static eligibility is the
accepted boundary; mutating eligibility callbacks, text focus/IME and
arbitrary input paths remain open. Evidence:
[Focus And Dropdown Input](docs/client/recovery/home-focus-dropdown-evidence.md).

Recovered homepage view references now retain their complete pending identities
when the target is absent or deleted, bind on later exact-identity arrival, and
ignore alternate generations. Sparse vector edits release only replaced/removed
entries. A typed reverse index updates only affected references. The component's
three scene bytes have full/sparse/default lifetime recovery with neutral names.
All 32 scenarios / 1,324 frames match unchanged original execution in native,
ASan/UBSan and pinned SDK targets. Existing world/view regressions also pass.
See [Reference Lifetimes](docs/client/recovery/home-world-lifetime-evidence.md).

The new stored-account command 28 owner/parser passes 22 original comparisons per
runtime, including skip, partial parse, passkey removal and storage-failure order.
Required loading/encoding/resource capabilities remain explicit and unresolved;
there is no browser success fallback. The isolated session-transition owner
passes 2,014 original instruction-slice comparisons per runtime for its predicate,
float arithmetic and surface threshold. Its external latches and renderer remain
unwired. Both modules are registered without claiming browser integration.
See [Account Boundary](docs/client/recovery/authorization-next-boundary-20261230.md)
and [Session Boundary](docs/client/recovery/stage2-entry-boundary-20261230.md).

The shared rarity palette, command 92 writer and badge renderer also have
retained comparisons: respectively 2,563 cases, 148 cases and
477 scenarios / 1,054 frames per runtime, all zero mismatches. Seven focused
regressions pass. Complete Inventory/page ownership and original authorization
are still open. They are included in the explicit source list below without
claiming complete browser integration; no production switch has occurred.

The stored-account startup owner, card background/frame/cache owner and
socket/scene/camera semantics are also compiled as isolated high-level modules.
Their retained native/sanitizer/SDK comparisons respectively cover 341 cases,
351 scenarios / 577 draws, and 4,872 comparisons, all zero mismatches.
The trusted stored-record verification capability is still unavailable to
the browser; no replacement verifier, success fallback or protection bypass
has been introduced.

## Current Candidate

| Configuration | Directory | Wasm SHA-256 |
| --- | --- | --- |
| Diagnostic | `build/client/home-focus-dropdown-diagnostic-20261230-v1` | `85ff43d6b445329e98c9b7e6b6d338204b0ba267d14e3a5fbcb36f4c214ade95` |
| Release | `build/client/home-focus-dropdown-release-20261230-v1` | `127f535a3abec2da6c4ab372e6874a2f0cecdeafe95ff7e2e36eff6a12676fb7` |

Each manifest has 142 translation units, 317 inputs and 1,233 compiler/link
dependencies. Both artifacts and all recorded inputs/dependencies were
rehashed with no drift. Runtime client delivery remains generated
`client.mjs` and `client.wasm` only. JS SHA-256:
`8177f2d6c50f63de81d0c62276e3ae31316aeb19074ca665ff751c2c484cfcb8`
(diagnostic),
`1456df26374fbf2a65fc3cef9f3812f632cbee32196e0314089bea4ffb6b10a8`
(release).

Validation completed against these exact artifacts:

- Retained build/owner/runner/preview/Canvas/I/O and new dropdown-control
  regressions: 214/214, no skips, exit 0.
  `reports/client/home-focus-dropdown-retained-browser-20261230-v2.log`.
- Offline startup, changing pixels and trusted Guest touch: three viewports,
  exit 0. `reports/client/home-focus-dropdown-offline-20261230-v2/report.json`.
- Natural Settings: desktop, DPR2, rotated phone and Chinese toolbar
  environment, exit 0. Desktop checks repeated control press and focused
  ArrowDown/Enter commit; phone uses held trusted touch for controls and rows.
  Preference saves, checkbox round trips, Realm reconnect, Credits and close
  pass. `reports/client/home-focus-dropdown-settings-20261230-v4/report.json`.
- Natural Changelog wheel/touch/close/reopen/resize/read-state regression:
  four viewports, exit 0.
  `reports/client/home-focus-dropdown-changelog-20261230-v1/report.json`.
- Independent registry, dropdown and Settings-page core programs pass native
  ASan/UBSan. Desktop/phone offline, popup, Credits and live-preview screenshots
  were inspected. No Ready action occurred.

Earlier attempts are retained, not counted as passes: sandbox localhost
listen failures, the 15-second native startup timeout, and a phone check
that incorrectly used mouse focus in touch mode. The corrected check uses
trusted touch and a configurable 120-second native startup allowance.
No production client change was needed after the builds above.

```sh
node tools/client/recovery/home-server.mjs \
  --candidate build/client/home-focus-dropdown-release-20261230-v1 \
  --native build/world_host_dev --port 0 --native-timeout-ms 120000
```

Current inspected preview: `http://localhost:55460/`.
Choose Guest, open Settings, switch to Graphics, repeat the Quality press,
then use ArrowDown and Enter on desktop. Phone controls use real touch.
Do not click Ready. The native host is an interoperability target, never
the source of recovered behavior.

Complete homepage/pixel equivalence and original authorization remain
unaccepted. Inventory, Craft, Gallery, Talent, Shop, Guild and Achievements
still lack complete page owners; production remains frozen. See
[Homepage Coverage](docs/client/recovery/homepage-coverage.md).

### Previous Grouped-Quantity Candidate

That browser candidate added the shared compact-number formatter
used by card badges, following the card's enclosing quantity drawing branch:
independent alpha motion, live quantity rereads, formatting,
centered/rotated text drawing and parent-alpha restoration.
It composes the recovered high-level card, text and motion owners, without
production heap layouts or replacement standard libraries. The complete
card and Inventory page remain unwired.

| Configuration | Directory | Wasm SHA-256 |
| --- | --- | --- |
| Diagnostic | `build/client/grouped-quantity-diagnostic-20261230-v1` | `2afbead35c02fa6e60d7d0d7f50073a695d7e3c518bf15eea46fab1b27ee6285` |
| Release | `build/client/grouped-quantity-release-20261230-v1` | `604ac4fa38407ec95e844086b421839733bd1d1aebb612969d0d5381e2ce8cae` |

All 700 quantity drawings match unchanged original instructions in native,
ASan/UBSan and pinned Emscripten. Independent SDK/sanitizer core assertions
pass. The final retained browser and preview suite passes 213/213:
`reports/client/grouped-quantity-retained-browser-20261230-v1.log`. Offline
startup, embedded assets, changing pixels and trusted Guest touch pass
desktop, DPR2 and rotated phone; screenshots were inspected.

Both manifests have 132 translation units and 1,212 dependencies. Delivery
remains generated `client.mjs` and `client.wasm`; release linking removes
unwired card code. The JS hashes remain
`8177f2d6c50f63de81d0c62276e3ae31316aeb19074ca665ff751c2c484cfcb8`
(diagnostic) and
`1456df26374fbf2a65fc3cef9f3812f632cbee32196e0314089bea4ffb6b10a8`
(release).
Evidence: [Quantity Drawing](docs/client/recovery/petal-card-quantity-renderer-evidence.md),
[Shared Petal Card](docs/client/recovery/petal-card-evidence.md).

The subsequent `ui/grouped_quantity.*` continuation restores the distinct
unsigned-64-bit cached compact-number formatter used by badges. All 6,708
SDK outputs match the whole original function. Native/sanitizer reports
retain one calibrated Darwin libc negative-NaN spelling difference each;
they are not zero-mismatch runs. Core assertions and three focused original
regressions pass. Both browser rebuilds and the offline/trusted-touch check
complete with exit 0; the latter covers three viewports with inspected
screenshots: `reports/client/grouped-quantity-offline-20261230-v1/report.json`.
Evidence:
[Grouped Quantity](docs/client/recovery/grouped-quantity-evidence.md).

The older full core continuation was deliberately stopped after 30 Node tests
and 67 Emscripten programs passed, with no recorded failure. Its exit 143 is
not a full pass: `reports/client/petal-card-text-core-20261230-v1.log`.
The new quantity-renderer and grouped-formatter SDK/sanitizer core programs
passed independently; the historical completed full run below remains historical.

No new visible Inventory functionality, complete homepage, original
authorization acceptance, Ready action or production switch is claimed.

```sh
node tools/client/recovery/home-server.mjs \
  --candidate build/client/grouped-quantity-release-20261230-v1 \
  --native build/world_host_dev --port 0 --native-timeout-ms 120000
```

Historical inspected preview: `http://localhost:55260/`. The older quantity preview
on port 49904 is stopped. No Ready action occurred.

### Previous Floating-Circle Candidate

The latest continuation wires the recovered floating-petal owner
into the real homepage, after scrolling grass and before title drawing. It
now covers the six original circle paths for types 1, 2, 5, 7, 10 and 12,
including all ten rarities, exact radii/colors and constructor RNG behavior. It
uses logical viewport dimensions, the scaled parent affine, installed profile
inventory (also when stale) and the shared startup clock origin. Production
random seeding uses Emscripten/libc++ `std::random_device("/dev/urandom")`;
only tests install the typed deterministic host. Unsupported eligible inventory
is reported and rejects the petal frame before mutation; no replacement pool
or substitute renderer is used.

| Configuration | Directory | Wasm SHA-256 |
| --- | --- | --- |
| Diagnostic | `build/client/home-floating-circles-diagnostic-20261230-v1` | `4716352b1f5dbf0ce8086a531577735e07a15e8947a2faf5fc7471b36274a4ad` |
| Release | `build/client/home-floating-circles-release-20261230-v1` | `ca2e2c3624a63660dc5ced9279da27ced6ea0424f243de35c761ccba10b9ad75` |

Release JS SHA-256:
`1456df26374fbf2a65fc3cef9f3812f632cbee32196e0314089bea4ffb6b10a8`.
Diagnostic JS SHA-256:
`8177f2d6c50f63de81d0c62276e3ae31316aeb19074ca665ff751c2c484cfcb8`.
Each manifest lists 128 translation units and 1,203 dependencies. Runtime
client artifacts remain generated `client.mjs` and `client.wasm`.

The original collection probe now passes 352 scenarios / 3,547 frames and
690 threshold comparisons per native, ASan/UBSan and pinned-SDK target.
All 40 new type/rarity pairs are actually selected in four deterministic
scenarios apiece. The real-owner differential covers 108 scenarios /
1,296 frames across both artifacts, comparing complete petal command
subsequences and final RNG state. The retained full browser suite passes
209/209. Offline startup and trusted Guest touch pass desktop, DPR2 and
rotated phone. Reports:
`reports/client/home-floating-circles-differential-{native,sanitized,sdk}-20261230-v1.json`,
`reports/client/home-floating-circles-retained-browser-20261230-v1.log` and
`reports/client/home-floating-circles-offline-20261230-v2/report.json`.
Desktop and phone screenshots were inspected.
The v1 browser attempt was blocked at sandbox HTTP listen; the approved v2
is the counted run. Strict native, ASan/UBSan and pinned-SDK core programs pass.

```sh
node tools/client/recovery/home-server.mjs \
  --candidate build/client/home-floating-circles-release-20261230-v1 \
  --native build/world_host_dev --port 0
```

Previous preview: `http://localhost:65052/`. No Ready action occurred.
Other petal constructors/renderers, secondary biome backgrounds and shared
RNG ordering with unrecovered widgets remain open. This is bounded homepage
integration, not complete animation, authorization or production acceptance.
See [Floating Petals](docs/client/recovery/home-floating-petals-evidence.md).

### Previous Shared-Card Candidate

The latest continuation restores isolated Inventory semantic foundations,
without wiring an incomplete page into the homepage. It adds verified
utf8proc reuse, localized type ordering, persistent search texts, used
quantities, both persistent content stores, the cell eligibility/scale
prefix, both type/rarity content-layout owners, independent shared-card
motion channels, title translation/visible-dirty gates/fitting/placement/drawing,
the shared tooltip/card quantity formatter,
quantity label composition/cache invalidation and placement operands. Cell state is owned in
`ui/inventory_cell.*`, separately from the content container, and both
layouts reuse a typed square-grid measurer. No production heap layout or handwritten standard
library replacement is introduced. Recovery uses only the frozen original,
not current server implementation.
The shared measured-text renderer now preserves per-draw font-bound calls
and their command order, signed-zero coordinates and NUL-terminated command
text. The title draw wrapper is still isolated from the incomplete page.

| Configuration | Directory | Wasm SHA-256 |
| --- | --- | --- |
| Diagnostic | `build/client/petal-card-diagnostic-20261230-v5` | `2d5021e9a3234beecbe13a1176038e5e68942506ca9c4693b60701dabd5775de` |
| Release | `build/client/petal-card-release-20261230-v5` | `354ffb5a2cd79bc24dd953d66e6d6d1cd68867d68ae84d2be03e7d405c5cefe4` |

Release JS SHA-256:
`7939e6569607a18d1a1edb0856119822a412f926c370084ef46e17ed8fda078b`.
Diagnostic JS SHA-256:
`e8a1fad1c62728e4ecdba7ece9c6e724c60e33b411e4ef80cf06511a1d912177`.
Each manifest lists 127 translation units and 1,201 dependencies. The only
runtime client artifacts remain generated `client.mjs` and `client.wasm`.
Release removes the unwired Inventory code; its Wasm changes because the
shared text path and Canvas writer are active dependencies. This is not new visible Inventory
functionality or complete homepage acceptance.

```sh
node tools/client/recovery/home-server.mjs \
  --candidate build/client/petal-card-release-20261230-v5 \
  --native build/world_host_dev --port 0
```

Previous preview: `http://localhost:49963/`. Check the title/login choices,
hold/release Guest and resize; do not click Ready. The native host is an
independent interoperability target, never a restoration specification.

Verified semantic boundaries, each with zero mismatches in native,
ASan/UBSan and pinned Emscripten comparisons:

- Normalization: 1,191,776 inputs per target; five static utf8proc tables
  and 1,114,112 property records match. Selected-locale empty/error fallback
  now retries English while preserving diagnostics.
- Used quantities: 5,531 normal cases per target plus the matching
  unavailable-controller fatal branch. The original abort import followed
  by unreachable and candidate nonreturn are checked separately.
- Type ordering: 4,200 comparisons per target across seven locales,
  including full-petal translation arguments and invalidation.
- Search: 600,257 comparisons per target. Original name separators are
  NUL bytes, not spaces; vertical tab is not removed.
- Persistent content: 78 frames per target, verifying both stores and
  surviving scale state, including the original trailing-node retention.
- Cell prefix: 1,948 frames per target, exact double scale bits except NaN
  payloads, signed quantity gates, higher-rarity search and 160-frame motion.
- Type layout: 2,172 frames per target, whole original grid/backdrop functions,
  all ten cells, minimum-width wrapping and explicit cache invalidation.
- Rarity layout: 2,080 frames per target, whole original store/group/header/grid
  functions, retained caches, header rereads and title-without-member behavior.
- Shared card motion: 1,299 frames per target, independent float channels,
  exact original expm1/nextafter, signed quantity gates and skip retention.
- Title fitting: 740 fits per target, float outline quantization, strict double
  threshold, primed/unprimed width caches and ordered measurement calls.
- Title preparation: 1,075 states per target, full-petal localized arguments,
  hidden/dirty gates, retained text/font across clean frames, independent
  cache invalidation, length-delimited NUL text and exact local/parent affine
  placement. Original affine restoration is checked without invoking drawing.
- Measured text drawing: 620 draws per target, unchanged complete original
  drawing, per-stroke/fill bounds, command-positioned host calls, state restore,
  outline/cache gates, signed zero, color transforms and NUL command termination.
- Integrated title drawing: 1,078 states per target, contiguous original
  preparation/draw/affine-restore slice, exact commands, retained caches and
  bit-exact synchronized-transform suppression. The parent is non-raster.
- Quantity formatting: 6,680 outputs per target plus five matching nonreturn
  cases. Whole original execution verifies seven locales, standard parsing/
  printf, signed wrapping arithmetic, runtime grouping cache and 31-byte output.
- Quantity label: 2,024 comparisons per target, primary-before-secondary
  formatting, signed secondary gate, C-string prefixes, independent cache
  invalidation, font retention and exact placement operands.

Evidence and explicit limits:
[Inventory Foundation](docs/client/recovery/inventory-foundation-evidence.md),
[Inventory Layout](docs/client/recovery/inventory-layout-evidence.md),
[Shared Petal Card](docs/client/recovery/petal-card-evidence.md),
[Measured Text Drawing](docs/client/recovery/measured-text-draw-evidence.md),
[Text Normalization](docs/client/recovery/text-normalization-evidence.md),
[Homepage Coverage](docs/client/recovery/homepage-coverage.md).

The latest completed full core run exits 0 with 30 Node tests and 170 Emscripten
programs: `reports/client/petal-card-core-20261230-v5.log`.
It includes the extracted cell/layout and all four shared-card modules, including
the expanded title state/preparation core assertions. Separate title core programs
pass native ASan/UBSan and pinned SDK. The final retained diagnostic/release
build/owner/runner/packaging suite passes 115/115:
`reports/client/petal-card-retained-browser-20261230-v5.log`.
The relevant original probe group passes 9/9 before the final per-read profile
gate/fatal-test refinement; the final cell/used focused rerun passes 2/2:
`reports/client/inventory-cell-final-focused-probes-20261230-v3.log`.
The shared-card motion/title/quantity and retained Account-text original run
passes 6/6:
`reports/client/petal-card-focused-probes-20261230-v5.log`.

The release offline/trusted-touch check passes desktop, DPR2 and rotated
phone: `reports/client/inventory-cell-offline-20261230-v2/report.json`.
The new layout release also passes the mouse offline check at the same
three viewports: `reports/client/inventory-layout-offline-20261230-v1/report.json`.
The new shared-card release passes offline startup and trusted touch at those
same three viewports:
`reports/client/petal-card-offline-20261230-v8/report.json`.
Those browser bytes equal the final release. Desktop startup and
phone press screenshots were inspected. No Inventory screen
or original-pixel equivalence is asserted. The first browser attempt was
blocked by sandbox HTTP listen permissions; the approved run passed.
An SDK usage-probe pipe prematurely ended two runs; the final probe uses a
regular input file and all 5,531 cases plus fatal checking pass.

Next: shared Inventory card constructor/list lifecycle and dirty-marking callers,
image/surface caches, quantity/badge/tooltip
drawing, complete cell rendering and group-backdrop rendering,
then page/input/equip/drag ownership. Seven page owners, other floating
petal renderers, shared focus arbitration and full original authorization
remain incomplete. Production remains frozen; no Ready action occurred.

### Previous Scroll-Ownership Candidate

The latest candidate corrects Account and shared-scroller input behavior
from the original decompilation/WAT. Account has no scroll owner; its body
Canvas/input clip and invented scroll state are removed, and touch content
uses the original two-axis centering. Changelog now consumes real gesture
contacts with their signed-i64 IDs in both layouts. Physics uses shared
input facts/control mode, independently of device sizing. Settings shares
the correction that ordinary mouse dragging does not create a gesture;
touch-physics thumbs are not interactive.

| Configuration | Directory | Wasm SHA-256 |
| --- | --- | --- |
| Diagnostic | `build/client/home-scroll-ownership-diagnostic-20261230-v3` | `1337b7aebff682b1e0f656f1e583d59a9b42b93c9421d39f03e273f1881c8099` |
| Release | `build/client/home-scroll-ownership-release-20261230-v3` | `01e87237bfd1d2d621e95176b867a284fd4c1e14d8f1c2e09788dddfde7b2b3b` |

Release JS SHA-256:
`64bf39f2b1194a493b487d3a2e83c77ae143d69d342b0020245a14cf416e8d11`.
Diagnostic JS SHA-256:
`b9c43ba47d36a7d37d6dbde69da2514f14c1303858d76d7c0385a18225c4164b`.
Only generated `client.mjs` and `client.wasm` are runtime client artifacts.
Production still selects the frozen client.

```sh
node tools/client/recovery/home-server.mjs \
  --candidate build/client/home-scroll-ownership-release-20261230-v3 \
  --native build/world_host_dev --port 0
```

The final focused `inventory-owned-types`, `account-page` and `changelog-page`
core programs pass native ASan/UBSan and pinned SDK execution:
`reports/client/home-scroll-ownership-core-{native,sdk}-20261230-v3.log`.
Whole original Account drawing and shared scroll/capture/thumb probes pass
five focused Node tests. The new Inventory iterator separately passes 435
unchanged-original comparisons in each of native, sanitized and pinned SDK
execution. It is an isolated foundation, not an Inventory page.

Final v3 browser results, under `reports/client/`:

- `home-scroll-ownership-account-20261230-v3`: five viewports, including
  touch-capable desktop and rotated phone, no Account scroll.
- `home-scroll-ownership-changelog-20261230-v3`: four viewports, trusted
  single/multiple touches, outside capture, mouse-drag rejection,
  wheel-mode gating, unread/read lifecycle, close/reopen and resize.
- `home-scroll-ownership-settings-20261230-v4`: four viewport/locale cases,
  tabs, command round trip, Quality persistence, Realm reconnect and Credits.
- `home-scroll-ownership-settings-touch-20261230-v3`: trusted phone scroll,
  offset `0 -> 68.0179672241211`, contacts released.
- `home-scroll-ownership-offline-20261230-v3`: offline startup and trusted
  Guest touch, three viewports.
- `home-scroll-ownership-network-20261230-v3`: three viewports, native
  Guest/resume, HTTP rejection and HTTP/native isolation.

Retained diagnostic/release owner/runner/packaging tests pass 108/108:
`reports/client/home-scroll-ownership-retained-semantic-20261230-v3.log`.
The full core group exits 0 with 30 Node tests and 158 Emscripten programs;
the last Account interface change is additionally covered by the final
focused SDK/sanitizer runs and retained browser tests above. Screenshots
were inspected, including touch-capable desktop Account and Changelog.
The v1 Settings browser attempt failed because its older checker dragged
phone content with the mouse; the checker now uses trusted touch on phones
and wheel on desktop. Failed reports are retained, not counted as passes.

Evidence and open boundaries:
[Scroll Ownership](docs/client/recovery/home-scroll-ownership-evidence.md),
[Inventory Iterator](docs/client/recovery/inventory-owned-types-evidence.md),
[Homepage Coverage](docs/client/recovery/homepage-coverage.md).
Account also shares the original global touch-layout predicate at construction
and each frame, instead of inferring it from device size. Its unused input/
wheel parameters are removed. Shared focus/wheel-owner arbitration, seven
page owners, floating petals and complete original authorization remain
unaccepted. Local-server success is interoperability, never a specification.
No Ready action or production replacement has occurred.

### Previous Settings-Touch Candidate

Latest retained artifacts preserve independent typed button contacts and now
feed the restored gesture-owned touch collection into Settings scrolling and
dropdown popups. Desktop mouse routing remains available on touch layouts, and
the existing shared Changelog source, read-state, provider actions and page
owners are retained.

| Configuration | Directory | Wasm SHA-256 |
| --- | --- | --- |
| Diagnostic | `build/client/home-settings-touch-diagnostic-20261230-v5` | `7d4a5af9fe2809d1928bd107292fb274662a14b1db1bd45e32ae3e299fbb55e2` |
| Release | `build/client/home-settings-touch-release-20261230-v5` | `652d5c7848e66f1bf69bcb4f807aa28c5043c2061742ae49a056d64c9301cea2` |

Release JS SHA-256:
`64bf39f2b1194a493b487d3a2e83c77ae143d69d342b0020245a14cf416e8d11`.
Diagnostic JS SHA-256:
`b9c43ba47d36a7d37d6dbde69da2514f14c1303858d76d7c0385a18225c4164b`.
Emscripten still emits only `client.mjs` and `client.wasm` as runtime client
artifacts; no original heap bridge enters the browser dependency graph.

```sh
node tools/client/recovery/home-server.mjs \
  --candidate build/client/home-settings-touch-release-20261230-v5 \
  --native build/world_host_dev --port 0
```

The retained diagnostic/release owner, runner and packaging group passes
104/104. The final Settings-touch release passes trusted touch buttons at three
viewports, Settings and command round trips at four, and an independent phone
scroll probe (`0 -> 59.7522`). The 90-frame native, sanitized and pinned SDK
gesture differentials remain zero-mismatch. Changelog close cursor and the
existing Account/Changelog/network checks remain bounded evidence, not complete
homepage acceptance.
Evidence, screenshots, hashes and remaining boundaries:
[Homepage Button Input](docs/client/recovery/home-input-evidence.md).

The touch-scroll report is
`reports/client/settings-touch-browser-20261230-v5/report.json`; the final
Settings route report is
`reports/client/home-settings-touch-release-native-20261230-v5/report.json`.
The retained browser owner/runner/packaging suite passes 104/104:
`reports/client/home-settings-touch-retained-semantic-20261230-v5.log`.
Gesture/focus ownership, seven page owners and complete original authorization
remain missing. Production has not switched.

### Previous Changelog Milestone

The preceding retained artifacts add the original Changelog unread notification,
shared one-shot custom-source lifetime and
once-per-runtime acknowledgement to the shared title/Account provider action.
The notification uses the existing toolbar animation, not a new display layer.
The homepage Discord/Apple choices now use the same native operation as
Account: generate state, write shared storage, encode the configured URL,
then invoke caught navigation. They do not select Guest, submit identity,
or send provider credentials when clicked.

| Configuration | Directory | Wasm SHA-256 |
| --- | --- | --- |
| Diagnostic | `build/client/home-changelog-source-diagnostic-20261230-v1` | `1b3c14b300df59090d984614b26012bc8b40bf50fe2d3f9bfb1c061528de7c06` |
| Release | `build/client/home-changelog-source-release-20261230-v1` | `ba2e4b73e365931f3afa279f2259b937e8375530bcf3b8a34b79abf27ced4b29` |

Release JS SHA-256:
`792172c1ffd2107651df1b927c51fa34bc46c696140ee9451cf5bebbff5125a9`.
Diagnostic JS SHA-256:
`e077b7dc01bbb77c9fef3d98ddc37ba31f54b6c0d415a901ad3a1b4fb1d94c49`.
The manifests record 111 translation units and 1,161 dependencies. Emscripten
still produces only `client.mjs` and `client.wasm` as runtime client artifacts.

```sh
node tools/client/recovery/home-server.mjs \
  --candidate build/client/home-changelog-source-release-20261230-v1 \
  --native build/world_host_dev --port 8882
```

Both retained artifacts pass the final 191-test browser semantic group;
the focused owner/build/runner group passes 90/90. Changelog read-state
differentials pass 40 scenarios each in native and pinned SDK execution,
with zero mismatches; the SDK also verifies actual libc++ revision hashing.
The shared Base64 extraction passes the existing Settings record/storage
probes, and the read-state core passes native ASan/UBSan including exception
ordering. The source-lifetime differential passes 216 scenarios in native and
pinned SDK execution, including startup/lazy parsing, one-shot custom-source
removal, retained parsed views, empty documents and later external replacement.
The release natural Changelog check passes in three viewports:
`reports/client/home-changelog-source-release-browser-20261230-v1/`. See
[Changelog Read State](docs/client/recovery/changelog-read-state-evidence.md).

The release passes unread scaling/rotation, press-only, acknowledgement,
close/reopen/scroll/resize and read-state persistence after reload across
desktop, DPR2 and rotated phone:
`reports/client/home-changelog-read-release-native-20261230-v3/`.
It writes exactly one `en_US + NUL + 634718120 + NUL` record on open and none
on reload. The final retained browser log is
`reports/client/home-changelog-read-retained-browser-semantic-20261230-v1.log`.
Account and Settings each pass four-viewport natural-input checks, and the
offline homepage passes three viewports. The isolated network rerun passes
three viewports, Guest/resume, HTTP 401 rejection and HTTP/native isolation:
`reports/client/home-changelog-read-network-release-native-20261230-v2/`.
The first network attempt timed out while starting the local native test host;
it performed no successful client I/O acceptance and remains a failed report.
The full semantic run exits 0 with 31 standalone Node tests, 191 browser
Node tests, 30 core Node tests, 155 Emscripten core programs and 12 explicit
legacy ABI skips:
`reports/client/home-changelog-read-semantic-20261230-v1.log`.
The full original-function probe group passes 94/94, exit 0:
`reports/client/home-changelog-read-original-probes-20261230-v1.log`.

Preceding Changelog release regression reports under `reports/client/`:

- `home-changelog-read-release-native-20261230-v3/`: Changelog unread/read lifecycle.
- `home-changelog-read-release-offline-20261230-v1/`: offline homepage.
- `home-changelog-read-account-release-native-20261230-v1/`: Account.
- `home-changelog-read-settings-release-native-20261230-v1/`: Settings.
- `home-changelog-read-network-release-native-20261230-v2/`: native I/O and rejection/isolation.

Manual browser inspection also confirms a nonblank homepage at
`http://localhost:8882/` (85 sampled colors); screenshot:
`reports/client/home-changelog-read-bsk-home-20261230-v1.png`.
The seven missing page owners, incomplete input controllers and original
authorization gaps remain listed in the coverage inventory. This is not a
production replacement or complete-homepage acceptance.

The preceding title-provider release passed
12 natural provider clicks across desktop, DPR2 and rotated phone, covering
both title and Account. External navigation is fulfilled locally before any
provider access. URL/query order, state shape, storage-before-navigation,
press-only behavior and title cancellation are asserted. No credentials
or Ready action are submitted. See
[Provider Action Evidence](docs/client/recovery/oauth2-state-evidence.md).

The preceding title-provider full semantic run exits 0 with 31 standalone Node tests, 181 browser
Node tests, 30 core Node tests, 154 Emscripten core programs and 12 explicit
legacy skips. The two subsequently added caught-navigation tests are included
in the final retained-artifact browser group (183/183) and focused group
(78/78). Logs:
`home-title-provider-semantic-20261230-v1.log`,
`home-title-provider-retained-browser-semantic-20261230-v1.log` and
`home-title-provider-focused-semantic-20261230-v1.log`, all under
`reports/client/`.

Previous title-provider release reports are under `reports/client/`:

- `home-title-provider-release-native-20261230-v5/`: provider navigation.
- `home-title-provider-release-offline-20261230-v1/`: offline homepage, three viewports.
- `home-title-provider-account-release-native-20261230-v1/`: Account, four viewports.
- `home-title-provider-settings-release-native-20261230-v1/`: Settings, four viewports.
- `home-title-provider-changelog-release-native-20261230-v1/`: Changelog, three viewports.
- `home-title-provider-network-release-native-20261230-v1/`: native Guest/resume and HTTP rejection/isolation.

The Settings checker wrote a passing report and closed its browser/native
host, but retained an idle Node event handle; that checker process was then
terminated. The other final checker commands exited normally.

State-producer equivalence, stored-account startup/command 92, complete
Passkey/Account ownership and complete original homepage equivalence remain
unaccepted. The preview authorization adapter is still explicit; successful
local-server interoperability is not an original-flow specification.
Production remains frozen.

## Packaging Baseline

The following retained baseline predates the current candidate above.
Built independently of original artifacts and server sources with the pinned
Emscripten toolchain. Browser hosts are linked into the generated runtime;
the page requests only `client.mjs`, not separate runner/adapter scripts.
The font, its complete Ubuntu license and three document icons are embedded
in `client.mjs`. Only `client.mjs` and `client.wasm` are runtime client
artifacts; `index.html` is page scaffolding. Font readiness precedes native
startup and is shared for the document lifetime.

| Configuration | Directory | Wasm SHA-256 |
| --- | --- | --- |
| Diagnostic | `build/client/home-embedded-assets-diagnostic-20261230-v1` | `48346c8b6731a8e0ee74a9f314d3e25a56611cfaead0ec1a612f90014cd0413b` |
| Release | `build/client/home-embedded-assets-release-20261230-v1` | `e3f4c535b192bd38345e064c7d44583ba1d6252e7d77df60b622ce262f672166` |

Release `client.mjs` SHA-256:
`5feb9099bcdb2f0c42391abdde0d18e56af14b9c0ce6bd7297752071fd8a41b7`.
Diagnostic JS SHA-256:
`ab41fa0af69f118d3933189b7796e653c4d8eba9a206709cbafc4a4d344ab274`.
The Wasm is byte-identical to the preceding candidate.
Each manifest records the 93 translation units, 1,125 client/SDK/cache
dependencies and all source/asset hashes.

```sh
node tools/client/recovery/home-server.mjs \
  --candidate build/client/home-embedded-assets-release-20261230-v1 \
  --native build/world_host_dev --port 8880
```

Open `http://localhost:8880/`. Select Guest, open Settings with Escape, or
open Changelog with the third toolbar icon. Changelog can be scrolled,
closed and reopened. Do not click Ready. The preview host is a black-box
interoperability target, not a recovery specification.

Final release browser reports:

- `reports/client/home-embedded-assets-release-offline-20261230-v1/`: offline
  startup, natural Guest selection, pressed feedback, resize and nonblank
  canvas at desktop, DPR2 and rotated phone.
- `reports/client/home-embedded-assets-settings-release-native-20261230-v1/`:
  four Settings tabs, persistence, Realm preparation/reconnect and interactions
  across those devices plus zh-CN, against the local native host.
- `reports/client/home-embedded-assets-release-native-20261230-v1/`: real native
  Guest, same-owner resume, HTTP rejection and HTTP/native isolation.
- `reports/client/home-embedded-assets-changelog-release-native-20261230-v1/`:
  natural Changelog open, wheel, close, retained-scroll reopen and resize on
  three viewports, with only `client.mjs` requested as a script.

No Ready/gameplay action was performed. The retained diagnostic/release
artifacts pass all 133 browser semantic tests. Each retained artifact
independently passes all 23 runner lifecycle/input/cleanup tests.
Logs: `reports/client/home-embedded-assets-browser-semantic-20261230-v1.log`
and `reports/client/home-embedded-assets-runner-{diagnostic,release}-20261230-v1.log`.
The browser checks also verify the loaded Game font, decode all three embedded
icons at their exact dimensions, reject separate asset requests and require
`client.mjs` as the only requested script. See
[Packaging Evidence](docs/client/recovery/two-artifact-packaging-evidence.md).

The current original-probe group passes 89/89, exit 0:
`reports/client/home-account-controls-original-probes-20261230-v1.log`.
The pre-packaging full semantic baseline passed 185 Node tests, 12 explicit
legacy skips and 151 Emscripten core programs, exit 0:
`reports/client/home-account-panel-owner-semantic-20261230-v1.log`.
The new post-packaging full semantic run passes 194 Node tests, 12 explicit
legacy skips and 152 Emscripten core programs, exit 0:
`reports/client/home-account-controls-semantic-20261230-v1.log`.
It includes the Account controls core program and rebuilds both browser
configurations. The retained-artifact checks above remain separate evidence.
Candidate browser regressions remain distinct from complete original-homepage
visual or authorization equivalence. Older artifacts, failed attempts and
bounded evidence are retained in the linked historical snapshot below.

## Earlier Subsystem Evidence

This section and the dated continuations below describe earlier artifacts.
Their "unwired" integration statements are historical: Account content is now
wired through `AccountPage`. The current integration status and remaining
seven missing page owners are listed in
[Homepage Coverage](docs/client/recovery/homepage-coverage.md).

- Recovered `ui/account_controls.*`: all three provider presentation gates,
  separate common release predicates and reached-cell PIN reveal state.
  Native, pinned SDK and ASan/UBSan instruction-slice comparisons each pass
  5,320 observations with zero mismatches. The PIN API explicitly runs after
  drawing/registration, preserving previous-state text on the release frame
  and state across skipped cells. It does not implement rendering, additional
  Passkey gates or provider effects and remains outside the browser target.
  The independent core program also passes native ASan/UBSan and pinned SDK
  execution; the full semantic and original-probe groups above pass.
  See [Account Controls](docs/client/recovery/account-controls-evidence.md).
- Recovered `ui/account_panel_layout.*`: first-captured header height,
  capture-before-content initialization, lazy desktop/touch wrappers,
  independently retained caches and selected-branch invalidation before
  common content update. Final native, pinned SDK and ASan/UBSan comparisons
  each pass 4,344 operations with zero mismatches. Independent core programs
  pass both sanitizers and SDK. This remains an unwired layout subsystem,
  not Account browser acceptance. See the Account Panel evidence below.
- Recovered `ui/account_header.*`: owned title text, explicit measurement
  cache invalidation, title/close placement, pointer/touch feedback and
  draw-before-close ordering. Native, pinned SDK and ASan/UBSan comparisons
  against unchanged original constructor helpers and the complete header
  renderer each pass 708 cases with zero mismatches. The independent core
  program passes native sanitizers and the pinned SDK. Account remains
  outside the live browser source list until its page owner, content/actions
  and authorization lifetime are complete.
- Extracted the existing Settings close path into `render/close_icon.*`
  for shared geometry, lazy resource reuse and idempotent release. Settings'
  original command differential, retained-artifact tests and natural browser
  regressions pass. The four browser report groups above include desktop,
  DPR2, rotated phone, Settings persistence, Changelog scroll/reopen, native
  Guest/resume and authorization rejection. Screenshots were inspected.
- Previously recovered Account text, fourteen-cell content measurements,
  update/cache ownership, panel geometry and root motion remain verified.
  See [Account Content](docs/client/recovery/account-content-evidence.md)
  and [Account Panel](docs/client/recovery/account-panel-evidence.md).
  These synthetic subsystem comparisons are not Account browser acceptance.

Next: complete Account root transforms/clipping and input-controller ownership,
then native OAuth startup/storage/command 92 and complete provider action
ownership. Provider linkage/release predicates, PIN state, typed Discord/Apple
URL navigation and sign-out ordering now have bounded implementations;
complete Passkey action ownership, stored-account startup and traversal order
remain open. No production switch or Ready action has occurred.

### Continuation: 2026-12-30

The Account page is now connected to the browser candidate for bounded natural
homepage use. The header receives the measured panel constraints, so the title
and close target remain inside the animated panel. The release artifact
`build/client/home-account-header-panel-release-20261230-v1` passed natural
Account open, title/provider rendering, close/reopen, resize and current
profile-link behavior at desktop, DPR2, short desktop and phone viewports:
`reports/client/home-account-header-panel-account-release-native-20261230-v5/report.json`.
The synthetic browser-owner suite passes 40/40, including a client-only
profile with PIN `1234` for reveal/hide testing. The local guest profile has no
PIN, so the natural PIN branch remains unexercised.

The same artifact passed the existing offline homepage, Settings, Changelog
and native network regressions:

- `reports/client/home-account-header-panel-release-offline-20261230-v1/`
- `reports/client/home-account-header-panel-settings-release-native-20261230-v1/`
- `reports/client/home-account-header-panel-changelog-release-native-20261230-v1/`
- `reports/client/home-account-header-panel-network-release-native-20261230-v1/`

Discovery terminal ownership was extended. Native and pinned-SDK/ASan
comparisons cover 39 unchanged-original scenarios for tenth-response
completion and all-close behavior. The browser host now removes a closed probe
immediately, while terminal owner state remains native. See
[Home Discovery Terminal Evidence](docs/client/recovery/home-discovery-terminal-evidence.md).

The latest close-focused browser artifacts are:

| Configuration | Wasm SHA-256 | JS SHA-256 |
| --- | --- | --- |
| Diagnostic `build/client/home-discovery-close-diagnostic-20261230-v1` | `0b68ed96e075e6f6a49845502ced7b6b31fc3d5ad8b3b70b9c09ef95c2d245c2` | `d2762dacf274207b024b7c03b75bd623353e9e34cc93bfb57d6d553203933396` |
| Release `build/client/home-discovery-close-release-20261230-v1` | `e6661612806cd527988034dd81bae19093bd316143b0a5b00257b9a0ceb1ab3b` | `352a4b9c2ff242c29e0d35c214f30d0030fe20a8ee55b582ed5e92ab3c9fc617` |

These artifacts remain `homepage-in-progress`; they are not selected for
production and do not establish complete original-page visual or authorization
equivalence.

The Account content renderer is now recovered as an unwired high-level module
(`client/ui/account_content_renderer.*`). It owns provider/sign-out/PIN child
rendering and typed action boundaries while borrowing page-owned layout,
scroll, authorization and PIN state. Its unchanged-original differential now
passes **358 cases with zero mismatches** in native, pinned Emscripten and
ASan/UBSan runs, including exact button/text/path/image-transfer commands,
registration order, multiline explanatory text, arbitrary affine transforms
and a seven-frame PIN sequence. The independent core lifecycle test passes
with sanitizers and SDK. Evidence:
[Account Content Renderer](docs/client/recovery/account-content-renderer-evidence.md).
This remains outside the browser source list until the complete Account
controller and authorization ownership are recovered.

### Continuation: 2026-12-30 Provider Actions

The browser candidate now owns a typed OAuth state generator and connects the
Account Discord/Apple release callbacks to the recovered provider configuration:
one native 32-character base62 state is generated from browser-supplied entropy,
stored under `cp6_oauth2_state`, then composed and handed to the existing
caught-navigation host. Apple keeps its alternate selected callback and
`response_mode=form_post` scope gate. The browser runner installs this entropy
host only when `crypto.getRandomValues` is available; it does not add a second
JavaScript account or URL state machine.

The sign-out callback preserves the original Passkey reset order, so pending
OAuth login remains visible during `preventSilentAccess` and is cleared by the
owned transient-login reset. It removes neither `cp6_oauth2_state` nor unrelated
storage.

Fresh artifacts:

| Configuration | Directory | Wasm SHA-256 | JS SHA-256 |
| --- | --- | --- | --- |
| Diagnostic | `build/client/home-account-provider-diagnostic-20261230-v1` | `12cb9bcb5e81dad595f0893774612831f5eee8f44ef87a26ca191c3b2f2db96a` | `e077b7dc01bbb77c9fef3d98ddc37ba31f54b6c0d415a901ad3a1b4fb1d94c49` |
| Release | `build/client/home-account-provider-release-20261230-v1` | `520130ad9bb7d8e1fb83313be5eb3998cbd28a3a915565a70250db60a92178aa` | `792172c1ffd2107651df1b927c51fa34bc46c696140ee9451cf5bebbff5125a9` |

The retained owner/runner/OAuth/browser-build regression set passes 80/80,
and the final release candidate passes the natural Account check at four
viewports: `reports/client/home-account-provider-release-native-20261230-v1/`.
Provider navigation itself still needs a dedicated natural action check and
does not establish complete original authorization or homepage equivalence.

### Continuation: 2026-12-30 Homepage Input Controller

The earlier global-count/primary-touch approximation has been replaced with
typed signed-i64 contacts and independent per-button ownership. Begin selects
the last eligible registered target; moves retain that target; end/cancel
tests its current geometry and completes only that owner. Forget nulls an
owner without deleting the contact. Stale generations do not activate controls.
The browser host forwards changed contacts and the original coordinate
conversion; it does not route touches or create synthetic mouse edges.

Blur is now separate from teardown: it releases held mouse/key entries but
retains pending pressed edges, mouse position, active contacts and queued
touch events, matching the original blur export. Device registration is
separate from observed touch input. Native cursor selection reaches the canvas;
the custom-painted Changelog close now requests the original pointer cursor.

The unchanged-original observer retains all 7,572 original function bodies.
Its sixteen cases include owner destruction, current geometry, stale/reordered
registrations, vector growth and blur. The rectangular-button differential
passes 48 frames with zero mismatches under native, ASan/UBSan and pinned
Emscripten. Focused runner/original tests pass 50/50; retained v3 diagnostic
and release owner/runner/packaging tests pass 104/104. Release v3 passes
trusted touch and mouse checks at three viewports, Settings/Account at four,
and Changelog/local network checks at three. Screenshots and artifact hashes:
[Homepage Button Input](docs/client/recovery/home-input-evidence.md).

Current preview:
`node tools/client/recovery/home-server.mjs --candidate build/client/home-touch-routing-release-20261230-v3 --native build/world_host_dev --port 0`.
The candidate still delivers only generated `client.mjs` and `client.wasm`.
The v1/v2 input artifacts predate the final blur/cursor correction.

Gesture/focus ownership, Settings popup/scroll touch, text/hidden cursor
overrides and pointer lock remain open. The seven page owners and full
original authorization are still unrecovered; local server interoperability
is not original-flow equivalence. Production remains on the frozen client.

Historical detail: [Progress Snapshot](docs/client/recovery/progress-history-20261230.md).

## Library Reuse

| Library | Current Finding | Required Before Selection |
| --- | --- | --- |
| libc++/libc++abi | Pinned Emscripten compiler and executable hashes match the lock. Existing high-level code uses the SDK library. | Per-consumer behavior and ownership checks. |
| SDL2 | SDK port, behavior and independent real-browser input/focus/DPR/single-rAF probes passed. | Original-client input differential and production canvas/event ownership integration. |
| zlib | SDK port and valid/corrupt/truncated gzip probe passed; candidate reuse is available. | Map-specific size bounds and browser integration. |
| Skia | No local source/static library; official GN wasm route and assertion comparison are recorded. | Build a separate CanvasKit/Skia wasm target or document an explicit typed boundary before selection. |

The 2026-12-28 reuse probes used the pinned `em++ 6.0.10-git`. The SDK
resolved SDL 2.32.10 and zlib 1.3.2. The supplied probe passed wasm32
pointer-width, libc++ ABI, runtime versions, and valid gzip. The extended
probe passed CRC/ISIZE corruption, all 435 truncated prefixes,
output-capacity truncation, empty streams, SDL key/mouse/text/user event order,
empty queues, and `SDL_Quit`. This establishes a reusable SDK implementation,
not equivalence to unknown frozen-client library versions. Audio and production
browser integration remain unverified. Full report:
`build/client/library-reuse-20261228/report.json`.

The independent real-browser SDL2 fixture additionally passed trusted mouse,
key/text, wheel, touch, resize/DPR, actual tab blur/focus with held-key release,
single-rAF and changing-pixel checks at three viewports. All 20 SDL HTML5
listeners were removed on quit. Remaining listeners belong to the SDK Browser
module (1) and Playwright (6), with none unclassified. This is not a production
input switch, complete module teardown, IME or homepage acceptance. Evidence:
`docs/client/recovery/sdl2-browser-library-evidence.md`;
report/screenshots: `reports/client/library-browser-20261229/`.

The bounded Skia search found no source tree, `libskia*.a`, CanvasKit, or
PathKit wasm in the project, sibling projects, SDK/cache paths, or common
temporary locations. The official upstream GN wasm recipe was checked at
commit `721a284bcfc6c6868268f1fd210e89ee23061dce`; `skia_wasm_lib()` can
produce a separate CanvasKit wasm target with the pinned Emscripten SDK.
`compare_skia.py` matched 8 of 17 assertion anchors exactly and the remaining
9 with upstream line drift; no marker was missing. The retained six-file
upstream excerpt at `/private/tmp/florr-skia-main-721a284b` was rechecked on
2026-12-29; it is not a buildable Skia tree. No Skia binary has been
linked yet. The candidate therefore keeps the typed `CanvasCommands` boundary
and records Skia as an explicit pending dependency rather than silently adding
a handwritten curve implementation.

Candidate versions are not asserted to be the original versions. No handwritten
replacement is introduced merely because a library has not yet been built.
The independent SDL2/zlib behavior artifact was rerun successfully on
2026-12-29, including all 435 truncated gzip prefixes. These are library
selection checks, not browser-input, map-consumer or homepage acceptance.

## Commands And Evidence

```sh
node agent/client-analysis/check.cjs reference/52618cae/client.wasm
python3 agent/client-analysis/index.py reference/52618cae/client.wasm fn 4027 0 40
npm run test:client-semantic
node tools/client/recovery/test-semantic.mjs original-probe
node --test tests/client/account-header-probe.test.mjs
node --test tests/client/account-panel-layout-probe.test.mjs
node tools/client/recovery/build.mjs --runtime browser --config release --out build/client/home-candidate
node tools/client/recovery/home-browser-check.mjs --candidate build/client/home-candidate --out reports/client/home-candidate
node tools/client/recovery/home-settings-browser-check.mjs --candidate build/client/home-candidate --native build/world_host_dev --out reports/client/home-settings-local
node tools/client/recovery/home-network-browser-check.mjs --candidate build/client/home-candidate --native build/world_host_dev --out reports/client/home-network-local
node tools/client/recovery/home-server.mjs --candidate build/client/home-candidate --native build/world_host_dev --port 8880
```

The index command must be run from `agent/client-analysis/` for SQL queries,
because its prebuilt database path is relative to that directory.
Existing detailed recovery documents/reports remain evidence, not the progress
ledger. Subsequent stage results, startup commands, screenshots, reproduction
steps and differences are recorded here.

The build and report output directories must be new. Open
`http://localhost:8880/`, verify the title and four supported login choices,
hold/release Guest, and resize.
The browser check repeats these actions without reading or modifying original
client memory. It does not assert successful login or a complete homepage.

The native-server preview is an independent hash-allowlisted candidate route;
it does not adapt or load the frozen client. Use `localhost` for browser
account-origin compatibility. Guest is a natural pointer release;
the automated network check also reconnects and reloads, but never clicks
Ready. The preview owns a temporary native database and removes it on exit.
