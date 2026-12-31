# Stored Account Startup Boundary

This recovery covers ordinary stored-account initialization, Base64 decoding,
bounded record parsing, typed ownership and caller sequencing. Whole-record
verification remains a required external capability with no production
implementation or permissive fallback. It is not a complete account login,
profile-ready, browser authorization or server-acceptance claim.

## Identity And Scope

Original build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.

| Artifact | SHA-256 |
| --- | --- |
| `reference/52618cae/client.wasm` | `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42` |
| `reference/52618cae/client.js` | `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef` |
| `/private/tmp/florr-client-52618cae.dcmp` | `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e` |
| `/private/tmp/florr-client-52618cae.wat` | `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5` |

REA MCP was unavailable. Evidence is local WABT output, the original index and
bounded execution of unchanged original functions, not REA Evidence records.
The decompiler was read first and WAT checked for exact sequencing/constants.
Line numbers below are absolute and one-based; function IDs, instruction
addresses and original memory locations remain analysis-only.

No current-server implementation, real credential, live provider, Ready action,
gameplay, cryptographic algorithm or protection internals were used. `f2495`
was not inspected, exported, executed, reconstructed, assessed or substituted.
All verification semantics remain behind the whole required trusted callback.

Related evidence:

- [Original account startup](account-page-original-evidence.md)
- [Command 28 and typed account owner](authorization-next-boundary-20261230.md)
- [Shared local storage](local-storage-evidence.md)
- [Previously verified Base64 reuse](settings-local-record-evidence.md)
- [Command 92 and identity operation](identity-operation-evidence.md)

## Original Startup Sequence

`f786` / `f_gda`, decompile 159185-159612 and WAT absolute 219424 onward,
performs the ordinary startup sequence:

1. Clear shared account presence.
2. Remove legacy `oauth2_token_DO_NOT_SHARE`.
3. Read optional `oauth2_data_DO_NOT_SHARE` through the shared storage owner.
4. Return absent when the read is absent.
5. For present storage, decode through ordinary Base64 `f1083`.
6. Parse and construct an owned account, then install it as present.
7. Invoke the opaque whole-record verification boundary.
8. A negative verification result clears the installed account without
   deleting the stored value.
9. Following a positive verification result, an exact seven-byte `passkey`
   provider clears the installed account and removes stored OAuth data.
   Other providers remain installed.

Steps 1-5 are decompile 159198-159209 and WAT absolute 219431-219474.
The installed-account and ordinary post-verification cleanup control flow is
decompile 159500-159601 and WAT absolute 220735-220799. This record retains
only the caller's existing true/false admission boundary, not its algorithm.

The lazy memo belongs to callers, not `f786`. `f665` checks it, calls `f786`,
then sets it only after return: indexed instructions 0-8 /
`0x068b23`-`0x068b38`. Direct callers are `f665`, `f839`, `f2347`, `f2349`,
`f2418`, `f3969` (three sites), and `f7662`. A declared storage exception
therefore leaves the memo unset, allowing a later call to retry.

The ordinary absent-loader path neither verifies a record nor creates a
resource. A successful absence is memoized; it is not a storage read on every
page or frame.

## Decoded Record

`parse_stored_account_record` reuses the existing bounded `PacketReader`:

| Order | Typed Field |
| --- | --- |
| 1 | Provider string |
| 2 | Opaque credential string |
| 3 | Distinct additional credential string |
| 4 | Auxiliary string |
| 5 | Retained little-endian double |
| 6 | Resource-source string |
| 7 | Opaque trailing little-endian `u32` |

The parser owns strings and returns `consumed` plus a separate `complete`
diagnostic. It does not perform verification and does not reject records
merely because the reader's failure flag is set.

Unterminated strings retain the available suffix. Missing strings are empty.
Insufficient double or `u32` bytes return zero without consuming those bytes;
the subsequent resource-source string may consume the incomplete double's
suffix. Trailing decoded bytes after the final field are not required to be
exhausted.

The double preserves normal finite positive and negative values. Zero,
subnormal, infinity and NaN normalize to positive zero. WAT absolute
220215-220249 confirms the exact `0x1p-1022` cutoff; the decompiler renders
that constant inaccurately as `0.0`. The existing shared normalization helper
uses `std::isnormal`, without inventing a bit-level floating-point runtime.

Field domains beyond provider remain unknown. In particular, the retained
scalar is not established as an expiry, the auxiliary string is not established
as an account ID, and the resource source is not established as an image URL.
The parsed trailing `u32` is opaque diagnostic data; the loader does not derive
or compare a substitute value.

## Ordinary Decoder Reuse

`core/base64_record.hpp` is reused unchanged. It was already recovered and
validated for the shared settings decoder:

- `f1083` / `f_roa`, decompile 191394-191565.
- Accept letters, digits, `+`, `/` and URL-safe `-`, `_`.
- Stop at the first padding, whitespace, NUL or other invalid byte.
- Two or three trailing sextets emit one or two bytes; one emits none.

The indexed lexical slice `f1083` instructions 15-76 /
`0x0c23c0`-`0x0c2432` confirms the alphabet and readable-prefix stop conditions.
This is ordinary encoding, not a protection or admission algorithm.

No duplicate standard-library, Base64, storage cache or browser model is added.

## Typed Integration

New production modules:

- `client/core/stored_account_startup.hpp`
- `client/core/stored_account_startup.cpp`

`StoredAccountStartup` requires `StoredAccountVerification` at construction.
Its `verify` callback receives the installed typed account and a borrowed view
of the complete decoded bytes. It must implement the whole trusted admission
boundary. There is no default implementation.

`initialize(owner, storage)` clears the logical owner, removes the legacy key,
reads/decodes/parses, installs the account, calls the required verifier and
performs only the already-established caller cleanup. The `StoredAccountOwner`
initializer callback can delegate to it. `StoredAccountOwner` still sets the
lazy memo only after that callback returns.

The record and decoded bytes are local owned values. The verification callback
must not retain the decoded span without copying. The account owner retains its
fields and optional RAII resource; the verifier borrows them. No account-ready
or profile-ready flag is inferred from the initializer's return.

The existing `StoredAccountResource` factory remains required. Constructing a
record with a nonempty resource source creates its resource before verification;
clearing the owner releases it. The source's domain and original platform
resource failures remain unresolved. Candidate RAII destructor behavior is not
a claim about allocator exhaustion or the original's exceptional unwinding
after a present-account verification failure.

This module is not connected to the browser and cannot supply that connection
by inventing a verifier. Non-passkey command-28 persistence remains another
required external encoding capability. Neither capability may be filled with
the predetermined unit-test implementations.

## Focused Validation

The coherent validation batch produced:

| Report | Runtime | Cases | Differences |
| --- | --- | ---: | ---: |
| `reports/client/stored-account-startup-differential-native-20261230-v1.json` | Native | 341 | 0 |
| `reports/client/stored-account-startup-differential-sanitized-20261230-v1.json` | Native ASan/UBSan | 341 | 0 |
| `reports/client/stored-account-startup-differential-sdk-20261230-v1.json` | Pinned SDK/Node | 341 | 0 |

Each report binds source hashes, original artifact hashes, exports-only
transformation and unchanged code/data sections. The SDK report verifies the
existing lock's compiler/executable hashes.

The 341 original/candidate cases consist of:

- 333 isolated decoder inputs: short trailing sextets, standard and URL-safe
  alphabets, padding, all 256 inserted byte values, invalid-prefix stops and
  longer deterministic synthetic records.
- 8 absent-startup configurations, each called three times: storage available
  or unavailable, with no fault or a declared one-shot availability, legacy
  removal or read failure. They compare host-effect order, account presence and
  memo state across retry and successful memoization.

The original observer exports only `f1083` and `f665`. Present account data is
never returned to the original startup, so its opaque verifier never executes.
These reports do not establish present-record verification equivalence.

`stored-account-startup-core.test.cpp` separately passed native, ASan/UBSan,
exception-disabled native and exception-enabled SDK builds. It checks:

- Owned parsed strings, every strict truncation of a complete record, unread
  extra bytes and an incomplete double reused by the resource-source parser.
- Absent startup once per lifetime.
- Explicit predetermined true/false verifier outcomes for ordinary cleanup,
  including exact `passkey` removal versus other-provider retention.
- Declared storage/verifier failure ordering and lazy-memo retry.
- Resource creation before verification and one RAII destruction after
  rejection or final owner destruction.

Predetermined verdicts exist only to test caller correctness. They are not a
verification algorithm, protection-equivalence test or production bypass.
The verifier default in differential fixtures traps if unexpectedly reached.
SDK differential tests enable exceptions only to inspect declared failure
continuations; production build flags are not changed.

```sh
node --test tests/client/stored-account-startup-probe.test.mjs tests/client/stored-account-ingress-probe.test.mjs
node tools/client/recovery/stored-account-startup-probe.mjs /private/tmp/account-startup-native.json
node tools/client/recovery/stored-account-startup-probe.mjs /private/tmp/account-startup-sanitized.json --sanitized
node tools/client/recovery/stored-account-startup-probe.mjs /private/tmp/account-startup-sdk.json --emscripten
```

Report outputs require new paths. Source/test integration into shared CMake,
the browser owner and the semantic-test manifest is left to the coordinating
work; this recovery changed none of those shared files.

Remaining blockers are the genuinely supplied trusted verifier, non-passkey
persistence capability, concrete resource semantics, complete browser/session
integration and real account/profile acceptance. No complete homepage or game
entry claim follows from this bounded recovery.
