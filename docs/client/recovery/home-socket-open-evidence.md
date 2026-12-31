# Home Socket Open Ordering

Date: 2026-12-31. This is a bounded recovery slice, not complete homepage or
authorization acceptance.

## Authority

The authority is the frozen `reference/52618cae/client.wasm` from build
`52618caec8c835bda88ce34c17aa6214ef3f7f84` (SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`).
REA was unavailable in this session. The observations below come from the
local `wasm-decompile` artifact `/private/tmp/florr-client-52618cae.dcmp`
(SHA-256 `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`)
and the corresponding WAT, plus focused typed tests. Numeric function and
memory locations are analysis anchors only.

## Original Order

`f4027` is the physical socket-open Hello owner. Its visible order is:

1. Select fresh physical Hello `48` when the current connection token is
   empty, otherwise resume Hello `49`.
2. For fresh Hello, read the `cp6_player_id` account token through the
   shared storage owner. Resume Hello does not read that key.
3. Construct the bounded Hello and call the browser socket send selector.
4. Only after that attempt, change the connecting state to open.
5. If a connection consumer is installed, notify it.

The send result does not gate the final state mutation. The normal browser
selector returns false for a non-open socket and catches `send` exceptions;
those are ordinary failed attempts rather than a reconstructed transport
failure policy. A host/storage exception is different: it propagates and
prevents later state mutation. A consumer exception occurs after the phase is
open and therefore leaves the open state in place.

Incoming physical packet `3` (`f4018`) stores a bounded connection token and
forwards the packet to the physical consumer. It does not perform the open
transition itself.

## Typed Boundary

`client/net/home_socket_open.hpp/.cpp` adds `dispatch_home_socket_open` with
named `HomeSocketOpenEffects`. It:

- reads `cp6_player_id` only for fresh Hello;
- writes the existing typed physical Hello through `PacketWriter`;
- checks typed socket presence and ready state before giving a borrowed byte
  span to a send effect;
- mutates `HomeConnectionPhase` only after that effect returns;
- notifies the consumer only after the phase mutation.

When no physical socket exists, or when its ready state is false, encoding and
sending are skipped but the connecting-to-open transition still occurs. This
is distinct from an exception thrown by a storage, readiness or send effect,
which interrupts the later transition.

It does not own WebSocket objects, browser storage, authorization policy,
profile readiness, reliable commands, or codec/protection internals. It is
connected to `HomeTransport::opened` and the browser CMake source list.
`HomeApplication` supplies mandatory socket-presence, readiness and send
effects, plus its shared `LocalStorage` owner. Browser host registration is
allowed after application startup because the I/O runtime is installed then.
This integration is awaiting concentrated regression against fresh artifacts;
the original consumer-notification callback remains outside the connected
transport boundary.

## Verification

`tests/client/home-socket-open-core.test.cpp` covers:

- fresh storage-read ordering for both send success and ordinary send failure;
- resume precedence and no storage read;
- non-connecting phases still attempt the Hello but do not notify;
- shared positive storage cache;
- optional consumer absence;
- storage, send and consumer exceptions with partial state preserved.

The unchanged-original outer probe
`tools/client/recovery/home-socket-open-probe.mjs` appends only exports for
the physical open function and a synthetic string assignment helper. Its
ready-state fixture remains false, so no codec, encoding, or protection path is
executed. Across 488 scenarios the native, ASan/UBSan and pinned
Emscripten/Node candidates each match the original's phase, exception and
event order with zero mismatches:

- `/private/tmp/home-socket-open-native-v3.json`
- `/private/tmp/home-socket-open-sanitized-v3.json`
- `/private/tmp/home-socket-open-sdk-v3.json`

These reports are local temporary artifacts; the source and test are the
durable evidence. They do not establish network acceptance or real
authorization.

The focused test passed with:

- native `-Wall -Wextra -Werror`;
- native `-fno-exceptions -fno-rtti`;
- ASan/UBSan;
- pinned Emscripten 6.0.10-git / Node.

This slice does not claim natural-browser, provider, real-credential,
discovery, codec, server, or complete authorization equivalence.

## Account Token Replacement And The Shared Cache

The ordinary server command `91` writes the same account-token key that fresh
Hello reads. This is a static observation of the pinned original, not a new
authorization, credential-verification or protection implementation.

In `f2418`, the opcode-minus-one table at decompilation 411221-411222 maps
command `91` to label `B_ka`. Its branch at 424291-424373:

1. Aligns the reader's partial bit cursor, then consumes an owned string up to
   its first NUL or the supplied input end.
2. Checks the duplicate/skip-effects argument only after parsing the string.
3. When effects are enabled, calls the shared storage writer `f706` with the
   account-token key and that owned string's C-string view.
4. Releases the temporary string. This branch does not directly notify the
   connection consumer, mark the profile ready or rearm the identity operation.

WAT 1145952-1145964 confirms the skip-effects check followed by the key
constant and `call 706`. The key is the same original constant used by
`f4027` immediately before `call 610` at WAT 1919333-1919334. The existing
physical-open original probe identifies that read as `cp6_player_id`; these
numeric locations are analysis anchors only.

The branch has no separate "terminating NUL found" admission gate: a bounded
unterminated string retains the remaining input bytes. This does not establish
equivalence for the enclosing reliable frame decoder, arbitrary malformed
commands or allocation failures.

The important integration consequence is shared cache ownership, not an extra
browser persistence callback. As established independently in
[Local Storage](local-storage-evidence.md), `f706` changes the native positive
cache before the capability/browser effect, suppresses an identical cached
write, and propagates a browser exception without undoing the cache mutation.
Command `91` must therefore write through the same typed `LocalStorage` owner
borrowed by fresh Hello. Writing only through a JS persistence adapter can
leave an earlier positive `cp6_player_id` cache entry stale even when the
browser property contains the new value. Calling both paths would instead
duplicate the original browser effect and alter exception behavior.

This additional trace is static evidence only. The previously reported
488-scenario original comparison covers socket-open ordering, not command
`91` dispatch, account-token rotation, or browser integration.

### Bounded Command-91 Execution

The subsequently added
`tools/client/recovery/home-account-token-ingress-probe.mjs` appends only
exports for original `f2418` and `f610`. It directly calls command `91` with
synthetic reader/storage fixtures. Original code and data sections remain
unchanged. It does not call the transport codec, any protection producer,
startup entry, real provider or Ready operation.

The independently named high-level boundary is
`client/net/home_account_token_ingress.hpp/.cpp`. Parsing owns the borrowed
`PacketReader::read_cstring()` result and retains `complete` only as a
diagnostic. Applying effects does not reject an incomplete string; it writes
through the supplied shared `LocalStorage` unless skip-effects is true. No
original addresses, layout, manual dispatch table or replacement reader were
introduced. Browser integration and the shared build list are outside this
module's scope.

All three retained reports contain **54 scenarios / 76 dispatches and zero
mismatches**:

- `reports/client/home-account-token-ingress-differential-native-20261231-v1.json`
- `reports/client/home-account-token-ingress-differential-sanitized-20261231-v1.json`
- `reports/client/home-account-token-ingress-differential-sdk-20261231-v1.json`

The SDK report verifies the pinned compiler/tool hashes through the common
`verifyProbeSdk` helper. Reports bind candidate source hashes, original
identity and the exports-only transformation.

The observations cover:

- Missing body and NUL-terminated empty string both yield an empty stored
  value when effects are enabled. Their cursors remain at input end.
- Unterminated short and long strings retain all remaining bytes, advance to
  input end and reach storage. There is no successful-terminator requirement.
- The first NUL is consumed and leaves later bytes unread. A following complete
  command `91` can be dispatched from that cursor. Without the NUL, the same
  bytes are part of the current string, not a separately discoverable record.
- A reader starting with a partial bit cursor advances one byte and clears
  the bit cursor before reading the command. Skipped commands still consume
  exactly the same body and perform no capability, read or write effects.
- Storage capability/write callbacks see the already-consumed final reader
  cursor. A thrown write does not roll back that cursor or the newly cached
  value, and an identical subsequent write is suppressed. The old external
  browser value can therefore remain while the cache holds the new value.
- Cached identical values, absent/empty browser values, shared availability
  results and capability exceptions retain the original effect order.

`tests/client/home-account-token-ingress-core.test.cpp` additionally checks
owned-copy independence, body-level bit alignment, following-record cursor
preservation, skip-without-storage and cache-before-write failure. It passed
native, native ASan/UBSan, native `-fno-exceptions -fno-rtti` and pinned
Emscripten/Node runs. The standalone probe test also passed.

These are bounded dispatcher/storage comparisons, not acceptance of the
enclosing reliable decoder, complete authorization, concrete physical-open
consumer callback or browser integration.

### Physical-Open Consumer Limit

The exact consumer notification sequence is decompilation 630637-630641:
only the connecting phase advances to open, then a non-null consumer is called
through its interface callback. The existing original probe proves callback
order with a synthetic consumer. It does not identify the concrete consumer
installed by the production constructor or establish its application effects.
Treating a missing callback as equivalent requires that separate lifetime and
constructor trace.
