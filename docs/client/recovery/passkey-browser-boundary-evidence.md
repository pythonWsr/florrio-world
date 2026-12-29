# Original Passkey Boundary

## Identity And Scope

This is a bounded observation of the original authorization state, browser
interface, callbacks and reset ordering. It does not accept a restored client,
real authenticator, account authorization, or complete homepage.

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Matching JS SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Decompiled text SHA-256:
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- WAT SHA-256:
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.

Decompile references use `/private/tmp/florr-client-52618cae.dcmp`; WAT and
the supplied SHA-pinned index resolve exact instructions. Numbers below are
analysis locators only. They are not candidate object layouts or APIs.
Existing matching evidence is retained in
`reference/52618cae/evidence/protocol/passkey-flow-audit.json` and
`reference/52618cae/evidence/commands/server-dispatcher-inventory.json`.

## State And Challenge

The original has one application-level mode: idle0, sign-in/get1 and
link/create2. Its browser-operation-in-flight flag and owner generation are
separate state. Each logical identity owner has a submitted latch, owned
challenge bytes and challenge-requested latch.

The owner constructor `f1514` initializes submitted false, empty challenge,
and requested true. Replacing the owner increments the application generation,
cancels mode2 only, and calls the identity submission helper. It does not clear
the in-flight flag or prompt Skip/countdown latches. Physical reconnect is not
established as an owner replacement or prompt reset.

`f1233` (decompile210397) returns while in flight or idle. With an empty
challenge it waits when requested is true; otherwise it sets requested and
queues payloadless client46. A nonempty challenge dispatches according to
the current mode. Mode2 additionally requires fresh profile and installed
account; failure clears mode. API unavailability reaches the ordinary failure
callback rather than synthesizing a credential.

Server96 reads a length-wrapped challenge, installs its owned bytes, clears
requested, and calls the same helper. Idle caches it without opening an
authenticator. The initial requested=true therefore requires the server to
pre-send the first challenge; waiting for client46 on the first click stalls.

`f2347` (decompile396264) submits each logical owner once. When mode1 is
selected it invokes the Passkey helper. The separately selected Guest path
queues client27. The title sign-in control sets mode1 only when no browser
operation is in flight, then refreshes the identity-selection owner.

## Browser Interface

The unchanged JS expressions are:

| Purpose | Selector | Callback |
| --- | --- | --- |
| `navigator.credentials.create` | `4616735`, line85 | `ig`, `f6996`, then `f5336` |
| `navigator.credentials.get` | `4618435`, line87 | `jg`, `f6994`, then `f5333` |
| `preventSilentAccess` | `4619823`, line89 | No result |
| `signalCurrentUserDetails` | `4619999`, line89 | No result |
| `signalUnknownCredential` | `4620284`, line90 | No result |
| RP selection | `4632611`, line107 | `florr.io` or current hostname |

Before create/get, both expressions abort the previous shared
`Module.cp6AuthAbortController`, then install a new controller. Failure to create
an AbortController does not prevent the credential API attempt: signal remains
undefined. Rejections, synchronous throws and unreadable responses all call the
matching failure callback. Advisory signal API absence, throws and rejections
are swallowed.

Create uses resident key required, requireResidentKey true, user verification
discouraged, attestation none, algorithms-7 and-257, and public-key type.
The RP name is the literal `florr.io`. RP ID is `florr.io` on that host and its
subdomains, otherwise the current hostname. User ID is the profile public
account handle encoded as UTF-8, not the separately delivered bearer. Name and
displayName use the permanent nickname or the localized `UI/Login/GuestName`.
The fallback packed localization key is `77309806722`: its pointer395394 and
length18 resolve to that Login key, not `UI/Title/GuestName`.

Create returns rawId, SPKI from `getPublicKey()`, algorithm from
`getPublicKeyAlgorithm()`, and clientDataJSON. Null public key fails.
It does not return attestationObject or creation authenticatorData.

Get uses mediation optional, UV discouraged, RP ID and challenge; no
allowCredentials member is present. It returns clientDataJSON,
authenticatorData, signature, userHandle and rawId. Null userHandle is copied
as empty bytes. No HTTP request occurs in these bridge expressions.

The JS copies response fields into temporary allocations, calls Wasm while
they are alive, then frees them. Original exports build owned C++ result
objects before dispatch. A typed browser adapter must preserve owned callback
values without copying the original temporary heap ABI.

## Callback And Wire Ordering

`f2455`/`f2456` (decompile438285/438440) remove a matching request callback from
its registry before invoking it. An already-consumed request ID is ignored.

Get completion `f5333` (decompile666655) clears in-flight first. A mode other
than1 then returns. Missing result, absent owner or generation mismatch clears
mode, clears current owner submitted when present, and calls the transient
login reset. Successful completion leaves mode1 selected, consumes the current
logical challenge, queues assertion57, and retains an owned assertion.

Create completion `f5336` (decompile667204) clears in-flight first and returns
unless mode2. It sets mode idle before checking the result, owner and generation.
Failure does not call the transient reset. Valid completion consumes the
current logical challenge and queues registration1.

Commands1 and57 each have a varuint outer payload length. The inner order is:

- Registration1: rawId byte blob, ZigZag int32 algorithm, SPKI byte blob,
  NUL-terminated clientDataJSON.
- Assertion57: NUL-terminated clientDataJSON, authenticatorData byte blob,
  signature byte blob, NUL-terminated UTF-8 userHandle, rawId byte blob.

Each byte blob has a varuint length. The strings are not independent
length-prefixed byte blobs. Original string writers stop at the first NUL or
append a NUL at the end. Reliable sequencing belongs to the existing request
queue, not the WebAuthn browser bridge.

This boundary is functional interoperability only. It contains no credential
generation, signature algorithm, key recovery, weakness analysis, or substitute
verification implementation.

## Reset And Server Responses

`f1539` (decompile249077) performs these actions in order: mode idle, discard
retained assertion, call preventSilentAccess, capture owner submitted when
present, clear external login/profile state, reset transient login state, and
request owner refresh when no owner existed or the captured submitted latch
was true. It does not explicitly abort the controller, clear in-flight or
increment generation.

The external/profile reset is `f2349` (decompile396576): remove external login
data, remove `oauth2_data_DO_NOT_SHARE`, and discard the loaded profile.
Transient reset `f1535` (decompile247633) clears prompt Skip and timer-started,
Guest intent and transient external login state, then refreshes login choices.
The old timer timestamp is not zeroed.

The SHA-pinned direct-call index finds `f1539` in completed-control branches
`f2230` and `f3611`, and server82 in dispatcher `f2418`.
It finds `f1535` only in `f1539` and failed/stale get completion `f5333`.
These bounded callers do not justify resetting prompts on every reconnect.

Server72 installs the new profile and may signal current user details from a
retained assertion; it then discards that assertion. Server3 signals an unknown
credential only when the delivered credential ID equals the retained assertion
ID, then discards the assertion. Another dispatcher branch, current command28,
clears mode1 around decompile414064. Its full payload and business meaning
remain opaque. It must not be renamed or implemented as a generic login-success
command based on this one state mutation.

## Reproduction And Limits

```sh
node --test tests/client/passkey-browser-boundary-probe.test.mjs
node tools/client/recovery/passkey-browser-boundary-probe.mjs \
  --out reports/client/passkey-browser-boundary-20261229/report.json
cd agent/client-analysis
python3 index.py ../../reference/52618cae/client.wasm \
  sql "select src,pc,dst from site where dst in (1233,1514,1535,1539,2347,2349) order by dst,src,pc"
python3 index.py ../../reference/52618cae/client.wasm fn 1233 470 200
python3 index.py ../../reference/52618cae/client.wasm find UI/Login/GuestName
```

The AST probe runs six exact original expressions under an isolated synthetic
host, preserving their source ranges and hashes. All20 cases pass: create/get
options and success bytes, null key/userHandle, promise rejection, synchronous
API failure, unreadable response, controller failure, four RP hosts, and all
four advisory-signal outcomes.

The retained result is not browser, cryptographic, HTTP, WebSocket or original
Wasm execution. Callback state and wire order above are static observations.
The existing `core/account_authorization` is a separate local bearer-policy
model, not this original WebAuthn state. Its legacy manual-heap host adapter
must not enter the clean browser target. Typed bindings and token-storage
ownership may be reused independently.
