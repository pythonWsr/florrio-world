# Settings Browser Preferences Boundary

## Scope

This adds independently verified composition and browser effects for the
existing high-level Settings preferences. It does not claim natural Settings
page, dropdown, screenshot, reconnect, server authorization, or Ready
acceptance. HomeApplication, HomeScene, CMake and shared harness integration
are outside this component change.

- `client/ui/settings_browser_preferences.{hpp,cpp}` owns the store, complete
  local record and scalar/Realm preferences in dependency lifetime order.
- `client/browser/settings_preferences_host.{hpp,cpp}` adapts five typed
  `emscripten::val` callbacks without another model or global Embind owner.
- `client/host/home_settings_preferences_runtime.mjs` owns browser
  localStorage effects, asynchronous timeout delivery and timer cancellation.
- `tests/client/settings-browser-preferences-core.test.cpp` tests lifetime
  composition and partial-state failure behavior natively.
- `tests/client/settings-browser-preferences-val-driver.cpp` is a test-only
  Embind owner, not a browser application entry point.
- `tests/client/{settings-browser-preferences-val,home-settings-preferences-runtime}.test.mjs`
  test actual SDK-generated Wasm/val calls and the browser effects separately.

The application installs its own C++ callbacks for save scheduling and Realm
connection preparation. The JS effects only call `settingsLocalSaveTimer()`
when a previously accepted timeout fires. They do not choose a Realm, construct
a connection, serialize a settings command or modify authorization.

## Preserved Semantics

`initialize_local_record()` calls the existing complete-record decoder once
per owner lifetime, before initial dropdown selection is constructed. Its
guard is set only after initialization returns. Repeated calls retain current
Quality, scale, favorites and a pending dirty save instead of reloading
localStorage or resetting live state.

The complete record is supplied by the existing `SettingsLocalRecordOwner`;
no scalar-only encoding or duplicate favorites container was introduced.
The existing `SettingsPreferencesOwner` still controls low-byte Quality
comparison, immediate state update, one dirty-latched zero-delay save and
clear-dirty-before-encoding order. It also retains Realm comparison/storage/
preparation order and Language's no-immediate-reload behavior.

The JS capability effect only accesses the localStorage property inside a
try/catch. It performs no write/read verification probe. Read, assignment,
deletion and timeout failures remain observable without rollback or retry.
Storage keys are selected from typed C++ keys through the existing name
mapping. JS does not maintain a preference cache.

Reads retain the original C-string bridge boundary using ordinary
`std::string::find`/`resize`: a nonempty stored string is truncated at its
first NUL. A leading NUL therefore yields a present empty string, which remains
positive-cached and is decoded as a present empty record. An actual empty
localStorage value is falsey and yields `nullopt` instead. The store trusts
this typed optional distinction and no longer collapses every empty string to
absence. The unchanged-original differential includes Language prefix and
leading-NUL cases.

The browser effect tracks timer handles only for resource cancellation. Every
accepted C++ schedule request is forwarded; JS does not independently coalesce
or infer dirty state. Disposal cancels outstanding handles and prevents
captured stale callbacks from calling a destroyed C++ owner.

## Sources

Original build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
Wasm SHA-256:
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
JavaScript SHA-256:
`bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.

The preserved owner semantics are established by the unchanged-body probes
and evidence in `settings-storage-evidence.md`,
`settings-preferences-evidence.md` and `settings-local-record-evidence.md`.
Original JS storage selectors 4624894, 4624956, 4625006 and 4632807 use
property assignment, delete, falsey-as-null read and property-access
availability respectively. Timeout selector 4624324 schedules asynchronously.
Those identities occur only in analysis, not candidate runtime code.

REA tools were unavailable. These are local artifact observations and SDK
executions, not REA Evidence.

## Validation

- Strict native core execution passes with ASAN/UBSAN, including once-only
  default/loaded initialization, complete favorites preservation, coalesced
  saves, Realm preparation order, failed-read retry, cache-before-write and
  dirty-before-save failures.
- Actual Emscripten 6.0.10_1 generated Wasm/Embind executes typed strings,
  callbacks, optional reads and full-record lifetime under `-fno-exceptions`
  and `-fno-rtti`, with `EMSCRIPTEN_HAS_UNBOUND_TYPE_NAMES=0`.
- Injected JS read/set/delete/setTimeout exception identity crosses the
  actual val boundary. Bounded post-failure assertions confirm the existing
  owner state and cache order; they do not claim natural frame continuation.
- A real host event-loop turn saves the latest of two Quality changes only
  after the caller returns. Controlled timers additionally test cancellation
  and captured stale callbacks.
- Existing local-record/preferences/storage unchanged-original probes remain
  passing alongside the new checks.

The expanded preference differential retains 19 scenarios and 80 reactions
with zero mismatches at
`reports/client/settings-preferences-browser-boundary-2026-12-29/report.json`,
SHA-256
`0e3dbe2c5ca507e4f90415ffa42b5a9b28dd171a731fe63efd8cc69ac7602efd`.
Earlier 17-scenario reports were not overwritten. The focused Node execution
above passes all 16 tests.

```sh
node --test tests/client/home-settings-preferences-runtime.test.mjs \
  tests/client/settings-browser-preferences-val.test.mjs \
  tests/client/settings-local-record-probe.test.mjs \
  tests/client/settings-preferences-probe.test.mjs \
  tests/client/settings-storage-probe.test.mjs

c++ -std=c++20 -O1 -g -fsanitize=address,undefined \
  -fno-omit-frame-pointer -Wall -Wextra -Werror \
  -fno-fast-math -ffp-contract=off -Iclient \
  tests/client/settings-browser-preferences-core.test.cpp \
  client/ui/settings_browser_preferences.cpp \
  client/ui/settings_preferences.cpp client/ui/settings_local_record.cpp \
  client/net/packet_reader.cpp client/net/packet_writer.cpp \
  -o /private/tmp/settings-browser-preferences-core
/private/tmp/settings-browser-preferences-core
```

## Remaining Boundaries

The val tests use the real generated module in Node and declared Storage
effects, not a natural browser Settings interaction. Browser build packaging,
the live application owner, rendering-resolution changes, startup locale/
Realm selection, server checkbox synchronization and accepted reconnect/Hello
remain separate integration acceptance.

The SDK val fixtures cover untruncated strings, nonempty C-string prefixes,
leading NUL, and genuine empty stored strings. Large allocations, malformed
UTF-16 storage strings and platform-specific Storage implementation behavior
remain outside these bounded checks.
