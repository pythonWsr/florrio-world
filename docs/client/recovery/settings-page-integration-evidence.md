# Settings Page Composition Evidence

## Identity And Scope

- Original build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Browser check candidate (diagnostic):
  `build/client/home-settings-page-diagnostic-v12-20261229`.
- Diagnostic Wasm SHA-256:
  `c0ab4982cc44ab85de664cbfd5447ff427000b6cf39cafcf161aa3e0c773285c`.
- JavaScript test runner: `tools/client/recovery/home-settings-browser-check.mjs`.
- Artifact-independent regression: `tests/client/settings-page-core.test.cpp`,
  run by `tools/client/recovery/test-semantic.mjs` as `settings-page`.

This record covers the typed candidate composition and its natural browser
interactions. It is not an original/candidate pixel differential, complete
Settings keyboard/focus equivalence, or complete homepage acceptance.
Production still selects the frozen client.

## Composed Behavior

`HomeApplication` owns a single `ui::SettingsPage` for its lifetime. The page
combines the recovered outer frame, chrome, four tab pages, per-tab scroll and
scrollbars, dropdown popup ownership, fifteen checkbox-to-`SettingsModel`
bindings, local browser preference reactions and the two Credits URL actions.
The browser runner forwards wheel and pointer input; Settings still makes every
input-scope, layout, state and rendering decision in C++.

The host refreshes localized chrome, dropdown choices, checkbox labels,
warnings, Credits text and legal-link labels from the packaged localization
catalog. Settings opens through the existing Escape shortcut and closes through
its close control or Escape. While Settings is open, title-login activation is
suppressed and non-Settings toolbar targets are not selected.

The originally failing interaction was isolated to input capture. The scroll
target was marked `retain_capture` for its whole lifetime; with a fast press and
release in the same frame after a popup choice, that target consumed the next
click's release before the Game tab could observe it. Removing the permanent
capture preserves direct drag scroll handling (which already follows pointer
state) and lets topmost registered controls receive each new click. The
`settings-page` regression reproduces the popup choice followed by Game-tab and
close activation.

## Evidence

### Native server browser run

`reports/client/home-settings-page-native-v3-20261229/report.json` records:

- Desktop 1280x720 DPR1, desktop DPR2 and rotated phone 390x844 DPR3, all with
  real native Guest/profile/settings initialization.
- On every viewport, an `Equip drops` click changes the bound model from true
  to false, sends the settings command and reaches server acknowledgement
  `requestAck` 1 -> 2; restoring it reaches 3, with `settingsDirty=false`.
- Quality High -> Low closes the popup, changes local Quality to 0 and persists
  `florrio_settings = "AAAAgD8BAA=="` with no pending save.
- Switching Graphics -> Game after popup selection remains functional.
- Realm Automatic -> Romeo (EU) stores `florrio_realm = "vultr-frankfurt"`,
  prepares that realm, performs the deferred owner restart and opens a second
  real WebSocket (`homeSocketCount` 1 -> 2). The remounted native profile and
  settings finish initialization on the new socket.
- Credits Privacy Policy invokes the browser URL host with `pp.txt`; close
  dismisses the page.
- A separate zh-CN context opens Discord and QQ at their distinct toolbar
  positions (`https://discord.com/invite/TRMtDSE`,
  `https://qm.qq.com/q/5dMiUwLocg`). en-US shows only Discord at its earlier
  position, matching QQ's navigator-language eligibility.
- No page/console errors and no external browser requests escaped the test
  route; URL effects were observed through the controlled `open` host.

The same script with no native session records
`reports/client/home-settings-page-offline-v9-20261229/report.json`: all three
viewports open all four tabs, exercise the Quality popup and local storage,
scroll phone Credits with a drag, trigger Privacy Policy, close Settings and
verify the desktop Discord action. Offline profile-less checkbox mutation is
intentionally not asserted because account settings are not initialized.

### Artifact-independent regression

`settings-page` constructs the complete page against deterministic text and
clock hosts and routes real pointer generations through `InputRegistry`. It
asserts that:

1. a rendered checkbox toggles the initialized `SettingsModel` and queues a
   settings command after flush;
2. Graphics tab selection commits and rebinds the following frame;
3. the Quality popup opens through its registered target and closes by popup
   selection;
4. the following Game tab click succeeds (the capture regression); and
5. the close target returns the shared page selection to Home.

The focused test passed under the pinned Emscripten compiler with the suite's
1 MiB stack. Two pre-existing suite infrastructure defects found during the
full run were corrected: the Credits-links fixture moved its 1 MiB
`CanvasCommands` storage off the stack, and the Nickname-prompt core recipe now
lists the recovered ready-arrow path sources it uses.

## Remaining Boundaries

- Realm reconnect uses the candidate browser I/O adapter's currently discovered
  server. The adapter still starts from its typed `world-map-0` target and does
  not yet implement the original multi-region discovery/latency selection.
  Realm state, deferred restart and a real replacement socket are verified;
  region-endpoint choice is not.
- Settings focus/keyboard navigation, drag/scrollbar interaction on every
  device, storage-failure browser propagation and localization live reload are
  not exhaustively compared with the original.
- Account/Login, Achievements, Guild, Mob Gallery, Shop, Changelog, Craft,
  Talent and Inventory pages still lack renderers. Some toolbar eligibility,
  visibility and attention providers also remain unwired. Therefore this work
  does not complete homepage acceptance.
