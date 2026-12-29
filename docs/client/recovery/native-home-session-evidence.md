# Native Home Session Evidence

This document records the frozen original client's discovery, native hello,
identity submission and homepage profile-readiness boundaries. It does not
claim that the recovered candidate can yet start the original homepage.
Project HTTP account authorization is a separate adapter and is not evidence
of native profile readiness.

## Source Identity

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Original Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Original JavaScript: `reference/52618cae/client.js`, SHA-256
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- WAT: `reference/52618cae/evidence/protocol/new.wat.gz`, compressed SHA-256
  `384ba67c413e319ccdf834f3692556850b6c13e768c2736f8788f60046f5d61c`.
- C-style navigation artifact: `/private/tmp/florr-client-52618cae.dcmp`,
  SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
  This is generated `wasm-decompile` output, not recovered original C++.
  Its lines below are absolute, one-based lines in that artifact.
- WAT lines below are one-based within the named function, counting the
  `(func` declaration as line 1. WAT was used to check ambiguous control flow
  after reading the C-style output.

No codec internals or cryptographic protections were analyzed in this
investigation. Existing protocol tools and retained decoded observations are
used only for normal interoperability.

## Discovery Boundary

`f3453`, C-style name `f_vbe`, starts at dcmp line 517062. Its JSON callback
requires an object root and an object `servers` member. Each accepted region
entry is an object containing string `id`, string `ipv4` and optional string
`ipv6`; the result also retains the region name. Error paths invoke the
callback with an empty result. The function is a JSON-to-descriptor boundary,
not an account-authorization operation.

`f1414` / `f_kbb` starts at dcmp line 233807. It builds an endpoint-discovery
request and installs the callback wrapper whose implementation is `f3453`.
The existing version-bound URL contract and hostname-dependent socket
construction are documented in `docs/protocol/discovery.md`.

`f3440` / `f_ibe`, dcmp lines 516520-516789, receives the descriptor list.
The visible zero/one/multiple-entry branches return empty, return the single
entry, or start a separate latency-endpoint lookup respectively. The complete
region-selection and connection-pool policy has not been rederived here.

The retained browser sample described below independently observes the
original discovery request leading to original socket creation without a
driver URL rewrite. It establishes that narrow path, not every discovery
error, IPv6, forced-server or multi-region path.

## Physical Hello

The actual socket-open hello builder is `f4027` / `f_xxe`, dcmp lines
630341-630645. It branches on whether the physical connection's supplied
connection-token string is empty:

| Condition | Physical Packet | Fields After The Opcode |
| --- | --- | --- |
| No connection token | `48` | Build C string, stored `cp6_player_id` account-token C string or empty string, build C string |
| Connection token present | `49` | Connection-token C string |

Precise WAT checks in `f4027`:

- Lines 9-25 select the empty/nonempty connection-token branch.
- Lines 32-40 pass physical opcode `48` to the connection packet-builder
  virtual slot.
- Lines 106-136 append the first 41-byte build string and call storage reader
  `f610` for the account-token key.
- Lines 497-576 append the second build string after the token's C-string
  terminator.
- Lines 657-665 pass physical opcode `49` to the same packet-builder slot.
- Lines 1013-1031 change connection state `1` to `2` and invoke the registered
  consumer's connection callback when one exists.

The hello construction/send attempt precedes that final state check.
Connection state other than `1` suppresses the transition and consumer
notification, not the hello itself. The browser/socket bridge separately
guards its send path; encoding bytes is not proof that a network send
succeeded.

Incoming physical packet `3` is handled by `f4018` / `f_oxe`, dcmp lines
630177-630233. It reads the connection-token C string and retains it in the
connection owner, then forwards the packet to the physical consumer.
`f4018` WAT lines 17-25 check the nonempty packet and opcode `3`; lines
130-142 retain the string and forward the packet.

The physical connection token and the persisted account token are distinct
values with different lifetimes. Opening a socket, sending either hello, or
receiving connection token `3` does not set `profileReady`.

### Correcting The Command-48 Mislabel

`reference/52618cae/evidence/protocol/transport-profile-facts.json` currently
labels `f1591` as the guest-hello builder. That semantic label is incorrect.
The opcode is numerically `48`, but `f1591` is an application reliable-command
builder, not the physical socket hello.

`f1591` / `f_fib`, dcmp lines 276652-276706, appends one C string and inserts
the result into the owner's sequence-bearing reliable-request queue.
Its WAT lines 22-51 write `48` and the one string; lines 52-58 increment the
reliable sequence; lines 153-175 insert the request. The versioned protocol
specification identifies application command `48` as `squad_invite` with
one string payload. None of this matches the three-string physical hello.

Code must therefore use separate physical-frame and application-command
types. `48` alone is not a semantic name. This document leaves the historical
facts file unchanged so its original provenance remains visible.

The previously recorded standalone `f1475` resume value `100` versus inline
`49` discrepancy remains outside this investigation. `f4027` independently
and explicitly uses physical resume `49`; retained normal browser reconnect
evidence is the existing basis for the project's versioned `49` contract.

## Identity Submission

`f2347` / `f_hlc`, dcmp lines 396264-396551, is a one-shot homepage identity
submission operation. Its first byte is a latch owned by the passed operation
object, not by each physical socket.

`f2347` WAT lines 9-45 check the latch and eligibility and then set the latch.
The visible alternatives are:

- One account mode delegates to existing `f1233`; WAT lines 46-52. Existing
  passkey-flow evidence supplies the WebAuthn meaning of that path.
- An external account-data branch constructs application command `92` with
  three strings and a double; dcmp lines 396302-396408 and WAT command write
  at lines 348-350. The exact business names of these external fields are
  not claimed here.
- The ordinary branch queues application command `27` with no payload;
  dcmp lines 396325-396351, WAT lines 184-208. This is the versioned native
  `initialize` request.

The unlabelled eligibility flags need their original higher-level callers
before all login-choice transitions can be named. A recovered guest API can
accept explicit guest intent and a named eligibility result; it must not
automatically submit `27` on every socket-open event.

S-to-C application command `91` is a separate account-token persistence
operation. `f2418` / `f_aoc`, dcmp lines 424291-424374, reads the C string and
calls storage writer `f706` for `cp6_player_id` only when effects are enabled.
WAT lines 44371-44383 confirm that write. It does not establish the public
profile handle or set `profileReady`.

## Profile Readiness

S-to-C application command `72` is the native source of fresh profile
readiness. In `f2418`, dcmp lines 420461-420489:

1. The command's length-prefixed blob is consumed.
2. With effects enabled, the profile subsystem's initialization/request flags
   are ensured and `f2545` is called on a reader over the blob.
3. Only if the profile reader has established `accountData` does the
   dispatcher set `profileReady` and call `f2356`.

Exact `f2418` WAT checks are lines 30941-30955 for blob consumption and the
effects gate, lines 30973-30993 for profile initialization and `f2545`, and
lines 31011-31019 for the `accountData` gate and `profileReady` write.
Duplicate/skip-effects dispatch still consumes the payload but does not run
this state transition.

The account object and freshness flag also differ on rejection. The profile
reader destroys any existing account object before checking the incoming
version or first string. An unsupported version, a missing first string, or
an unterminated first string therefore clears live account data. The
command-72 handler does not clear an already-true `profileReady` on that
path; it simply skips its presence-gated freshness and persistence writes.
Existing `cached_account_data` storage is not overwritten by this failure.
Skip-effects dispatch does not call the profile reader, so it preserves both
the live account object and the prior freshness flag.

The isolated original probe below checks twenty combinations of five rejected
payloads, prior freshness false/true, and effects false/true. Its prior account
is installed by original `f2545`; freshness and subsystem-initialization flags
are explicit fixture inputs, not claims about natural browser startup. The
only observed import is the source-bound `a.Ka` memory copy (40 calls).
Every other import, including storage, traps. Each outer reader consumes its
complete command-72 envelope. Original code and data sections are unchanged.

```sh
node --test tests/client/home-profile-replacement-probe.test.mjs
node tools/client/recovery/home-profile-replacement-probe.mjs --out reports/client/home-profile-replacement-observation-20261229.json
```

The current original profile reader is `f2545` / `f_xsc`, starting at dcmp
line 451431. References calling `f2594` the current profile reader are stale.
The reader clears a previous account object, requires version `12`, reads the
first NUL-terminated public-handle string, constructs native defaults, and
establishes `accountData` before consuming the later profile fields.
The version check is WAT lines 439-442; the `accountData` write is WAT lines
1133-1135 and dcmp line 451803.

Consequently, `accountData` does not mean that a complete production-sized
profile blob was received. The original accepts the minimal `0c00` parser
domain and uses fallback reads for absent later fields. A strict replacement
parser must not silently claim equivalence to those fallback semantics.
The independent full-profile sample in
`reference/52618cae/evidence/commands/protocol-runtime-samples.json` checks a
1476-byte v12 profile and selected native fields, but is not itself a
homepage/browser execution.

`f2356` / `f_qlc`, dcmp lines 397693-399435, serializes a build-bound v12
account snapshot and writes `cached_account_data`. The final storage write
is visible at dcmp line 399428 and WAT lines 5913-5922. It must not be
described merely as a UI notification.

### Successful Profile Cache Ordering

The effects-enabled command-72 branch consumes the complete blob before
calling `f2545`. Once that establishes account-data presence, it writes
`profileReady = true` **before** invoking `f2356` (C-style 420461-420486).
Only after `f2356` returns does the branch consider the separate optional
account/Passkey continuation beginning at 420487. A failed external
storage write must not be interpreted as evidence that the profile was
never applied or freshness remained false.

`f2356` constructs a canonical account snapshot, not a copy of the
incoming command-72 blob. Its prefix is the 40-byte build string plus
NUL and version byte 12 (397707-397726), followed by current account
fields and serialized extensions. It passes the complete buffer through
`f992` / `f_ela` with padding enabled, then invokes `f706` / `f_eaa` for
`cached_account_data` (399422-399429). The text encoding is standard
Base64; the isolated probe uses Node's standard decoder only to check
the build/version envelope, without substituting a hand-written
encoding routine into the recovered client.

`f706`, C-style 148908-148951, owns a process-local key/value cache:

1. Look up the cached key. If the incoming C-string value has identical
   length and bytes, return without an external storage operation.
2. Otherwise update that process-local value first.
3. Probe localStorage accessibility once and retain the result.
4. If inaccessible, return without an external write.
5. Otherwise call the original JS writer with the key and text.

The exact source-checked JS ASM_CONST operations are:

```javascript
4632807: () => {
  try { return window.localStorage, false; }
  catch (error) { return true; }
}
4624894: (key, value) => {
  window.localStorage[y(key)] = y(value);
}
```

The writer has no local try/catch. The accessibility probe checks the
getter, not whether a subsequent assignment will succeed. The process
cache is already updated before assignment, so a blocked or throwing
external store must not be assumed to roll back that internal state.
The broader browser exception/retry policy is not recovered here.

`tools/client/recovery/home-profile-cache-probe.mjs` appends only an
export for unchanged `f2418`. It checks original Wasm/JS identities,
preserved code/data sections and both exact storage bridge bodies.
Its explicit fixtures enable subsystem/profile initialization guards;
only `a.Ka` memcpy and `a.a` for those two storage operations are
allowed. They never access real browser storage.

Three observed modes cover available storage, an inaccessible getter
and a throwing write. In the available mode, minimal profile `0c00`
produces a 1544-byte canonical build/v12 snapshot encoded as 2060
characters. A repeated equal profile causes no second external write.
A changed public handle produces a changed 1548-byte snapshot; a
skip-effects profile consumes its outer envelope without writing.
With an inaccessible getter, only the first probe occurs and no writes
occur even for changed profile data. At every storage import,
`accountData` and `profileReady` are already true and the outer envelope
is fully consumed. The throwing-write fixture propagates its exception
with those state flags still true. It is deliberately not retried in
the same original instance.

The three modes observed 47 complete-memory-copy imports, three storage
access probes and three write attempts in total, with no other imports.
They use the original minimal/fallback parser domain and leave the
optional post-cache account continuation disabled. They do not establish
natural startup, real storage acceptance, authorization or rendering.

```sh
node --test tests/client/home-profile-cache-probe.test.mjs
node tools/client/recovery/home-profile-cache-probe.mjs --out /private/tmp/florr-home-profile-cache-observation.json
```

The focused regression passed on December 29, 2026. Retained observations
are in `reports/client/home-profile-cache-observation-20261229.json`.

The original native-owner reset/destruction routine `f1225` / `f_dua` clears
`profileReady` at dcmp line 208751. This is an owner-lifetime transition,
not a generic physical-close callback. The higher-established-epoch path
destroys and reconstructs this owner; same-owner physical recovery does not
by itself establish such replacement. A socket close therefore must not
automatically clear fresh-profile readiness, cached account data or the
identity-operation latch. See
[home-transport-lifecycle-evidence.md](home-transport-lifecycle-evidence.md)
for the original epoch branch and the bounded candidate transport tests.

## Initialization And Settings

S-to-C application command `90` is handled in `f2418`, beginning at dcmp
line 423037. It is a native settings-initialization exchange, not a profile
response and not an HTTP account-token verification result.

The handler consumes the length-prefixed blob and, with effects enabled,
parses a typed settings object through `f1281`. If settings have already been
initialized, it compares the received values with current values; a conflict
serializes the current settings into an application command `90` reply.
The reply opcode write is WAT lines 43766-43771, dcmp line 424179.
The unchanged-values path need not send a reply.

The first-initialization path parses and copies the received/default object
and sets `settingsInitialized`; WAT lines 44084-44112, dcmp lines
424279-424285. It does not unconditionally send an initialize reply.
The original parser has native defaults, which explains the retained empty
initialization-blob fixture. Neither `settingsInitialized` nor a reply `90`
sets `profileReady`.

## Retained Runtime Observation

The existing original-only run
`build/client/browser-derived-settings-native-drained/` and verifier report
`build/client/browser-settings-native-drained-chain-2/report.json` establish
the following bounded observation:

- A labelled synthetic discovery response is delivered to the original
  `f3453` parser. Native Chromium creates the resulting WebSocket.
- At logical frame 1, the original sends the fresh physical hello with the
  frozen build, an empty account token and the frozen build.
- At logical frame 2, the fixture delivers command `90` with an empty
  initialization blob, followed by command `72` with the minimal `0c00`
  profile blob. The original writes `cached_account_data`.
- At frame 8, the outgoing reliable stream contains native `initialize27`.
- Captures, beginning with `frame-40`, read `accountData=1`,
  `profileReady=1` and `settingsInitialized=1` without a memory setter or a
  direct native callback invocation. Trusted Settings input subsequently
  produces six command-43 changes.

The fixture sends `90`/`72` immediately after hello, before the observed
`initialize27`. It is therefore not evidence that a production server waits
for `27`, or that the whole production login sequence has been reproduced.
It is also not candidate equivalence, project-server authorization evidence,
or proof of a complete homepage.

## Minimal Typed Recovery Boundary

The following is an implementation recommendation, not an additional
original-code observation:

| Module | Input And Output | Important Invariant |
| --- | --- | --- |
| `DiscoveryCatalog` | JSON objects to `ServerDescriptor {region, id, ipv4, ipv6}` | No account or profile side effects |
| `NativeHandshake` | Build, account token, optional connection token to fresh/resume physical packet | Separate physical opcodes from reliable command IDs |
| `IdentitySubmission` | Explicit login intent and eligibility to one reliable identity request | Preserve the per-operation one-shot latch; do not rearm on every socket |
| `HomeProfileState` | Cached profile, native profile-reader result, native-owner reset | `hasAccountData` and fresh `profileReady` are separate state |
| `NativeSettingsHandshake` | Current/received typed settings to initialize, compare or reply | Initialization alone does not make a profile ready |
| Emscripten browser effects | Storage, discovery HTTP and WebSocket events | Own effects only; no hard-coded original heap addresses |

A minimal profile-state interface can expose `load_cached_profile`,
`apply_native_profile`, `reset_native_owner`, `has_account_data` and
`profile_ready`. `apply_native_profile` needs an explicit result from the
recovered native parser, not a guessed boolean derived from token presence.
Only the effects-enabled native profile application can make fresh readiness
true. Owner reset makes it false. An effects-enabled `72` whose reader does
not establish `accountData` does not itself clear an already-true
`profileReady`; it leaves that flag unchanged. The original data-presence
and freshness flags must not be collapsed into a single inferred boolean.

The project `/world/accounts/policy` and token-verification HTTP adapter may
select an account token for a future native hello. Its successful HTTP status
does not contain a native v12 profile, so it must not call
`apply_native_profile` or set fresh readiness. Native token `91`, connection
token `3`, public profile handle and HTTP adapter status should remain
distinct named values.

### Recovered Hello Module

`client/net/home_session.hpp` and `.cpp` recover only the proven physical
hello writer and the subsequent connection-state notification gate.
`HomeHelloCredentials` separates the physical connection token from the
stored account token. A nonempty connection-token string selects physical
`49`; otherwise physical `48` contains the original build, account token
and repeated original build. `PacketWriter` supplies the existing C-string
semantics and bounded caller-owned storage without allocating.

There is no client-side generated protocol-constant header yet, and the
candidate build intentionally permits only `client/` and toolchain include
dependencies. The original build and physical opcodes are therefore private
constants in this module, not an include of server business code.

`complete_home_socket_open` changes only `connecting` to `open` and reports
whether the transport should notify its registered consumer. It must follow
the hello attempt; it is not a guard around the writer or transport send.
The module does not own discovery, WebSocket effects, token storage, a
reliable-command queue, identity submission, profile parsing or readiness.
An unsuccessful bounded write is a recovered API failure and must not be
sent as a complete packet. It is not a claim about the original dynamically
allocated packet builder's allocation-failure behavior.

`tests/client/home-session-core.test.cpp` checks fresh and resume packet
fields, resume-token precedence, embedded-NUL C-string behavior, exact and
insufficient storage, and the independent one-shot connection notification.
These focused native tests do not establish original homepage startup or
browser/server interoperability.

The remaining blockers include the complete discovery-selection caller
chain, every login-choice eligibility transition, typed full-profile
fallback behavior, and the actual original homepage rendering/input
consumers. These boundaries are suitable for focused implementation and
tests, not a complete-client acceptance claim.
