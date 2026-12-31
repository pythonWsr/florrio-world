# Stored Account Ingress And Next Boundary

This record extends the original startup and identity-operation evidence with
the ordinary command-28 account replacement path and command-92 field ownership.
It is not a complete authorization implementation, accepted account session,
live provider test, or homepage-completeness claim. Current server source was
not used as authority.

## Identity And Method

Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.

| Artifact | SHA-256 |
| --- | --- |
| `reference/52618cae/client.wasm` | `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42` |
| `reference/52618cae/client.js` | `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef` |
| `/private/tmp/florr-client-52618cae.dcmp` | `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e` |
| `/private/tmp/florr-client-52618cae.wat` | `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5` |

The decompiler output was used to navigate high-level sequencing and WAT to
confirm instructions. All line numbers in this record are absolute and
one-based. Function numbers and original memory locations are analysis anchors
only, never a proposed candidate representation.

REA MCP was unavailable. These are local WABT/static observations and bounded
execution of the supplied original Wasm, not REA Evidence records. No live
provider, real credential, current server, Ready action, or gameplay was used.
`f2495` remains intentionally opaque; no algorithm or protection internals were
analyzed or replaced.

Related records:

- [Original startup and stored loader](account-page-original-evidence.md)
- [Identity operation and reliable ownership](identity-operation-evidence.md)
- [Local storage capability and cache](local-storage-evidence.md)
- [OAuth pending state](oauth2-state-evidence.md)
- [Passkey ownership boundary](passkey-browser-boundary-evidence.md)
- [Ordinary stored startup sequence](stored-account-startup-evidence.md)

## Account Value And Ownership

`f2496` / `f_arc`, decompile 446140-446239, constructs the owned account value.
WAT starts at absolute line 1223190. Its semantic arguments are:

| Argument | Bounded meaning |
| --- | --- |
| First string | Provider; exact `passkey` comparisons establish this name. |
| Second string | Distinct opaque transport field. Its individual domain meaning is not established. |
| Third string | Another distinct opaque transport field; do not merge it with the second. |
| Double | Retained opaque scalar; not established as a timestamp or expiry. |
| Fourth string | Auxiliary text whose domain meaning remains unknown. |
| Fifth C string | Resource source, copied into the value and optionally used to construct an owned resource through `f2493`. |

The constructor copies the strings. A nonempty fifth source constructs an
optional resource; an empty source leaves that optional absent. `f2493` has
ordinary destructor and callback-registration ownership, but this observation
does not establish the resource's domain purpose.

The three field orders are deliberately different:

| Boundary | Order |
| --- | --- |
| Constructor | first, second, third, scalar, fourth, fifth |
| Stored decoded record | first, second, third, fourth, scalar, fifth, opaque `u32` |
| Command 28 body | first, second, third, scalar, fourth, fifth |
| Command 92 body | first, second, third, scalar |

Use named fields and explicit serializers for these orders. Copying an assumed
native layout or sharing one untyped positional record between all boundaries
would erase an observed distinction.

## Command 28 Parse

`f2418` / `f_aoc` is the ordinary server command dispatcher, starting at
decompile 411052 and WAT absolute 1101582. Opcode selection uses `opcode - 1`;
command 28 selects decompile label `B_gb` at 413093. The indexed branch body
starts at instruction 6771 / `0x26b88d`.

The branch first consumes all six logical fields into owned temporary strings
and a scalar. Only afterward does it inspect the dispatcher's third argument,
the skip-effects flag. The effect gate is decompile 413498 and WAT absolute
1109698-1109702, indexed instructions 8115-8117 / `0x26c35e`-`0x26c361`.

The parser's observable bounded behavior:

1. Strings align away any partial bit cursor, stop at NUL or input end, and
   retain all remaining bytes when no NUL exists.
2. A complete double advances eight bytes and is normalized.
3. An incomplete double becomes positive zero and does not consume its
   remaining bytes. The fourth-string read can consume those same bytes.
4. Missing later strings become empty.
5. No general parse-failure or decoded-exhaustion gate rejects this branch.
6. A true skip-effects flag still consumes the fields, then releases their
   temporaries without initializing or mutating account state.

Double normalization is the same as the stored loader: finite normal positive
and negative values are preserved; subnormal values, either signed zero,
infinities, and NaN become positive zero. The cutoff is WAT's `0x1p-1022`
(`DBL_MIN`), not the decompiler's displayed `0.0`.

This is not a recommendation to discard diagnostics. A typed parser can report
incompleteness independently, but a blanket `reader.failed()` rejection would
not reproduce this command's observed behavior. This does not justify changing
the shared packet reader's behavior for unrelated commands.

## Command 28 Effects

When skip-effects is false, the order is:

1. Ensure the shared stored-account owner is initialized. The call to `f786`
   precedes setting the lazy-initialized memo, so a thrown initializer effect
   leaves that memo unset. Anchors: decompile 413502-413507, WAT absolute
   1109707-1109716.
2. Copy the fourth and fifth values through their C-string prefixes.
3. Replace or construct the in-memory account. If an account already exists,
   compare its old fifth source with the new source. A changed source destroys
   the old optional resource and constructs a new resource only when the new
   source is nonempty, before assigning the strings/scalar. An absent account
   calls `f2496` and marks presence. The constructor call is indexed instruction
   8844 / `0x26c990`, WAT absolute 1110428.
4. If the incoming provider is exactly the seven-byte `passkey`, remove
   `oauth2_data_DO_NOT_SHARE`, retaining the newly installed in-memory account.
   Anchors: decompile 413695-413701, WAT absolute 1110433-1110463; removal call
   instruction 8876 / `0x26c9d5`.
5. Otherwise, serialize the stored-record field order, append the opaque
   `f2495` result, encode through `f992` with its final argument `1`, and write
   through `f706`. Anchors: decompile 413703-414060; opaque call instruction
   9858 / `0x26d136`; storage write instruction 9932 / `0x26d1c9`, WAT absolute
   1111507-1111520. The internals of the opaque producer remain unexamined.
6. Only after storage removal/write returns, release local copies, change
   Passkey mode `1` to idle, and destroy/clear the pending OAuth four-string
   bundle. Other mode values are retained. Anchors: decompile 414064-414075,
   WAT absolute 1111547-1111600.

The branch does not directly refresh through `f839`, rearm the identity latch,
mark profile ready, or mutate physical connection status.

This ordering is not transactional. In-memory replacement occurs before
storage. A storage host exception propagates and prevents the final
mode/pending cleanup; it does not roll back the account replacement.
[local-storage-evidence.md](local-storage-evidence.md) separately establishes
that the storage cache is mutated before the browser set/remove effect.
Allocation and resource-construction failure behavior has not been
dynamically established by this pass.

The `passkey` distinction from startup is important: command 28 retains the
new in-memory account while removing persisted OAuth data. In contrast, the
stored loader rejects a matching persisted `passkey` account and removes it.
Do not factor these two policies into one destructive "passkey reset" action.

### Duplicate Effects

The dispatcher is called by `f5145` and `f1568`. In `f5145`, decompile 646262
passes a reliable-sequence-derived skip flag into the dispatcher. Instructions
1389-1402 / `0x451437`-`0x451450` retain the received watermark for a new larger
sequence and pass false for that new command; previously handled cases pass
the skip flag. This record does not recover any unrelated transport protection.

The useful semantic boundary is therefore "parse even when effects are
suppressed", not "drop duplicate command bytes before parsing".

## Command 92 Projection

`f2347` / `f_hlc`, decompile 396264-396550, borrows the shared stored account
only after its existing submission latch and eligibility sequence. The
surrounding mode priority and optional command-24 follow-up remain as recorded
in [identity-operation-evidence.md](identity-operation-evidence.md).

For its stored-account branch:

- It copies first, second, and third strings plus the scalar into a temporary
  projection. Decompile 396368 loads the retained scalar.
- It writes opcode `92`, then those three strings in order through `f544`,
  then the raw retained double. Decompile 396378-396408; WAT absolute
  1050760-1050898.
- Indexed opcode write: instruction 346 / `0x24d650`. String calls: instruction
  374 / `0x24d688`, 395 / `0x24d6b2`, and 416 / `0x24d6da`. Raw `f64.store`:
  instruction 485 / `0x24d767`.
- Sequence allocation follows at instructions 489-495. The reliable queue owns
  the constructed message bytes, not borrowed strings from the shared owner.

There is no normalization at the writer. Normalization belongs to the stored
loader and command-28 ingress; a standalone command-92 writer must preserve
the raw double supplied by its typed caller. Neither the fourth nor fifth
string is part of command 92.

## Bounded Original Execution

Temporary diagnostic command:

```sh
node /private/tmp/auth-boundary-probe.mjs /private/tmp/authorization-command28-original-20261230.json
```

The final script SHA-256 was
`aeca5d26a1271ce4f1fa9d7cec9eff319a4927db372104fd716011d155abe86b`.
The saved JSON report is
`/private/tmp/authorization-command28-original-20261230.json`, SHA-256
`045a264560c33024eca8dddac8a1113e66ea7208677e5af38d31471cc556bd2e`.
These `/private/tmp` files are local diagnostic artifacts, not durable
repository test inputs.
It used the existing exports-only transformer to expose original functions
2418, 2496, 2347, and 2249. Instrumented Wasm SHA-256:
`25111d941d74a4b3c1978488c81999704a67b21ef4f659cdba570aa16d5df8d7`.
Type/import/function/table/memory/global/element/code/data sections were
unchanged; `codeAndDataUnchanged` was true.

The fixture used synthetic strings, an empty resource source, synthetic native
owners, and a fake storage host. The original startup entry was not executed.
The fixture's address-based observations are analysis-only and are not a
candidate API or implementation.

All 22 cases passed:

| Cases | Observation |
| --- | --- |
| Complete `passkey`, absent and existing account | New fields present; stored OAuth data removed; mode 1 becomes idle; pending OAuth cleared. |
| Same cases with removal throwing | New account remains installed; exception propagates; mode 1 and pending OAuth remain set. |
| Mode 2 | Retained as mode 2 while pending OAuth clears. |
| Lazy owner unset, complete `passkey` | Host order: legacy key removal, OAuth-data read, OAuth-data removal; lazy memo becomes initialized. |
| Lazy owner unset, skip-effects | Reader consumed; no host effect; lazy memo and state unchanged. |
| Complete `passkey` and other synthetic provider, skip-effects, absent/existing account | Reader consumed; no host effects or account/mode/pending mutation. |
| Truncated skip-effects at total lengths 1 and 6 | Cursor reaches supplied end; no effects or mutation. |
| Truncation just after `passkey` at total length 9 | Present account with empty later fields and zero scalar; removal and final cleanup still occur. |
| Unterminated second field at total length 15 | Remaining `fixtur` bytes retained as second field; later fields empty; removal and cleanup occur. |
| Three scalar bytes remaining at total length 41 | Scalar becomes zero without consuming them; auxiliary string becomes bytes `01 02 03`; removal and cleanup occur. |
| Subnormal, infinity, negative zero, NaN | Scalar becomes positive zero. |
| Negative normal and minimum positive normal | Original scalar bits retained. |

The temporary probe is not a durable repository test, browser differential,
network acceptance check, or source of production memory operations.
Non-passkey persistence execution was not completed: its opaque dependency
requires an unprovided host capability. That fixture limitation is not an
original failure case and was not resolved by inventing a substitute value.

## Typed Recovery Boundary

The bounded high-level recovery is now present in:

- `client/core/stored_account.hpp` and `.cpp`
- `client/net/stored_account_ingress.hpp` and `.cpp`
- `tests/client/stored-account-core.test.cpp`
- `tests/client/stored-account-ingress-probe-driver.cpp`
- `tests/client/stored-account-ingress-probe.test.mjs`
- `tools/client/recovery/stored-account-ingress-probe.mjs`

It has no original addresses, offsets, manual object layout, browser state
model, alternate transport, or current-server dependency. No shared CMake,
browser owner, `HomeTransport`, or test manifest was edited by this boundary.

1. `StoredAccount` owns distinct provider, two opaque transport
   strings, scalar, auxiliary text, resource source, and an optional RAII
   resource. The resource base supplies only typed destruction ownership; its
   concrete domain factory remains external and unresolved.
2. `StoredAccountOwner` borrows one recovered `LocalStorage`. Its required
   initializer receives that storage plus the owner. It may use
   `install_initialized` to preserve ordinary partial mutation when a later
   effect throws; that method does not mark initialization complete. The
   owner's memo is set only after the initializer returns.
3. `parse_stored_account_ingress` reads the body after opcode 28 and owns all
   fields. Its `complete` diagnostic reflects the reader's cumulative failure
   flag; it is not an admission gate. The caller must parse first even when
   effects are suppressed.
4. `apply_ingress` returns immediately when `skip_effects` is true. Otherwise
   it initializes, replaces, removes/persists, and finally invokes
   `clear_sign_in_selection` then `clear_pending_login`. The caller retains
   the real Passkey and pending-login owners, avoiding duplicated state.
5. A caller can borrow the installed account's provider, credential,
   additional credential and raw retained value for the independently restored
   command-92 writer. This ingress module introduces no queue.
6. Initialization, persisted-record encoding, and nonempty-resource creation
   are required capabilities, validated at owner construction. None has a
   permissive default. Non-passkey ingress invokes the external encoder before
   `LocalStorage::write`; without a genuinely recovered capability this branch
   must remain unintegrated, not marked accepted. The fixture encoder throws
   when unexpectedly reached and is test-only.

All ordinary cleanup callbacks are required and nonthrowing. Their caller
contract is to clear only mode 1 and release the existing pending OAuth bundle.
`apply_ingress` neither swallows storage/initializer exceptions nor rearms an
identity operation. The owner does not infer profile readiness.

### Durable Validation

The repository probe supersedes the temporary diagnostic for repeatable
candidate comparison. The following reports each contain 22 original/candidate
cases and zero mismatches:

| Report | Runtime |
| --- | --- |
| `reports/client/stored-account-ingress-differential-native-20261230-v1.json` | Native C++ |
| `reports/client/stored-account-ingress-differential-sanitized-20261230-v1.json` | Native address/undefined sanitizer |
| `reports/client/stored-account-ingress-differential-sdk-20261230-v1.json` | Pinned Emscripten/Node |

The SDK report verifies the toolchain lock and executable hashes through the
existing `verifyProbeSdk` helper. Each report binds candidate source hashes and
the unchanged original code/data sections. All cases use synthetic values and
empty resource sources and avoid the opaque persistence producer.

```sh
node --test tests/client/stored-account-ingress-probe.test.mjs
node tools/client/recovery/stored-account-ingress-probe.mjs /private/tmp/account-ingress-native.json
node tools/client/recovery/stored-account-ingress-probe.mjs /private/tmp/account-ingress-sanitized.json --sanitized
node tools/client/recovery/stored-account-ingress-probe.mjs /private/tmp/account-ingress-sdk.json --emscripten
```

The focused core test also passed native, native sanitizer, exception-disabled
native, and exception-enabled SDK builds. It separately checks owned truncated
fields, scalar normalization, skip-without-initialization, mode-2 preservation,
resource reuse/destruction order, initialization retry, partial mutation before
initializer failure, replacement before storage failure, and refusal to finish
cleanup when the test-only unresolved encoder throws. Nonempty-resource and
unresolved-encoder checks are candidate interface tests, not claims of original
resource-failure or non-passkey persistence equivalence.

The ordinary startup/decoded-record sequence is subsequently recovered in
[stored-account-startup-evidence.md](stored-account-startup-evidence.md), using
the existing Base64 helper and a required whole-record verifier. Its 341-case
decoder/absent-startup differential never executes present-account verification.

Remaining unknowns are field domains, the opaque capability,
optional-resource domain/failures,
and complete account-to-profile/browser/network acceptance. This record
answers command-28 sequencing and command-92 ownership only; the larger
authorization objective remains open.
