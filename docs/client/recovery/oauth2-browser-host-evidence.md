# OAuth2 Typed Browser Host

This slice connects the recovered native OAuth2 callback and provider models
to typed browser effects in a pinned-SDK fixture. It is now also enabled in
`HomeApplication` for callback consumption and shared title/Account provider
navigation. Natural navigation is intercepted locally without provider access;
it does not establish complete original startup or authorization. Current
integration evidence is in `oauth2-state-evidence.md` and `RECOVERY.md`.

## Original Evidence

Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.

| Artifact | SHA-256 |
| --- | --- |
| `reference/52618cae/client.wasm` | `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42` |
| `reference/52618cae/client.js` | `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef` |

These are local WABT/index observations and unchanged-original function
executions, not REA Evidence records. REA tools remain unavailable in the
current session. No host registration or toolchain lock was changed.

The decompilation was used first to locate `f1254` / `f_gva`, beginning at
line 213981 in `/private/tmp/florr-client-52618cae.dcmp`. The original
instruction indices from `agent/client-analysis/index.py` confirm:

- Instructions 18-66 construct an owned, terminated copy of the native input.
- Instructions 67-83 invoke selector `4614152`, whose exact JS expression is
  `Aa(encodeURIComponent(y(a)))`.
- Instructions 93-101 require a non-null returned allocation and take its
  C-string length.
- Instructions 102-150 copy the result into the native owned string and free
  the temporary browser allocation.

The other exact selectors remain `4625461`/`4625543` for query values,
`4625624` for configured-query containment, `4625892` for cleanup/history and
`4615462` for navigation. The probe now executes their actual string helpers
`R`, `Aa`, `La`, `Ka`, `y` and `Ca`; they are no longer identity substitutes.

The original C-string decoder uses its manual SDK path through 16 bytes and
`TextDecoder` above that boundary. The pinned SDK's standard implementation
with `TEXTDECODER=1` has the same observed contract for the compared inputs.
The browser CMake target now states that setting explicitly. No handwritten
UTF-8 decoder, URI codec, heap layout or runtime patch was introduced.

## Native Ownership

`client/browser/oauth2_host.*` owns only the five typed browser callbacks.
Its callback view borrows the existing `core::LocalStorage` and reads
`cp6_oauth2_state` through that same capability/cache owner. Native provider
caches and the copied pending bundle stay in `OAuth2StartupCallbacks`.
Native strings are copied at the C-string boundary before being passed to
Embind; browser query results preserve absent versus present-empty values.

The existing Settings browser storage methods were moved unchanged into
`client/browser/local_storage_host.*`. `SettingsPreferencesHost` retains
its typed compatibility view and save scheduling, delegating storage effects
to the general host. This is one browser effect owner plus one native cache,
not an additional JS storage/account cache. Existing application disposal
ordering is unchanged.

The OAuth host validates the complete callback set before installation,
rejects replacement until cleared and releases callback handles on clear.
Query, containment and encoding exceptions propagate. Cleanup/navigation
retain the caught/logged boundaries of their original JS selectors.
There is no additional exception handler that would convert failed validation
or a browser exception into successful authorization.

## Verification

`tools/client/recovery/oauth2-host-probe.mjs` only appends an export for
original function 1254. Every original code/data section is verified unchanged.
Each operation uses a fresh original instance, exact selector bodies and
exact string helpers with a synthetic browser environment.

The diagnostic and release pinned-SDK comparisons each pass **59 cases**,
with zero mismatches in returned bytes/presence, effect order, exceptions
and synthetic location:

- `reports/client/oauth2-host-differential-sdk-diagnostic-v2-20261230.json`
- `reports/client/oauth2-host-differential-sdk-release-v2-20261230.json`

The retained v1 reports precede the generic storage-host extraction.
The v2 reports record the final source hashes for this slice.

Compared inputs include empty values, NUL prefixes, Unicode and supplementary
characters, short/long BOM behavior, the 16/17-byte decoder boundary,
complete malformed UTF-8 sequences, URIError, duplicate query values,
present-empty query values, invalid URLs, query containment and caught
history/navigation failures.

`tests/client/oauth2-host-val.test.mjs` checks the actual Emscripten/Embind
boundary and native owner composition, including shared capability/storage
cache, Discord-first consumption, Apple's primary validation and alternate
submission redirect, pending replacement after cleanup, retained owned
copies, cached validation failure, unavailable storage and exception retries.
Its ten tests are in the independent core Node group. The unchanged-original
bridge comparison is in the original-probe group.

Complete suite totals, candidate builds and browser regression reports are
tracked only in `RECOVERY.md`.

## Remaining Boundary

Incomplete terminal UTF-8, disabled `TextDecoder` environments and allocation
failure are not accepted by these comparisons. Complete ordinary startup,
provider state generation, the separate authorization-builder string member,
stored-account lifecycle, command 92, native owner integration, Account UI
and real authorization remain open.

In particular, the string cleared by original `f1082` instructions 605-628
is a different member from `f2250`'s optional callback code and initialized
flag. `f1082` clears that string only when its third argument is false, then
logs the ordinary URL via `f913`; Apple's wrapper appends its form-post suffix
after that call returns. The string's domain role and complete ownership
have not been established. It must not be implemented by resetting the
callback cache, nor described as evidence that those caches are cleared
when an authorization URL is built.
