# Homepage Identity And Scene Gates

This bounded recovery separates native identity selection, scene predicates,
HTTP authorization, and profile readiness. It adds typed predicates and the
explicit Passkey failure/stale callback transition. It does not connect or
display the complete homepage.

## Source Identity

- Original Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Original JS: `reference/52618cae/client.js`, SHA-256
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Decoded WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
- C-style navigation artifact: `/private/tmp/florr-client-52618cae.dcmp`,
  SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.

C-style output is generated `wasm-decompile` output, not original source.
Line locators below are absolute and one-based in the named local artifacts.
REA MCP was unavailable. Static observations and the offline original-Wasm
probe below are ordinary local evidence, not REA Evidence records or a live
browser observation. No cryptographic algorithm, challenge construction,
credential codec, or protected transport was analyzed.

## Identity Gates

`f3969` repeats the eligibility predicate already recovered in `f2347`:
stored OAuth2 data OR pending OAuth2 login OR Passkey login mode 1 OR guest
selection. The outer toolbar block begins at WAT 1718445; its conditional
branches are at 1718459-1718475. The later live gate, WAT 1719054-1719074,
combines the same selection with not-warping.

`home_toolbar_identity_gates` accepts the existing `IdentityInputs` and a
typed warp flag, returning `outer` and `live`. An active session is not part
of either gate. These inputs do not mean that server authorization or the
profile is complete. Their independently recovered meanings and source
callers are in [identity-operation-evidence.md](identity-operation-evidence.md).

The original lazy stored-identity initialization remains an owner effect.
The pure helper does not read browser storage or construct identity objects.

## Scene And Category Gates

`f891` / `f_hha` starts at dcmp 170867 and WAT 256245. `f664` / `f_oy`
starts at dcmp 144193 and WAT 164271. Both select either the active scene
state or the null-scene fallback, then resolve the current entry and its
scene reference through the owner.

`HomeSceneGateInput` records a normalized snapshot. Names intentionally
describe only proven roles: `transition_latch`, `warp_active`, `owner_flag`,
`primary_latch`, `fallback_latch`, `current_entry_available`,
`current_scene_available`, and `current_scene_flag`. Their full ownership
and domain meanings are not recovered here. In particular, the latches
must not be renamed HTTP authorization or profile readiness.

The exact `f891` decision order is:

1. Transition latch or warp returns true.
2. An available current entry with an available scene returns false.
3. The owner flag returns false.
4. A clear primary latch returns true.
5. With a current entry, return scene-available AND scene-flag.
6. Without one, return NOT fallback-latch.

The ordering is retained even where a later branch is unreachable for an
ordinary consistent snapshot. The owner must first resolve references;
these helpers never dereference original heap layouts.

`f664` category behavior is:

| Category | Predicate |
| --- | --- |
| 0 | Always true. |
| 1 | NOT `f891`. |
| 2 | True immediately when `f891` is true. Otherwise require the primary latch, no warp, and either an entry with no scene/clear scene flag, or no entry with the fallback latch. |
| Other | False. |

Category 2 is therefore not category 1 with additional account requirements.
For the all-clear initial snapshot, categories 0/1/2 are true/false/true.
For primary-latch plus current entry/scene/scene-flag, they are
true/true/false.

## Passkey Failure And Stale Callback

`f5333` / `f_dwg`, dcmp 666655 onward, clears the shared request-pending
flag before checking mode. The bounded transition is:

1. Always clear request-pending.
2. A mode other than login mode 1 returns without changing the selection
   mode or the operation submission latch.
3. In login mode 1, require a non-null result, an active owner, and equality
   of the captured and current owner generations.
4. If any requirement fails, clear login selection, clear the current
   owner's identity submission latch if an owner exists, then call `f1535`.
5. Otherwise enter assertion handling, leaving the selection and submission
   latch intact at this boundary.

The first four steps are at dcmp 666670-666678. The current-owner latch is
cleared even when the callback belongs to an older generation. This is not
a generic reset-on-disconnect or reset-on-packet-write-failure rule.
`f1233` captures the generation at dcmp 210481 after setting pending at
210469; owner construction advances that generation at 246206.

`IdentityOperation::complete_passkey_login` returns `ignored`,
`refresh_login_choices`, or `accept_assertion` and updates only the proven
selection, pending, and operation-latch state. Its `selected` bool means
specifically native login mode 1, not an arbitrary nonzero account mode.
The method must be called on the current owner's operation.

`refresh_login_choices` is an effect boundary, not a completed reset.
The caller must perform the original `f1535` / `f_bgb` effects in order:
clear the login flag, clear guest selection, clear the auxiliary choice flag
if set, destroy the pending four-string OAuth2 login bundle if present,
then call `f839` to refresh the current owner's identity selection. Those
effects are at dcmp 247633 onward. No shared strings or UI ownership are
invented in this small helper.

The success branch clears the operation's pending assertion storage and
continues through original assertion handling and command 57. It has not
been implemented or exercised here. `accept_assertion` must not mark an
account authenticated or a profile ready.

## Original Probe And Candidate Tests

`tools/client/recovery/home-authorization-gates-probe.mjs` checks both
artifact digests and adds only exports for original functions 891, 664,
and 5333. Its retained report is
`reports/client/home-authorization-gates/original-gates.json`.

The instrumentation preserves code and data sections. The resulting
instrumented module SHA-256 is
`acc5b6b10f1532b60841253ca47a5a4767752fa25009d442472b4b75b0117b65`.
All imports are fail-fast spies; none were invoked. No original application
startup, network request, credential read, or browser interaction ran.

The probe observes 256 boolean scene snapshots with both active-scene and
null-fallback selection, giving 512 cases. It tests categories
`[0, 1, 2, 3, 255]`; the combined result FNV-1a-64 is
`e1723985a64926e5`. The candidate C++ test independently computes that exact
fingerprint from the typed predicates.

The same probe observes 124 `f5333` ignored/failure/stale cases across modes
`[0, 1, 2, 3]`, result/owner/generation/pending/submitted combinations.
The four mode-1 current-owner success cases are deliberately excluded.
The pending OAuth2 bundle is absent in this fixture, so its destructor
ownership is a static observation only. The candidate identity test covers
all 64 combinations of its six normalized callback/latch inputs and a
stale callback followed by a fresh identity submission.

These tests verify bounded function behavior only. They do not establish
full homepage rendering, animation equivalence, or server acceptance.

## HTTP And Session Integration Boundary

`client/core/account_authorization.*` and
`client/host/account_authorization.mjs` are a project-owned HTTP adapter.
They implement policy, credential storage, `/world/accounts/verify`,
persistence, and token-URL cleanup with their own cancellation generations.
`profile_ready()` correctly remains false. HTTP 204 does not establish a
native OAuth2/Passkey choice or any `f891` latch.

`client/net/home_session.*` and its host packet wrapper currently cover
physical hello 48/49, incoming connection-token 3, and the socket-open phase
transition. The packet wrapper does not discover a server or open a socket.
It does not submit the reliable native identity operation or consume a
complete profile.

Authorization-to-discovery-to-socket orchestration, reliable native identity
submission, full profile ownership, and the actual root display connection
remain separate integration work. The HTTP adapter's generation is not the
original Passkey owner's generation, and the two must not be substituted.
