# Native Identity Operation Evidence

This is a narrow recovery of the frozen original client's `f2347` identity
operation. It also includes the bounded command-24 writer and an isolated
unchanged-original queue comparison added on December 30, 2026.
It does not implement browser authentication, command-92 credential payloads,
complete reliable transport, profile parsing or
homepage rendering. No token or HTTP result is treated as profile readiness.

## Source Identity

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Original Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- WAT: `reference/52618cae/evidence/protocol/new.wat.gz`, compressed SHA-256
  `384ba67c413e319ccdf834f3692556850b6c13e768c2736f8788f60046f5d61c`.
- C-style navigation artifact: `/private/tmp/florr-client-52618cae.dcmp`,
  SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
  This is generated `wasm-decompile` output, not original C++.

The C-style artifact was read before WAT control-flow cross-checks. C-style
line numbers below are absolute and one-based. WAT line numbers are one-based
within the named function, counting its `(func` declaration as line 1.
REA MCP tools were unavailable; these are local static-artifact observations,
not REA Evidence records or observations of live execution.

No cryptographic algorithm, codec internals or protection was analyzed.
This work concerns only ordinary native authentication/session sequencing.

## Latch And Eligibility

`f2347` / `f_hlc`, dcmp lines 396264-396550, receives the native operation
object. Its first byte is a submission latch:

1. A set latch returns immediately, before lazy account-data initialization.
2. Otherwise, the original ensures the shared stored identity subsystem has
   been initialized.
3. Eligibility is the OR of stored OAuth2 data, pending OAuth2 login
   credentials, Passkey login mode, and the low guest-selection bit.
4. No eligibility leaves the latch clear, so a later call may submit.
5. Eligibility sets the latch before selecting or performing an action.

The exact C-style checks and latch write are lines 396279-396291. `f2347`
WAT lines 9-11 guard the existing latch, 12-20 perform lazy initialization,
21-42 test eligibility, and 43-45 write the latch.

The gate contains no physical socket phase, connection-token presence,
HTTP authorization status, settings initialization or profile-ready test.
Those must not be invented as eligibility conditions. Likewise, an active
global session is not a prerequisite for all primary branches; it is checked
only for the optional OAuth2 login follow-up described below.

## Naming The Inputs

These names follow additional static call and data references, not the
original compiler's missing source type names:

| Recovered Input | Original Observation |
| --- | --- |
| `oauth2_data_available` | `f786` / `f_gda`, starting at dcmp 159185, loads the original `oauth2_data_DO_NOT_SHARE` storage key and owns the data-presence flag used by `f2347`. The key is the NUL-terminated data string at original memory location 416718. |
| `oauth2_login_available` | `f2249` / `f_nhc`, dcmp 385192-385211, constructs a pending four-string login bundle from three supplied strings plus an empty fourth string. Its calls at dcmp 514827 and 514856 pass original provider literals `discord` and `appleid`, respectively. |
| `passkey_login_selected` | `f2347` compares the shared account mode specifically with `1` and delegates to `f1233` / `f_lua`. `f1233`, beginning at dcmp 210397, follows the existing Passkey challenge/authentication path. Other account-mode values do not independently satisfy `f2347` eligibility. |
| `guest_selected` | The homepage action in `f3611` / `f_xhe`, dcmp lines 524547-524563, sets the same low-bit flag before calling `f839` / `f_hfa`; that function repeats the eligibility test and calls `f2347` for the current owner. |
| `active_session_available` | The separate owner-presence flag is checked at dcmp 396451, after the primary non-Passkey operation. It controls the optional pending-login follow-up only. |

The static `discord` and `appleid` literals are seven bytes at original data
locations 398635 and 399511. The original `f786` also references
`oauth2_token_DO_NOT_SHARE` at 416692 and the `passkey` provider literal at
364244. This document does not recover the persisted credential format,
its validation procedure or the credential fields' individual meanings.

The two OAuth2 availability flags are independent. A pending provider login
can exist without stored OAuth2 data, and both can be present together.

## Routing And Ordering

Once the latch has been set, the primary route is selected in this order:

| Condition | Primary Action | Optional Follow-Up |
| --- | --- | --- |
| Passkey login selected | Delegate to `f1233` | None; this branch returns directly |
| Otherwise, stored OAuth2 data available | Submit stored OAuth2 data through application command `92`, containing three strings and one double | Queue `24` only when pending OAuth2 login credentials and the active session are both available |
| Otherwise | Queue application command `27` with no payload | The same conditional `24` follow-up |

`f2347` WAT lines 46-52 confirm the priority and direct return of the
Passkey route. Lines 172-208 construct the one-byte `27` command and increment
the owner's reliable sequence. The queue insertion follows at lines
227-251. The `92` opcode write is lines 348-350; its original three string
writes are dcmp lines 396379-396387 and its double write is line 396408.

After either non-Passkey primary route, WAT lines 645-652 require both
pending login credentials and the active owner. The `24` opcode write is
lines 809-811, followed by four string writes at lines 838, 859, 880 and 901.
The C-style follow-up gate is lines 396450-396452; the packet is constructed
at lines 396486-396507 and inserted in the reliable queue afterward.

Thus `27` must be named native initialization, not exclusively guest
initialization. A pending Discord/Apple login without stored OAuth2 data
also produces `27`, then optionally `24`. Conversely, existing stored
OAuth2 data does not outrank explicitly selected Passkey login.

These are application commands, not physical hello frames. The physical
`48`/`49` hello and its connection-state transition are separately recovered
in `client/net/home_session.*`.

## Operation Lifetime

The native owner constructor initializes the submission byte to zero at
dcmp lines 246052-246053 and invokes `f2347` at line 246208. Another original
caller, `f839`, invokes it on the current owner at line 165313 after
login-choice state changes. These calls share the owner's operation rather
than creating a fresh latch for every physical socket.

The Passkey failure/stale-generation callback `f5333`, dcmp 666655-666678,
always clears request-pending. Outside login mode 1 it returns unchanged.
For mode 1, a missing result, absent active owner, or stale generation clears
login selection; if a current owner exists, it also clears that owner's
operation latch before calling `f1535` to refresh login choices. A general
reset-on-disconnect or reset-on-writer-failure rule is not supported.

The recovered `IdentityOperation` therefore has no socket-open or generic
reset method. Its default construction represents a new native identity
operation. Its bounded `complete_passkey_login` method recovers the explicit
failure/stale retry path and returns the remaining effect to its caller.
The exact effect order, successful-assertion boundary, original probe and
unrecovered ownership are recorded in
[home-authorization-gates-evidence.md](home-authorization-gates-evidence.md).

## Recovered Interface And Tests

`client/net/identity_operation.*` accepts the five named inputs and returns
an `IdentitySubmission` consisting of one primary action and the conditional
OAuth2 login follow-up. It sets the one-shot latch before returning an action.
The caller must execute the primary action before the follow-up.

The module does not load storage or infer the input flags. In particular,
the project HTTP authorization adapter is not implicitly converted into
`oauth2_data_available`, `oauth2_login_available` or Passkey selection.
Adapters need their own evidence before making those transitions.

The proven `27` application-byte writer is included; the later
`net/oauth2_request.*` module supplies the separately verified `24` writer
described below. The caller's
existing reliable queue owns sequence allocation and envelope writing.
No queue or new transport protocol is introduced. An insufficient bounded
`PacketWriter` returns failure; it does not rearm the already-consumed
operation. This recovered bounded API is not a claim about original
dynamically allocated packet construction under allocation failure.

`tests/client/identity-operation-core.test.cpp` covers:

- All 32 combinations of the five inputs, including Passkey precedence.
- Waiting without consuming the latch, followed by a later eligible submit.
- One submission per operation despite repeated calls or changed choices.
- A new operation's independent latch.
- Exact one-byte `27`, caller-owned reliable sequence and storage failure.
- All 64 normalized Passkey callback/operation-latch combinations.
- A stale callback rearming the current owner before a later fresh submit.

These native tests verify the recovered transition and writer only. They
do not establish an original browser differential, successful project-server
authentication, complete homepage startup or animation equivalence.

## Command-24 Payload And Original Queue Comparison

`client/net/oauth2_request.*` defines a borrowed, named `OAuth2LoginRequest`
and writes its application command through the existing bounded
`PacketWriter`. The owning startup bundle remains in `core/oauth2_callback`.
Neither original memory layout nor a second reliable queue is introduced.

The wire order is **provider, code, additional, redirect URI**, each a
NUL-terminated byte string after opcode `24`. The four-string owner's logical
order is provider, code, redirect URI, additional; blindly writing its member
order would swap the final two fields.

Original `f2249` initializes those owned values at dcmp 385192-385211.
The temporary copies and string writes in `f2347` are dcmp 396467-396507;
the instruction index confirms temporary construction at instructions
710-783 and the four `f544` calls at 835, 856, 877 and 898.
`f544` copies through the first NUL if present and otherwise appends one.
The candidate reuses `PacketWriter::write_cstring`, including the existing
embedded-NUL behavior.

`tools/client/recovery/oauth2-request-probe.mjs` exports only unchanged
original `f2249`, `f415` and `f2347`. The probe supplies synthetic native
owners and pending credentials, marks the separate stored-account subsystem
initialized and absent, and leaves Passkey mode idle. No stored credential
decoder, integrity routine or protection is exercised.

Thirty cases compare the actual original reliable queue's application bytes,
sequence progression and one-shot latch against `IdentityOperation` plus the
candidate writers. Coverage includes all pending/active/guest gate combinations
at three initial sequences, plus empty, Apple, nonempty additional, embedded
NUL, UTF-8 and long-field cases. `f2347` executes twice in each case; commands
must not repeat. An eligible non-Passkey action produces `27` first, then
`24` only when pending credentials and an active owner are present.

- `reports/client/oauth2-request-differential-native-v1-20261230.json`:
  30 cases, zero mismatches.
- `reports/client/oauth2-request-differential-sdk-v1-20261230.json`:
  30 cases, zero mismatches.

All original code/data sections are hash-verified unchanged. This is an
isolated original-function execution with synthetic objects, not natural
startup, a physical socket comparison, or real server authorization.

`tests/client/oauth2-request-core.test.cpp` additionally checks every output
capacity below/exactly at a complete request, sentinel preservation, no
identity-latch rearming after a bounded writer failure, and an owned Apple
callback-to-initialization/login sequence. Native ASan/UBSan and pinned SDK
programs pass. Candidate capacity failure is a safety boundary, not a claim
of equivalence to original allocation failure.

Remaining gaps are the shared identity initialization's complete lifecycle,
the `92` credential type/effects, pending-credential mutation beyond startup,
Passkey success and complete login-choice reset ownership, production reliable
queue integration and complete native profile/page acceptance. The new writer
is not yet wired into the browser target.
