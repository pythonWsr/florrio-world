# Shared Native Local Storage

This slice recovers ordinary storage ownership used by Settings and OAuth2.
It does not recover stored-account validation, state generation, a protection
routine, complete authorization, or the Account page.

## Source Identity

Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.

| Artifact | SHA-256 |
| --- | --- |
| `reference/52618cae/client.wasm` | `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42` |
| `reference/52618cae/client.js` | `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef` |
| `/private/tmp/florr-client-52618cae.dcmp` | `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e` |

The generated decompilation was read first. WAT instruction indices below
come from `agent/client-analysis/index.py`, against the pinned original
Wasm. Indices start at zero. These are local static observations and
unchanged-original function executions, not REA Evidence records. REA tools
were not connected in this session; its installed CLI reported stale Codex
registration. No registration or toolchain was modified.

## Recovered Behavior

| Operation | Original anchors |
| --- | --- |
| Read | `f610` / `f_mw`, decompilation 135993 onward. Instructions 37-81 look up and copy an existing cached value before any capability check. Instructions 83-123 check the shared cached capability and perform the browser read. Only a non-null returned value reaches native string construction and cache insertion, instructions 124-285. |
| Write | `f706` / `f_eaa`, decompilation 148908 onward. Instructions 31-74 suppress a write whose C-string length/content equals the cached value. Instructions 76-88 insert/assign the cache, before capability initialization at 89-117 and the browser write at 120-130. |
| Remove | `f732` / `f_eba`, decompilation 150890 onward. Instructions 28-153 find and erase the cached entry, before capability initialization at 154-182 and the browser deletion at 183-194. A missing cache entry does not suppress the browser deletion. |

The three operations share the same original native cache and capability
predicate. This is not one cache per setting, OAuth provider, physical
socket, or JS adapter.

The exact browser selectors are:

- `4632807`: catch access failure to `window.localStorage` and return
  unavailable. The native side memoizes a normally returned result.
- `4625006`: `window.localStorage[key] || null`. Thus an empty browser value
  is absent, and an absent read is retried next time.
- `4624894`: assign `window.localStorage[key] = value`.
- `4624956`: delete `window.localStorage[key]`.

Native key/value arguments use C-string prefixes. A nonempty browser string
beginning with NUL is different from an empty browser string: the former
returns a non-null allocation and becomes a present, empty cached native
value. Writes can also cache an empty value. Positive reads return owned
copies, not references into the cache.

An exception from the browser read/write/remove is not caught by these
native functions. In particular, a failed write leaves the new cache entry
in place and suppresses a later identical write. A failed removal leaves the
cache entry erased; a following read can reload the unchanged browser value.
An injected exception before the capability query returns leaves its memo
uninitialized, but does not undo a preceding write's cache mutation.

## High-Level Implementation

`client/core/local_storage.*` uses named fields, an optional capability
result, owned strings and libc++ `std::unordered_map`. Heterogeneous lookup
avoids allocating a key string on cache hits. No original bucket layout,
hash-table algorithm, heap address, string representation or JS state cache
is copied.

`SettingsPreferenceStore` is now a named-key view over this owner. Existing
enum-based test/caller hosts can still construct a private owner through
a typed adapter. The actual browser application constructs one shared
`LocalStorage` from `SettingsPreferencesHost::local_storage_host()` and lends
it to `SettingsBrowserPreferences`. Disposal destroys the preference view
before the storage owner, then releases the browser callbacks. Generic
browser storage effects now live in `browser/local_storage_host.*`; the
Settings host delegates to that typed boundary without changing cache
ownership or effect ordering. The isolated OAuth host also borrows this
native storage owner; see
[oauth2-browser-host-evidence.md](oauth2-browser-host-evidence.md).

The browser effects and their existing catch/propagation boundaries are
unchanged. The application's generated `client.mjs` remains the sole script
loaded by the page; there is no new script, heap interface, account phase
machine or runtime patch.

OAuth callback/provider/request modules remain unwired. Their eventual
startup owner can borrow this same storage instance; the Settings wiring
does not itself establish that complete startup ownership.

## Verification

`tools/client/recovery/local-storage-probe.mjs` only appends exports for
the unchanged original read/write/remove functions. Original code and data
sections are hash-verified unchanged. It uses synthetic storage values and
declared host effects, never real credentials or the account decoder.

Native and pinned Emscripten comparisons each pass **36 scenarios and 1,248
operations**, with zero mismatches in returned optionals, effect order and
exception outcomes:

- `reports/client/local-storage-differential-native-v1-20261230.json`
- `reports/client/local-storage-differential-sdk-v1-20261230.json`

The sequences cover absence, empty/present-empty values, external storage
changes, identical writes, deletion of absent entries, shared capability
memoization, capability/read/write/remove faults, C-string aliases,
Unicode, long owned strings, Settings/OAuth-named synthetic keys, and 24
deterministic mixed-operation sequences.

`tests/client/local-storage-core.test.cpp` checks copy independence,
mutation-before-effect, retry and failure ordering, unavailable storage,
C-string normalization and 2,048 owned entries. Its exception-enabled native
ASan/UBSan run passes. The production-style SDK core test compiles with
exceptions disabled; the separate differential driver enables exceptions
only to compare declared synthetic failure continuations.

The typed `emscripten::val` test now uses the same shared-owner constructor
as the browser application. It verifies cross-consumer cache visibility,
one shared capability query, NUL-prefix writes/removals, Settings reactions,
full-record persistence, browser import exceptions and callback disposal.

Complete browser reports and suite totals are tracked in `RECOVERY.md`.
These bounded checks do not establish malformed UTF-8 equivalence, allocation
failure equivalence, natural OAuth startup, complete homepage drawing or
real authorization.
