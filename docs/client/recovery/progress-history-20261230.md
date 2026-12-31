# Client Recovery

Active requirements: [agent/AGENTS.md](agent/AGENTS.md), version 4.
Target: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
Last update: 2026-12-30, Asia/Shanghai.

## Acceptance

| Stage | Status | Verified Boundary |
| --- | --- | --- |
| 1A: Offline Homepage And I/O | In progress | Clean candidate startup, title/login text, scrolling grass, natural Guest click and resize passed at desktop, DPR2 and phone. Settings passes its four tabs, scrolling, checkboxes, Quality persistence, Realm reconnect preparation, Credits links and close. Changelog now has parser/reveal differentials and three-viewport natural-input regression, not complete original-page equivalence. Complete homepage and the other pages have not passed. |
| 1B: Hello And Authorization | In progress | The current server independently accepted fresh Hello, Guest initialization, homepage snapshots and same-owner resume at three viewports. Project-preview HTTP verification, real 401 rejection and HTTP/native isolation passed. Original OAuth2 startup, discovery and complete Account UI remain incomplete; server interoperability does not establish original authorization equivalence. |
| 2: Enter Game | Deferred | Outside the current requested acceptance scope. |
| 3: Complete Rendering | Not passed | Existing bounded renderer tests are not full-scene acceptance. |
| 4: Remaining Semantics | Not passed | Unknown callbacks, pages, lifetimes and library equivalence remain. |

Production still selects the frozen client. No new display is added to it.
Subsystem fixtures, simulated inputs and isolated original-function probes do
not establish homepage or live server acceptance.

## Current Candidate

Built independently of original artifacts and server sources with the pinned
Emscripten toolchain. Browser hosts are linked into the generated runtime;
the page requests only `client.mjs`, not separate runner/adapter scripts.

| Configuration | Directory | Wasm SHA-256 |
| --- | --- | --- |
| Diagnostic | `build/client/home-oauth-host-diagnostic-20261230-v1` | `10faf845dc51e5bead5a0a45e67dbdf29199dd0f0f0f4c7c444ceff0fe3edabb` |
| Release | `build/client/home-oauth-host-release-20261230-v1` | `307383b5705c58428757b017ef9e07a8fd0dcecee33b0102ac489a32f8818e5f` |

Release `client.mjs` SHA-256:
`d5f9be3f9728999af8bcd2291562ee51e0c3b3c382bb66524f25ea977b3f7241`.
The release JS is byte-identical to the preceding candidate.
Each manifest records the 92 translation units, 1,123 client/SDK/cache
dependencies and all source/asset hashes.

```sh
node tools/client/recovery/home-server.mjs \
  --candidate build/client/home-oauth-host-release-20261230-v1 --port 8878
```

Open `http://localhost:8878/`. Select Guest, open Settings with Escape, or
open Changelog with the third toolbar icon. Changelog can be scrolled,
closed and reopened. Do not click Ready. The preview host is a black-box
interoperability target, not a recovery specification.

Final release browser reports:

- `reports/client/home-oauth-host-release-offline-20261230-v2/`: offline
  startup, natural Guest selection, pressed feedback, resize and nonblank
  canvas at desktop, DPR2 and rotated phone.
- `reports/client/home-oauth-host-settings-release-native-20261230-v2/`:
  four Settings tabs, persistence, Realm preparation/reconnect and interactions
  across those devices plus zh-CN, against the local native host.
- `reports/client/home-oauth-host-release-native-20261230-v2/`: real native
  Guest, same-owner resume, HTTP rejection and HTTP/native isolation.
- `reports/client/home-oauth-host-changelog-release-native-20261230-v2/`:
  natural Changelog open, wheel, close, retained-scroll reopen and resize on
  three viewports, with only `client.mjs` requested as a script.

No Ready/gameplay action was performed. The final retained diagnostic/release
artifacts pass all 23 owner/network/build checks. Each retained artifact
independently passes all 21 runner lifecycle/input/cleanup tests.
Logs: `reports/client/home-oauth-host-artifacts-20261230-v1.log` and
`reports/client/home-oauth-host-runner-{diagnostic,release}-20261230-v2.log`.
The browser v1 attempts could not bind localhost inside the sandbox; v2
ran with approval and passed. Runner v1 used the source-fixture fallback;
the retained-artifact runner results are v2, with the correct runner selector.

The current semantic group passes 185 Node tests, with 12 explicit legacy
skips, and 146 Emscripten core programs:
`reports/client/home-oauth-host-semantic-20261230-v1.log`.
The current original-probe group passes 81/81:
`reports/client/home-oauth-host-original-probes-20261230-v1.log`.
Both processes exited successfully. Candidate browser regressions remain
distinct from complete original-homepage visual or authorization equivalence.

The completed v4 semantic run passes 174 Node tests, with 12 explicitly
isolated legacy tests skipped, and 145 Emscripten core programs:
`reports/client/home-independent-semantic-20261230-v4.log`.
Its original-probe group passes 79/79:
`reports/client/home-independent-original-probes-20261230-v4.log`.
Both processes exited successfully. These runs include the OAuth2
provider/callback/request additions, before the shared-storage work below.
The completed shared-storage semantic group passes 175 Node tests, with
12 explicit legacy skips, and 146 Emscripten core programs:
`reports/client/home-shared-storage-semantic-20261230-v1.log`.
The original-probe group passes 80/80:
`reports/client/home-shared-storage-original-probes-20261230-v1.log`.
Both processes exited successfully.

## Current Work

- Extended Account recovery with its typed layout/cache owner, header and
  desktop/touch panel measurements, float-persistent page motion and
  placement scalars. Native, pinned SDK and native ASan/UBSan original
  comparisons each pass 6,075 owner operations, 6,336 geometry cases and
  1,688 motion/placement cases with zero mismatches. The geometry v1/v2
  failures are retained; corrected v3/v4 fixes title preferred width and
  touch minimum/preferred/maximum width adaptation. Owner probes execute
  unchanged original functions; motion probes execute explicitly identified
  appended original expression slices, not the full homepage root.
  Independent panel/layout core programs pass both SDK and sanitizers.
  See `docs/client/recovery/account-{content,panel}-evidence.md`.
  These modules are not browser-wired; no new screenshot or Account page
  acceptance is claimed, and the retained browser candidate is unchanged.
  The preceding owner original-probe group completed 84/84; geometry then
  completed 85/85. Current-source original probes pass 86/86:
  `reports/client/home-account-panel-original-probes-20261230-v2.log`.
  The corrected full semantic regression completed successfully: 185 Node
  tests, 12 explicit legacy skips and 149 Emscripten core programs.
  Log: `reports/client/home-account-panel-semantic-20261230-v2.log`.
  The first semantic attempt caught a test-only `Point` equality compile
  error while edits were in progress; explicit x/y assertions correct it,
  and the updated independent SDK/sanitized core programs both pass.
  A separate original-only header fixture executes the original constructor
  helpers and full header renderer in 76 geometry/release cases, asserting
  page outcomes and retaining text/button/path commands:
  `reports/client/account-header-original-v1-20261230.json`.
  This is not a candidate header, natural startup or pixel comparison.
- Recovered Account's six dynamic text providers in `ui/account_text.*`
  and its complete fourteen-cell content measurement in
  `ui/account_content_layout.*`. Native and pinned SDK comparisons against
  unchanged original functions pass 3,024 text cases and 832 layout cases
  each, with zero mismatches. Layout compares 121,472 float components per
  runtime, including every cell's remaining constraints. Native ASan/UBSan
  differentials and both native/SDK independent core programs also pass.
  Exact original key bytes correct the earlier description of function 2041:
  it is the Account ID label, not a signed-in label.
  See `docs/client/recovery/account-content-evidence.md` and the
  `account-{text,content-layout}-differential-{native,sdk,sanitized}-v1-20261230.json`
  reports. These modules are deliberately not browser-wired until Account's
  constructor, page shell, clipping and action/update lifetimes are recovered.
  No new Account screen, provider navigation, production replacement or
  Ready action was performed; the current browser candidate is unchanged.
  Complete semantic regression passes 185 Node tests, with 12 explicit
  legacy skips, and 148 Emscripten core programs; the original-probe group
  passes 83/83. Both processes exited successfully. Logs:
  `reports/client/home-account-content-{semantic,original-probes}-20261230-v1.log`.
- Recovered `browser/oauth2_host.*` as a typed, borrowed-storage bridge for
  the native OAuth callback/provider models. Ten pinned-SDK integration tests
  cover actual Embind strings, optional query values, shared cache/capability,
  provider priority, cleanup-before-pending replacement and failure retries.
  The unchanged original native URI function and six exact JS string helpers
  match 59 cases each in diagnostic/release SDK builds, including BOM,
  complete malformed UTF-8, URIError, NUL prefixes and caught browser effects.
  See `docs/client/recovery/oauth2-browser-host-evidence.md` and
  `reports/client/oauth2-host-differential-sdk-{diagnostic,release}-v2-20261230.json`.
  Extracted generic browser storage effects into `browser/local_storage_host.*`;
  Settings delegates to it and keeps the existing scheduling/typed interface.
  The production browser target now explicitly retains SDK `TEXTDECODER=1`.
  Complete semantic/original-probe regressions pass with the totals above.
  Retained diagnostic/release builds and the four release browser regressions
  also pass; desktop, DPR2 and rotated-phone screenshots were inspected.
  The OAuth bridge remains outside the live application: complete startup,
  stored-account handling, state generation, command 92 and Account UI are
  not yet accepted. No real provider navigation or production switch occurred.
  Original tracing also distinguishes the authorization builder's separate
  string member from its callback code cache; do not implement its clearing
  as a callback-cache reset. The builder logs before Apple's suffix is added.
- Recovered the ordinary shared native storage owner in
  `core/local_storage.*` and moved the browser Settings lifetime onto it.
  This preserves shared capability memoization, positive-only caching,
  owned return copies, C-string prefixes and mutation-before-browser-effect
  order through libc++ containers. Settings keeps its typed named-key view;
  the browser has one C++ cache, not an additional JS state cache.
  Native and pinned SDK unchanged-original comparisons pass 36 scenarios
  and 1,248 operations each, including injected failure continuations.
  The native storage ASan/UBSan program and typed browser-host tests pass.
  See `docs/client/recovery/local-storage-evidence.md` and
  `reports/client/local-storage-differential-{native,sdk}-v1-20261230.json`.
  New diagnostic/release browser builds are retained at
  `build/client/home-shared-storage-{diagnostic,release}-20261230-v1`.
  Release offline startup, four-tab Settings/native persistence, Changelog
  operations and native Guest/resume/HTTP rejection regressions pass on all
  applicable viewports. The complete semantic and original-probe groups pass
  with the totals recorded above.
  OAuth startup is not yet wired to this owner; no stored-account integrity
  routine, state producer or real provider navigation was implemented.
- Continued original OAuth recovery with named immutable provider data,
  default-versus-alternate callback selection, exact encode order/URL
  composition and Apple's native-scope `response_mode=form_post` gate.
  Native and pinned SDK original differentials pass 28 cases each with
  exact provider data. A stateless browser-effects adapter matches six exact
  original JS selectors in 40 synthetic-window cases, including duplicate
  queries, empty values and caught history/navigation failures. No custom
  URI codec, state generator or protection routine was added. Reports:
  `reports/client/oauth2-provider-differential-{native,sdk}-v1-20261230.json`
  and `reports/client/oauth2-browser-effects-differential-v1-20261230.json`.
- Corrected the callback startup model to validate the default callback's
  query but copy the selected redirect into pending credentials. Apple's
  alternate redirect must not be passed to callback validation. The expanded
  native/SDK differentials pass 106 cases each:
  `reports/client/oauth2-callback-differential-{native,sdk}-v2-20261230.json`.
  Pending replacement now explicitly destroys the previous owned bundle
  after cleanup and before copying the replacement fields.
- Recovered bounded command-24 writing through the existing `PacketWriter`.
  Its wire order is provider, code, additional, redirect URI, not the
  pending object's member order. Thirty unchanged-original identity-function
  cases match application bytes, `27`-before-`24` ordering, queue sequences
  and one-shot latches in native and pinned SDK builds:
  `reports/client/oauth2-request-differential-{native,sdk}-v1-20261230.json`.
  Focused native ASan/UBSan and SDK core checks pass, including every bounded
  capacity and callback-to-identity ownership. The provider/callback/request
  modules are deliberately not yet browser-wired: original storage ownership,
  the state producer, command 92 and the complete Account page remain open.
  Production and the preview authorization metadata are unchanged.
- Resumed with the explicit requirement that recovery must not depend on the
  current server implementation. The browser build dependency allowlist
  already permits only client/SDK/cache inputs; its tests now explicitly
  reject server sources. The homepage-world semantic test and unchanged-
  original comparison no longer include server projection/shop writers or
  server include roots. Bounded test-local writers and an original-verified
  literal ordinary snapshot preserve the previous fixture bytes. Sixteen
  lifecycle cases and the ordinary snapshot match the unchanged original;
  strict native, ASan/UBSan and pinned Emscripten checks pass.
  `reports/client/home-world-independent-20261229-v2/report.json`.
- Removed server dependencies from the browser wire fixture as well. Its
  49 retained operation outputs are byte-identical before/after isolation;
  native sanitizer and SDK checks match digest
  `3764847aac607467ebdfa4c2247b709b59b2b326f1b1f8c3118f81237b2b9163`.
  The explicit semantic browser group now includes the client-only fixture
  dependency/bounds tests. Report:
  `reports/client/home-browser-wire-independent-20261229-v1/report.json`.
- Browser adapters remain separate source modules but are now linked into
  `client.mjs` through Emscripten's `--extern-post-js`; the generated runtime
  and Wasm are not patched. The preview HTML loads only that script.
  Diagnostic/release typed owner/network/build tests pass 23/23, and each
  linked artifact passes all 21 runner lifecycle/input/cleanup tests.
  Release offline startup/Guest/resize passes desktop, DPR2 and rotated
  phone; Settings passes all three plus zh-CN desktop. Browser requests
  contain no separate runtime/runner scripts. Reports:
  `reports/client/home-linked-host-release-offline-20261229/`,
  `reports/client/home-linked-host-settings-release-offline-20261229/`.
  Black-box native Guest/resume/HTTP rejection checks independently pass
  `reports/client/home-linked-host-release-native-20261229/`. These builds
  precede the final Changelog animation correction.
- Original startup tracing confirms that HTTP policy/verify and the fixed
  `world-map-0` discovery target are project preview adapters, not the
  original OAuth2 startup/discovery flow. The candidate manifest explicitly
  marks original authorization incomplete. Original OAuth2 callback/data
  storage is separate from Hello's account credential; restoring that owner,
  redirects and discovery remains required before production replacement.
  Local server acceptance cannot close this gap. Exact original storage,
  callback-cache, pending-login ordering and Account descriptor anchors are
  recorded in `docs/client/recovery/account-page-original-evidence.md`.
  The integrity producer remains opaque; no protection internals were
  analyzed or replaced by an unconditional acceptance gate.
- Recovered `core/oauth2_callback.*` with owned provider-local optional caches,
  exact callback host ordering and Discord-first startup consumption into a
  copied pending-login bundle. Native and SDK original differentials pass
  100 cases each; native ASan/UBSan and SDK core tests pass. This bounded
  module is not yet wired into the browser target. It does not guess the
  Apple redirect route or replace the original storage owner, state producer,
  integrity result or command-24 submission.
  `reports/client/oauth2-callback-differential-{native,sdk}-v1-20261230.json`.
- Changelog was already exposed in the resumed source but had no original
  differential evidence. An independent unchanged-original parser probe
  found and corrected whitespace/comment/CR normalization, dropped leading
  TAB groups and heading-only entry differences. Native and pinned SDK
  differentials pass 30 cases each. Its separate float alpha update,
  precision order and visible/input gates now pass 606 original-expression
  cases in both native and SDK builds. ASan/UBSan and page core tests pass.
  Evidence: `docs/client/recovery/changelog-parser-evidence.md`.
  Complete original-page layout, drawing, scrolling and natural-input
  equivalence remain unaccepted; the new three-viewport candidate browser
  regression does not establish those original comparisons.
- Resumed the Settings composition slice on 2026-12-29 and integrated the
  complete typed `SettingsPage` into `HomeApplication`/`HomeScene`. It composes
  the recovered outer frame, chrome, Game/Graphics/Controls/Credits content,
  per-tab scroll and scrollbars, dropdown popup ownership, fifteen
  checkbox-to-`SettingsModel` bindings, deferred local preferences, and Credits
  URL callbacks. Labels refresh from the packaged localization catalog; the
  browser forwards wheel and pointer input without making layout/state
  decisions. See
  `docs/client/recovery/settings-page-integration-evidence.md`.
- Fixed a natural-input regression found during integration. The Settings
  scroll target retained pointer capture for its whole lifetime, so after a
  quick Quality popup choice it consumed the next click's release before the
  Game tab saw it. Removing the unconditional capture preserves direct drag
  scrolling and restores subsequent tab/close activation. The new artifact-
  independent `settings-page` core test reproduces the whole sequence plus a
  live checkbox toggle and settings-command enqueue.
- Official browser evidence for diagnostic Wasm
  `c0ab4982cc44ab85de664cbfd5447ff427000b6cf39cafcf161aa3e0c773285c`:
  `reports/client/home-settings-page-offline-v9-20261229/report.json` and
  `reports/client/home-settings-page-native-v3-20261229/report.json`.
  Release Wasm
  `3fb8ebd105d453fb46c9f756fa636d22c74833a2193c81956ae52bf4cd8f130b`
  independently passes
  `reports/client/home-settings-page-release-offline-v1-20261229/report.json`
  and
  `reports/client/home-settings-page-release-native-v1-20261229/report.json`.
  Each report covers desktop 1280x720 DPR1, desktop DPR2, rotated phone
  390x844 DPR3 and an additional zh-CN desktop context.
- On all three device viewports with real native initialization, `Equip drops`
  toggles the bound account model and sends a settings command acknowledged by
  the server (`requestAck` 1 -> 2, restore -> 3); Quality Low stores
  `florrio_settings = "AAAAgD8BAA=="`; Graphics -> Game tab switching survives
  the popup; Realm Romeo stores `florrio_realm = "vultr-frankfurt"`, performs
  the next-frame owner rebuild and opens a replacement real WebSocket
  (`homeSocketCount` 1 -> 2), then reinitializes profile/settings; Privacy
  invokes `pp.txt`; Escape closes Settings. There were no page/console errors
  or escaped external requests. The zh-CN context additionally shows both
  social actions and opens the exact Discord and QQ URLs; en-US shows only
  Discord at the earlier position.
- The browser I/O toolbar wiring now supplies the two recovered external
  actions from descriptor `action_url`, and applies QQ's original eligibility
  (`navigator.language.slice(0,2) == "zh"`). This does not yet implement the
  original multi-region discovery/latency selection: a changed Realm triggers
  the real deferred socket restart, but the candidate adapter still starts at
  its `world-map-0` test target.
- Full `npm run test:client-semantic` now passes after correcting two test-only
  infrastructure defects exposed by the strict suite: the Credits-links
  fixture holds its 1 MiB `CanvasCommands` in static storage, and the
  Nickname-prompt recipe includes the recovered ready-arrow path sources. Log:
  `reports/client/home-settings-page-semantic-v2-20261229.log`: 168 Node tests
  pass, 12 explicitly isolated legacy tests skip, 140 Emscripten core programs
  pass, zero failures. Native originals for the pre-existing Settings
  components remain the separate reports named above; this composition run is
  not an original/candidate pixel differential.
- Remaining acceptance gaps: Account/Login, Achievements, Guild, Mob Gallery,
  Shop, Craft, Talent and Inventory pages still lack accepted renderers;
  Changelog has a partial renderer but lacks complete original-page
  equivalence. Additional toolbar eligibility,
  visibility and attention providers remain unwired; complete focus/keyboard,
  touch and storage-failure equivalence, region discovery selection and all
  full-homepage comparisons remain open. Production remains frozen.
- Paused on 2026-12-29 at the user's goal-status change. All three workers
  were interrupted; no production switch or Ready/gameplay action was made.
  Resume from the following checkpoint rather than repeating the instruction
  or library-reuse checks:
  - Credits links pass 324 native original/candidate cases with zero
    mismatches in
    `reports/client/settings-credits-links-differential-2026-12-29-v4.json`.
    Earlier failing v1-v3 reports remain retained. Drawing order, activation
    before registration/drawing, clipped regions and zero-viewport empty
    live paths match. The subsequent probe cleanup patch and added
    `screen_scissor_controls_actual_pointer_membership` core test have
    **not been rerun**. Run them into a new v5 report; do not overwrite v4.
  - Independent clipping evidence passes 3/3 tests: 11 axis-aligned cases,
    four retained-capture cases and seven Credits lifecycle steps.
    `reports/client/input-screen-clip-original-20261229-0721.json` and
    `docs/client/recovery/input-screen-clip-evidence.md` retain the exact
    scope. This is not general Skia clipping or complete natural input.
  - Browser-preference boundaries pass 19 scenarios/80 steps with zero
    mismatches in
    `reports/client/settings-preferences-browser-boundary-2026-12-29/report.json`.
    Worker checks pass 16/16 focused Node tests, actual pinned SDK/Embind
    `val`, and ASan/UBSan native ownership checks. Embedded-NUL reads retain
    present-empty semantics; JS falsey filtering remains in the host.
    The browser target and homepage owner do not yet use this boundary.
  - Standard Settings content passes the first 360 native differential
    cases with zero mismatches in
    `reports/client/settings-standard-content-native-v1.json`.
    The worker's additional input/SDK/sanitizer/multiframe work was
    interrupted; do not count it as passed without its final evidence.
  - Shared CMake and semantic-harness registrations for the new links,
    standard content and browser preferences remain pending. Complete
    Settings-page composition, popup/focus routing and homepage integration
    are not accepted or exposed.
  - Recovered composition ordering still needs consolidation into evidence:
    Realm reacts before the Settings visible-alpha gate; Quality and
    Language react inside it before drawing; deferred popup selection is
    drained after the page draw, so preference effects occur next frame.
    The complete page owner must preserve that order and the separate
    float outer/double inner animation gates. Coordinate and input-scope
    details remain with the paused workers; no speculative page was added.
- Instruction checkpoint on 2026-12-29 at 06:52 CST: paused the workers and
  the running original-probe group, then completely re-read v4, the analysis
  README, library plan and selected index/probe tools. The supplied original
  check, Hello index query and existing pinned SDL2/zlib factories pass again,
  including all 435 truncated gzip prefixes. REA tools remain unavailable;
  retained WABT decompile and indexed original instructions/WAT remain the
  analysis inputs. No host registration or toolchain lock was changed.
  Resuming standard Settings content, browser preference effects and Credits
  legal-link interaction. Root `RECOVERY.md` remains the sole progress ledger.
  The scroll-layout differential has 1,584 zero-mismatch cases across all
  four tabs, both retained styles, cold measurement and numeric boundaries;
  warm-cache behavior was also rechecked directly against the original.
  Credits legal links are not yet differentially verified or browser-exposed.
- Instruction checkpoint on 2026-12-29 at 06:18 CST: paused all workers,
  re-read v4, the complete analysis README, library plan and tool sources,
  then resumed the existing Settings boundaries. The supplied original
  check and Hello index query pass again. Re-ran the existing pinned
  SDL2/zlib factories: valid/corrupt/bounded gzip, all 435 truncated prefixes
  and SDL event ordering pass. This does not prove production integration
  or original library-version equivalence. Root `RECOVERY.md` remains the
  single progress ledger; detailed reports retain failed and passing runs.
  Single-pointer scroll capture and absolute content geometry now pass
  563 original differentials with zero mismatches:
  `reports/client/settings-scroll-input-checkpoint-2026-12-29.json`.
  Complete Settings input routing, popup, Credits and persistence integration
  are still pending; no partial Settings route has been exposed.
- Paused all workers and completed the requested `agent/` instruction
  checkpoint on 2026-12-29 at 05:54 CST. Re-read v4, the complete analysis
  README, library plan and the selected tool sources. Root `RECOVERY.md`
  remains the single progress ledger. The supplied original check and Hello
  index query pass. REA tools are absent; continue with retained WABT
  decompile, indexed instructions/WAT and unchanged-body probes, without
  altering host registration. Re-executed the existing SDL2/zlib factories:
  both pass, including 435 truncated gzip prefixes and SDL event ordering.
  Existing reports and artifacts were not overwritten. This does not select
  an unverified original library version or establish production integration.
  Current independent work covers scrollbars, dropdown popup and markup/
  Credits; the Settings route is still unexposed pending complete integration.
- Reconfirmed the complete `agent/AGENTS.md` v4 instructions and analysis
  README/library plan on 2026-12-29 before continuing. Root `RECOVERY.md`
  remains the sole progress ledger. Supplied `index.py`, retained
  `wasm-decompile` output and unchanged-body probes are in active use;
  REA tools are still absent, and no host configuration was changed.
- Settings dropdown construction/measurement/focus/keyboard now passes
  13,374 original/candidate differentials with zero mismatches. Credits'
  inner measurement tree passes 54 exact cases with explicit wrapped-text
  dependencies. The width-fit, disabled-zoom scroll motion passes 1,692
  bit-level cases, strict native, ASan/UBSan and pinned Emscripten/Node
  checks. Reports: `reports/client/settings-dropdown-candidate-2026-12-29/`,
  `reports/client/settings-credits-stack-differential-2026-12-29-v2.json`
  and `reports/client/settings-scroll-motion-differential-2026-12-29-v2.json`.
  The first scroll report is retained as failed (216 timestamp-only
  differences); corrected stale-input activity handling passes v2.
  The browser source list and semantic harness now include these standalone
  components. The original-probe group passes 53/53 and the new diagnostic/
  release owner/network/build checks pass 23/23. Offline and real-native
  browser regressions pass desktop, DPR2 and rotated phone, including natural
  Guest, same-owner resume, HTTP401 rejection and HTTP204/discovery503
  isolation; Ready was not clicked. Reports/screenshots:
  `reports/client/home-settings-core-offline-20261229/` and
  `reports/client/home-settings-core-network-20261229/`.
  Diagnostic Wasm:
  `6e32ca94319c0dea7d41e44ce816854edcccda00aab5113ee5108f21dfe48b52`;
  release:
  `3e2243a861ce33e2d6f5ff7dfecc020e615b7fa363c6b9c1c03b6508f236c519`.
  These do not establish Settings-page acceptance. The complete modified
  candidate/core harness remains pending while new components are in flight.
- Original Settings local-preference reactions are observed independently:
  Realm persists even empty Automatic and prepares a later-frame reconnect;
  Quality coalesces an asynchronous save using the latest selection;
  Language changes the stored preference without immediately replacing the
  initialized language. Storage failures escape the observed regions.
  Evidence: `docs/client/recovery/settings-storage-evidence.md` and
  `reports/client/settings-storage-original-2026-12-29/report.json`.
  Candidate preference owner, dropdown painting, wrapping/markup,
  scroll capture/clipping and page integration remain in progress.
  These local checks do not establish a complete Settings page; it stays
  unexposed and production stays frozen.
- Shared `ClientClock` now owns homepage time. Initial host binding takes the
  original initial/returned pair, grass uses the initial origin, render-scoped
  RAII caches only the sample fields, and Ready/nickname/Passkey consumers share
  that clock. Async nickname errors still sample the live host. The original
  integer import coerces `performance.now` itself to zero in normal browsers,
  selecting `Date.now`; the candidate preserves that observed conversion.
  Diagnostic/release owner/network/build checks pass 23/23, runner 21/21, and
  clock tests pass strict native, ASan/UBSan and pinned Emscripten/Node. Offline
  and real-native browser checks pass desktop, DPR2 and rotated phone, including
  Guest, same-owner resume, HTTP401 and HTTP204/discovery503 isolation.
  `playing=false`, `unsupportedTypes=0`; Ready was not clicked. Reports:
  `reports/client/home-clock-offline-v3-20261229/` and
  `reports/client/home-clock-network-v3-20261229/`. Diagnostic Wasm:
  `76295b315ca0c0887ce077f2a04cd09d02ac17c212fc59c256fa4af78aa1eb18`;
  release:
  `3e2243a861ce33e2d6f5ff7dfecc020e615b7fa363c6b9c1c03b6508f236c519`.
  Original-glue observations are retained under `reports/client/startup-clock-*`;
  they do not establish complete constructor/startup sampling equivalence.
- Settings outer wrapper passes 288 original/candidate differentials plus
  native, ASan/UBSan and pinned Emscripten checks. Evidence:
  `docs/client/recovery/settings-outer-evidence.md`. Typed plain-checkbox and
  Game/Graphics/Controls content stacks now pass 2052 original/candidate
  differentials with zero mismatches; evidence:
  `docs/client/recovery/settings-content-evidence.md`. The browser target
  includes these sources, but no Settings page route uses them yet. Dropdown
  construction is now independently observed: Realm has Automatic/Juliett/
  Romeo/Sierra, Quality has Low/Medium/High, and Language has the eight
  recovered choices, with exact defaults, row height, font and outline;
  evidence: `docs/client/recovery/settings-dropdown-evidence.md`. Selection
  keyboard popup navigation is also observed (hover initializes to the
  selected item; Up/Down wrap without changing the selected value; focus
  release clears the global owner). Selection callbacks, translation reload,
  local storage, warning wrapping,
  scrolling/input clipping, panel integration and Credits remain open. The
  dropdown observation does not yet justify exposing a Settings page.
  Do not expose an empty or partial Settings page as a completed homepage action.
- Floating Basic/Rose petal models pass 156 scenarios and 1,835 original frame
  comparisons. Browser integration remains blocked on the complete inventory
  renderer and shared random-consumption order; unknown types cannot be
  filtered out to claim a complete animation.
- Passkey C++ owner, typed browser host and deferred session replacement are
  connected. Diagnostic/release build, owner and network integration passes
  19/19, including exact assertion57 bytes, owned challenge lifetime, duplicate
  callback suppression, stale-owner rejection, one-shot profile/unknown
  advisories and server82 next-frame replacement. Runner/I/O/host checks pass
  34/34. Candidate v2 offline and real-native browser checks pass all three
  viewports, Guest, resume, HTTP401 and HTTP204/discovery503 isolation; Ready
  was not clicked. Reports/screenshots:
  `reports/client/home-passkey-offline-v2-20261229/` and
  `reports/client/home-passkey-network-v2-20261229/`.
  Diagnostic Wasm:
  `94eb340d2ed29144d2566a5be7ef8c19fdda7435af8d3f6a4ad488889eec186d`;
  release:
  `624f765e9119113940c46136963429c1d8354d7b427e1862ebcdacd1974d300a`.
  The first build failed on an unsupported SDK `typed_memory_view<std::byte>`
  and a missing designated initializer; v2 fixes both without changing
  compiler flags. The later binder rejection check is not in those immutable
  v2 assets yet. Actual browser WebAuthn/native acceptance is being checked
  separately and is not claimed by the controlled owner fixtures.
- Independent Passkey probes preserve every original function body and pass
  112 command-writer cases, 30 lifecycle cases, 16 callback-registry cases and
  nine server3/server82 cursor cases. Native, sanitized and pinned
  Emscripten core checks pass 604 assertions. Standard browser API adaptation
  only is restored; no cryptographic algorithm or protection is reimplemented.
- Settings title/close/four-tab subtree passes 82 original/candidate
  differentials and native, sanitized and Emscripten lifetime/input checks.
  `reports/client/settings-chrome-differential-20261229-v2.json`.
  It is not exposed as an empty Settings page: outer wrapper, contents,
  scrolling, dropdowns and persistence remain the next boundaries.
- Re-read `agent/AGENTS.md`, the analysis README, library plan and local tool
  guidance before resuming on 2026-12-29. WABT decompile remains the navigation
  aid; original instructions/WAT and unchanged-body probes resolve exact
  behavior. REA MCP is still absent, so no new REA session or configuration
  change was made.
- Fresh diagnostic/release builds include the nickname editor and runner
  failure cleanup. Build/network/owner integration passes 13/13; runner,
  nickname host and original Passkey-prompt checks pass 31/31. Offline and
  real-native browser runs pass desktop, DPR2 and rotated phone, including
  Guest, same-owner reconnect, HTTP401 rejection and HTTP204/discovery503
  isolation. No Ready action was performed. Reports/screenshots:
  `reports/client/home-resumed-offline-20261229/` and
  `reports/client/home-resumed-native-live-20261229/`.
  Diagnostic Wasm:
  `6a9a42fcb1135b9540dd40429c5333e7d8e3b02928ae35ccb409084989136cbc`;
  release Wasm:
  `c8e3410c53daaa25717a77ca9ce35c1f7819d1b2f3a0f1d3bc5d00b0a03576c3`.
- Independent Settings panel semantics pass strict native, ASan/UBSan and
  518 original-expression differentials for double alpha, pre-initialization
  input branches, Controls visibility, placement and content sizing.
  `reports/client/settings-panel-semantics-20261229/report.json`.
  Widget descriptors are not a complete rendered Settings page; wrapper,
  tabs, close, scroll, dropdown and persistence remain unaccepted.
- The new typed native transport and browser I/O are integrated in source.
  Shared existing wire code is compiled by both client and server; a duplicate
  generated protocol-header include regression was fixed with a common include
  guard. Protocol tests pass 24/24 and native wire/protocol/reliable CTest passes
  11/11. This is functional interoperability, not new codec research.
- `HomeProfile` outer parser covers fixed fields and sparse tags 1-16.
  Original tail differential probes pass 105 cases; settings snapshot probes
  pass 79 checkbox-projection fixtures. Tag15 owns its profile copy only: six
  original dispatcher probes confirm it neither initializes current settings
  nor clears current dirty fields. Current-settings initialization and conflict
  replies use command90; command43 acknowledges only fields actually received.
  The complete 25-field settings snapshot and writer pass 1,078 decode/writer
  and 855 reconciliation cases; sparse command43 passes 2,227 cases.
  The Settings widget tree and browser persistence are not yet accepted.
- Fresh diagnostic/release candidates built and passed typed network/auth
  checks. The complete fresh suite passed 100 Node and 100 Emscripten core
  checks; 12 legacy fixtures were explicitly skipped, and the separate original
  probe suite passed 13/13. The earlier 64KiB test-stack failure remains
  recorded; the successful rerun uses a 1MiB stack and overflow checking.
  Report: `reports/client/home-network-semantic-v2/report.json`.
- Real browser/native-server checks passed desktop, DPR2 and rotated phone.
  Fresh Hello, Guest request27, profile/settings delivery, receipts, native
  token persistence, same-logical-group resume and stored-token HTTP204 were
  observed. Resume retains epoch, request ACK, world instance and accepted
  request count; it does not resend Guest initialization. Server reports
  `playing=false` and `unsupportedTypes=0`. Latest report and screenshots:
  `reports/client/home-network-v2-auth-live-v2/`. No Ready click was performed.
- The same check also passed real HTTP401 rejection of an unregistered
  credential without discovery/socket creation, then fresh Guest recovery
  after removing the rejected stored credential. A separately labelled
  discovery-503 injection after real HTTP204 leaves bearer verification true,
  native profile readiness false, and the title surface nonblank. The prior
  failed checker run timed out waiting for browser `networkidle`; it is
  retained under `reports/client/home-network-v2-auth-live/`, not counted as a
  passing run. The revised check waits for explicit state transitions.
- Exact candidate identity for those browser results: diagnostic Wasm
  `5f02580c71815ca930a8a501535ae756c705b2100414d026af1c1542daca8ba0`;
  release Wasm
  `9f4a25da6f71df7ad315fa5510d417113def7433cb182e2acc2e71d66b9558a4`.
  These artifacts precede the in-progress full settings-profile extension.
- The browser owner now distinguishes first epoch adoption, same-owner physical
  reconnect, higher-epoch replacement and explicit fresh begin. Same-owner
  reconnect retains profile freshness, account data, world and current settings,
  without resending identity27. Replacement clears owner-local state and old
  queued settings commands, preserves account/current-setting values, and
  resubmits selected identity before processing new profile effects.
- Typed `HomeWorld` now decodes the ordinary six-record server homepage snapshot.
  Original differential tests cover 16 lifecycle/tick cases, independent shop9
  and time25 owners, the actual server fixture, and 158 view cases. Unknown
  fields/components/commands stop with bounded diagnostics and retain earlier
  mutations. The actual first view drives title selection; snapshot completeness
  is not an invented readiness gate.
- Fresh diagnostic/release builds passed 11 owner/network/build integration
  checks, including profile failure/skip behavior and settings handoff. Profile72
  failure drops live account data but preserves previously true freshness,
  matching 20 original cases. Six focused original/core wrappers also passed:
  world, view, title stages, profile replacement, Ready predicates and settings.
- Real browser/native-server checks passed desktop, DPR2 and rotated phone for
  the new owner integration. All snapshots were complete; Guest reached typed
  Ready stage7 from the wire-delivered first view. Reconnect preserved freshness,
  view handle, title stage, settings, epoch and request ACK. HTTP401 rejection
  and HTTP204/discovery503 isolation also passed. No Ready click occurred.
  Reports/screenshots: `reports/client/home-owner-world-live-20261229/` and
  `reports/client/home-owner-world-offline-20261229/`.
- Exact new artifacts: diagnostic Wasm
  `7e0b9ea24e352385290a76ea11ca8a38e5c45ef52e16f6a674762cb078575a85`;
  release Wasm
  `e71448094639422826527fac6381251428c4ecd8d9d06ca1ee282f351831247a`.
  These supersede the earlier owner-development builds for this acceptance.
- The typed Ready composite renderer is now integrated: owned nickname/Guest,
  original Ready paths, wrapping biome chooser, red LockedInHel and conditional
  GuestLimitation. Nicknames use SDK `snprintf` with the original 64-byte
  destination. Wire-delivered Unix time, active owner and profile freshness
  retain separate roles. The 10,244 original biome-gate/visibility cases pass.
  Complete post-selection prompts, settings/pages, floating petals and
  successful profile-cache persistence remain blockers. Production is frozen.
- Ready layout passes 241 original bit-exact measurements, including 185
  primary and 56 composite fixtures, plus nine bounded nickname cases.
  Independent row-transition probes compare 25,680 original/candidate cases.
  The model passes 2,114 toggle and 1,024 biome-gate scenarios.
- Twelve full Ready scenes now match all six measured float components and
  the complete normalized text/rounded-rectangle streams. The first
  differential found a missing biome backdrop; the second found its trailing
  20px layout spacer was incorrectly painted. The final renderer paints the
  named padded-grid extent, leaving that spacer unpainted. Reports v1/v2 remain
  retained; the passing report is
  `reports/client/home-ready-scene-differential-20261229-v3.json`.
  These fixtures use an explicit half-font-size-per-codepoint metric, not
  browser font/pixel acceptance; original paths have separate extraction tests.
- Original Ready construction/drawing observations retain all 7,572 original
  function bodies and explicit controlled profile/owner/time fixtures.
  Report: `reports/client/home-ready-composite-20261229/report.json`.
  Native activation now preserves global Enter pressed edges before the
  current-generation mouse/completed-touch check. Full focus/touch ownership
  and the original shortcut-context gate remain integration boundaries.
- Before activation/backdrop integration, real native/browser tests passed
  desktop, DPR2 and rotated phone with visible Ready/nickname/GuestLimitation,
  reconnect, HTTP401 and HTTP204/discovery503 boundaries. No Ready action was
  triggered. Evidence: `reports/client/home-ready-render-live-v2-20261229/`.
  The earlier run under `home-ready-render-live-20261229/` failed because the
  checker required visual progress exactly 1; original float storage settles
  above 0.9999 but below 1. The corrected checker uses the original drawing
  threshold.
- Fresh activation/backdrop builds pass 11 diagnostic/release owner/network/
  build checks and 31 original-probe checks. Both offline and real-native
  browser runs pass three viewports. Latest reports/screenshots:
  `reports/client/home-ready-activation-offline-20261229/` and
  `reports/client/home-ready-activation-live-20261229/`.
  The native server retains `playing=false`, `unsupportedTypes=0`, same-owner
  resume, stored-token HTTP204 and the HTTP401/discovery503 isolation checks.
  The normal Guest profile has no biome group or Hel deadline, so those
  conditional views are covered by controlled differentials, not this live run.
  No live Ready action was triggered.
- Latest artifact identity: diagnostic Wasm
  `746a72c4c62c153c754ecb14f3ab57d115979ba2e71f4fdda9f8c32cd541f9a5`;
  release Wasm
  `6b31430f7329cd1f24372c9d18b810fa958f2fd28da759f1438dec81e1682408`.
  Artifact-independent scene tests pass strict native O2, ASan/UBSan and
  Emscripten/Node, including exact backdrop opacity/extent, label ownership,
  localization refresh, key edges and natural pointer command submission.
  Independent source review found no further confirmed Ready integration bug.
- The full semantic run exposed test-only `HomeWorld` fixture dependencies:
  its shared server projection requires repository/server include roots and
  exceptions-enabled SDK libraries. Scoped flags now apply only to that core
  test; browser runtime flags remain unchanged. After warming the exact cache,
  independent frozen-cache compile and execution pass. The initial complete
  run is retained as failed. The fresh complete rerun passed 104 Node tests
  and 114 Emscripten core programs, with 12 explicitly isolated legacy tests
  skipped. Log: `reports/client/home-ready-semantic-20261229.log`. The browser
  suite includes the actual owner lifecycle/profile-replacement test.
- Paused existing workers and re-read the complete v4 requirements, analysis
  README, library plan and tool sources on 2026-12-29 at the user's request.
  Root `RECOVERY.md` remains the single progress ledger; detailed reports are
  evidence, not competing stage checklists. Use the retained `wasm-decompile`
  output for navigation and indexed original instructions/WAT for exact
  constants, branches and ordering.
- `agent/client-analysis/check.cjs` passed against the selected original:
  stack cases, wheel accumulator, once-only callback and bounded quit gate.
  The check and `index.py` Hello query were rerun successfully on 2026-12-29.
  REA MCP tools remain unavailable in this session; the local CLI reports a
  stale Codex registration. No host configuration was changed. Local WABT and
  the supplied analysis tools remain usable; their observations are not new
  REA Evidence records.
- The latest instruction checkpoint re-read v4, the analysis README and
  library plan before resuming. The supplied `index.py` was used to inspect
  the original nickname renderer; retained WABT 1.0.41 decompile/WAT outputs
  remain the navigation and exact-comparison inputs. Nickname and
  Passkey-required prompts are the active homepage gaps, not accepted views.
  Nickname filtering will reuse the SDK's `std::regex` and exact packaged
  data rather than reimplement the regular-expression engine.
- The focused browser/recovery suite now passes 60 Node tests, including the
  full diagnostic browser build, typed bindings, Canvas/text hosts, runner
  lifecycle, fake-landscape phone handling, and recovered login-icon
  extraction. This remains a focused suite rather than full homepage
  acceptance.
- Profile header/fixed-field, toolbar authorization gate and text-document
  work is being retained. Focused reports name their exact input hashes and
  limitations; original-dependent probes stay separate from candidate-only
  tests.
- The browser target now has an explicit source list and a generated
  Emscripten/Embind entry, excluding old ABI/memory bridges and
  `host/original_canvas/`. `FrameLifecycle` owns the first frame, surface/input/
  render/flush/input-tail order; one browser rAF drives later frames.
- `node --test tests/client/browser-build.test.mjs` passed 5/5 after building
  diagnostic and release. It checks emitted artifacts, typed bindings, no
  usable exported heap, dependency exclusions, startup/disposal and honest
  incomplete-acceptance metadata. `home-runner.test.mjs` passed 2/2.
- `home-canvas-runtime.test.mjs` passed 18/18. The typed consumer uses native
  Canvas/Path2D APIs and format-bounded command bytes. It preserves original
  color/font/enum/bit behavior and image batch aliasing, callback ordering
  and cleanup. Browser pixels are still unverified.
- The SDK cache lacked Embind. Build scripts now default to the writable
  `build/client/emscripten-cache`; compiler/SDK executable hashes remain
  locked. `EM_FROZEN_CACHE=1` is available for a prepared-cache check.
  Browser compile and link both disable RTTI using the SDK-supported
  Embind configuration. Release import-name minification is retained;
  a single-character module name is not an ABI identity check.
- The original title/login scene is now composed in the typed browser entry.
  It loads the client-owned Ubuntu font before runtime creation and uses native
  Canvas text width/bounds. All seven login translations have owned C++ strings.
  Missing native bounds use the separately recovered C++ fallback.
- Scrolling grass now uses the recovered coordinate seed, SDK `std::ranlux24`
  and distribution, four original typed path assets, and persistent tiled
  surfaces. Stable frames compose a cached surface instead of redrawing tiles.
  Toolbar icon and tooltip providers are integrated; their authorization gate
  remains closed before identity selection.
- The browser host now reproduces the original portrait-phone
  `data-fake-landscape` surface: a 390x844 CSS phone uses a 2532x1170
  framebuffer at DPR3 with the original CSS rotation and inverse pointer
  transform. This was verified against the original rotated phone capture;
  no GuestInfo clipping remains.
- Guest release now performs the bounded native transition: it sets typed
  `guest_selected`, submits one `IdentityOperation`, and exposes the resulting
  `initialize` action (application command 27) in the candidate snapshot.
  It does not claim profile readiness, current scene, or Ready/playable state.
- Candidate `build/client/home-phone-check-20261228` passed browser startup,
  nonblank/full-opacity pixels, actual Guest pointer-release action and resize
  at 1280x720 DPR1, 1280x720 DPR2, and 390x844 DPR3.
  No console/page errors or external requests were observed. Wasm SHA-256:
  `3d23fbbcec63fa57ae587f6f348636fec612682ee83fd048d99a5fa1794b322b`.
  Screenshots and assertions:
  `reports/client/home-phone-check-20261228/{desktop.png,desktop-dpr2.png,phone.png,report.json}`.
- The original rotated phone capture and the rebuilt candidate both keep the
  two GuestInfo lines fully visible. The phone uses the original host
  `data-fake-landscape` CSS and a 2532x1170 framebuffer at DPR3; no wrapping,
  cropping, or text shrinking was added.
- Login icon resources/renderers are connected through the typed title-scene
  provider and covered by extraction/core tests. Natural Guest currently
  records the typed selection and `initialize` identity action, not a
  completed native identity/session transition.
  Background floating petals, complete post-selection widgets, selected pages
  and all settings interactions remain open.
- Exact original title-selection animation is retained in
  `docs/client/recovery/title-selection-animation-evidence.md`: natural Guest
  input reveals the title/Connecting/toolbar transition; WAT verifies separate
  layout/visual progress, original rates, wrapper padding and stack recentering.
  The controlled-failure capture opens no WebSocket and establishes neither
  profile readiness nor authorization. This addition is evidence only.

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
node tools/client/recovery/build.mjs --runtime browser --config diagnostic --out build/client/home-candidate
node tools/client/recovery/home-browser-check.mjs --candidate build/client/home-candidate --out reports/client/home-candidate
node tools/client/recovery/home-settings-browser-check.mjs --candidate build/client/home-settings-page-release-20261229 --native build/world_host_dev --out reports/client/home-settings-page-release-native-v1-20261229
python3 -m http.server 8080 --bind 127.0.0.1 --directory build/client/home-candidate
node tools/client/recovery/home-server.mjs --candidate build/client/home-network-diagnostic-typed-v2 --native build/world_host_dev --port 8087
node tools/client/recovery/home-network-browser-check.mjs --candidate build/client/home-network-diagnostic-typed-v2 --native build/world_host_dev --out reports/client/home-network-v2-auth-live-v2
env CLIENT_BROWSER_DIAGNOSTIC_DIRECTORY=build/client/home-owner-final-diagnostic-20261229 CLIENT_BROWSER_RELEASE_DIRECTORY=build/client/home-owner-final-release-20261229 node --test tests/client/home-browser-owner.test.mjs tests/client/browser-network-runtime.test.mjs tests/client/browser-build.test.mjs
node tools/client/recovery/home-network-browser-check.mjs --candidate build/client/home-owner-final-diagnostic-20261229 --native build/world_host_dev --out reports/client/home-owner-world-live-20261229
env CLIENT_BROWSER_DIAGNOSTIC_DIRECTORY=build/client/home-clock-diagnostic-v3-20261229 CLIENT_BROWSER_RELEASE_DIRECTORY=build/client/home-clock-release-v3-20261229 node --test tests/client/home-browser-owner.test.mjs tests/client/browser-network-runtime.test.mjs tests/client/browser-build.test.mjs
node tools/client/recovery/home-browser-check.mjs --candidate build/client/home-clock-diagnostic-v3-20261229 --out reports/client/home-clock-offline-v3-20261229
node tools/client/recovery/home-network-browser-check.mjs --candidate build/client/home-clock-diagnostic-v3-20261229 --native build/world_host_dev --out reports/client/home-clock-network-v3-20261229
node tools/client/recovery/home-server.mjs --candidate build/client/home-clock-diagnostic-v3-20261229 --native build/world_host_dev --port 8087
```

The index command must be run from `agent/client-analysis/` for SQL queries,
because its prebuilt database path is relative to that directory.
Existing detailed recovery documents/reports remain evidence, not the progress
ledger. Subsequent stage results, startup commands, screenshots, reproduction
steps and differences are recorded here.

The build output directory must be new. Open `http://127.0.0.1:8080/`, verify
the title and four supported login choices, hold/release Guest, and resize.
The browser check repeats these actions without reading or modifying original
client memory. It does not assert successful login or a complete homepage.

The native-server preview is an independent hash-allowlisted candidate route;
it does not adapt or load the frozen client. Open `http://localhost:8087/`
for browser account-origin compatibility. Guest is a natural pointer release;
the automated network check also reconnects and reloads, but never clicks
Ready. The preview owns a temporary native database and removes it on exit.
