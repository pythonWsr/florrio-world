# Settings Preferences Candidate

This restores the bounded Settings local-preference reactions as high-level
C++20. It does not claim a complete Settings page, browser persistence
acceptance, full local-record codec, or live reconnect acceptance.

## Sources And Identity

- Original build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Original Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Original JavaScript SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Candidate: `client/ui/settings_preferences.hpp/.cpp`.
- Native/SDK core test: `tests/client/settings-preferences-core.test.cpp`.
- Differential driver:
  `tests/client/settings-preferences-probe-driver.cpp`.
- Differential probe:
  `tools/client/recovery/settings-preferences-probe.mjs`.
- Differential test: `tests/client/settings-preferences-probe.test.mjs`.
- Report:
  `reports/client/settings-preferences-candidate-sdk-2026-12-29/report.json`.
- Report SHA-256:
  `2b3ccdfed4b640ddcdf8bc88cd1a8afe790e61451fd83a454434c92f76c9af2f`.

Original reaction and cache evidence is retained separately in
`settings-storage-evidence.md`. The differential probe uses its unchanged-body
original fixture. Candidate source contains no original addresses, offsets,
instruction interpretation, or browser memory bridge.

## Recovered Owners

`SettingsPreferenceStore` receives typed storage keys and host callbacks.
Capability availability is cached once. A host read of an absent or empty
localStorage value is not negatively cached. The typed host maps falsey storage
values to `nullopt`; a present empty string after C-string truncation remains
distinct and is positive-cached. Positive reads and writes are cached; writing
an identical cached value skips the host call. Writes update cache before the
host write, and removal invalidates cache before the host removal. Host
exceptions are not caught, retried, or rolled back.

`SettingsPreferencesOwner` owns local Quality/scale, the dirty latch, and named
Realm destination state:

- Realm compares the selected index with its previous selection first,
  records a changed index before storage, and stores Automatic as an empty
  string. Only a changed destination clears the forced-server override,
  requests reconnect, and calls connection preparation.
- Quality compares the low eight bits of selection, updates immediately, and
  schedules one zero-delay save while dirty. Further changes share the pending
  callback. Delivery clears dirty before encoding and storage.
- Language reads the cached saved preference, writes only changed nonempty
  values, and removes Automatic only when a value is present. It does not own
  active localization, reload a page, or request reconnect.

Required storage, scheduling, and Realm-preparation callbacks are host
contracts, not fallback implementations. The scheduler must deliver
`save_local_record()` in a later event turn and must not call a destroyed
owner. Realm preparation must only prepare the next connection owner.

## Explicit Codec Boundary

The complete `florrio_settings` record also includes local favorites whose
codec is not restored by this change. `SettingsLocalRecordCodec` is an
explicit dependency that owns that complete record. It must not implement a
quality-only serializer or discard favorites. Missing decode/encode callbacks
return `codec_unavailable`; no placeholder record is written.

`load_local_record()` restores the known scalar defaults before storage
access. A supplied decoder owns the remaining complete-record interpretation.
`restore_state()` installs a declared state without scheduling, storage,
normalization, or other side effects. It is used only at the differential
reaction boundary here, not as evidence of recovered startup localization.

The differential driver supplies five exact original records for the stated
default-favorites/scale-1 fixture. They are declared test dependencies, not an
implementation of the production codec. The test driver uses the repository's
structured `florr::core::parse_json` parser and `quote_json`; that server-side
test dependency is not added to the browser target.

## Differential And Failure Results

Seventeen scenarios compare 71 original and candidate steps with zero
differences in storage/timer events, exception identity, selected indices,
scalar state, Realm state and offline pending destination:

- Realm repeated selection, changed destination, matching current destination,
  forced override clearing, Automatic and positive-cache behavior.
- Quality low-byte comparison, multiple changes before delivery, latest-value
  save, repeated identical encoded records, and byte values 158/255.
- Every Language option, positive cache, absent/empty values, deletion and
  repeated Automatic.
- Storage unavailable, set failure, delete failure and a post-startup read
  failure.

Injected storage failures preserve partial state: Realm's previous index has
changed before a failed write but its destination has not; Quality dirty is
already false before a failed save; Language cache changes precede the
failing host write/removal. Failure continuations here are bounded
observations, not acceptance of a natural frame after an exception.

The later browser-boundary pass adds two C-string storage cases and preserves
the typed distinction between absent and present-empty reads. Its separate
19-scenario, 80-reaction report has zero mismatches:
`reports/client/settings-preferences-browser-boundary-2026-12-29/report.json`,
SHA-256
`0e3dbe2c5ca507e4f90415ffa42b5a9b28dd171a731fe63efd8cc69ac7602efd`.
The 17-scenario report above remains the original bounded run.
See `settings-browser-preferences-evidence.md` for the actual SDK val tests.

Native core tests additionally cover codec dependency status, supplied decoder
values without extra scalar normalization, callback order, codec exceptions
and scheduling exceptions. ASAN/UBSAN passes. The pinned Emscripten
6.0.10_1 SDK compiles and runs the nonthrowing core paths with
`-fno-exceptions -fno-rtti -ffp-contract=off -fno-fast-math`,
1 MiB stack and stack-overflow checks. Native-only exception fixtures are
disabled for that no-exceptions SDK run; actual original import failures are
covered by the native/original differential probe.

## Reproduction

```sh
node --test tests/client/settings-preferences-probe.test.mjs \
  tests/client/settings-storage-probe.test.mjs \
  tests/client/settings-dropdown-probe.test.mjs
c++ -std=c++20 -O1 -g -fsanitize=address,undefined \
  -fno-omit-frame-pointer -Wall -Wextra -Werror \
  -fno-fast-math -ffp-contract=off -Iclient \
  tests/client/settings-preferences-core.test.cpp \
  client/ui/settings_preferences.cpp -o /tmp/settings-preferences-core
/tmp/settings-preferences-core
node tools/client/recovery/settings-preferences-probe.mjs \
  --out /tmp/new-settings-preferences-report.json
```

These checks passed on December 29, 2026. No natural browser input/storage
scheduling, screenshot, live socket/Hello, account operation, Ready action, or
gameplay entry is exercised. Browser/runtime/CMake integration remains outside
this independent component change.
