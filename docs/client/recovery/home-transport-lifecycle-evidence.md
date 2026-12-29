# Home Transport Lifecycle

This slice distinguishes a physical reconnect from replacement of a logical
request owner. It does not accept the complete homepage or cover wire-codec
internals.

## Original Identity

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Artifact: `reference/52618cae/client.wasm`.
- SHA-256: `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Decompiled text: `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.

These are local WABT/static observations, not REA Evidence records.

## Epoch Replacement

`f5145` / `f_xog` is the physical consumer for snapshot/reliable frames. At
WAT lines 1966857-1966910, an older epoch returns without dispatch. A strictly
newer epoch frees queued snapshot strings, installs the epoch and calls the
native-owner destructor `f1225` followed by constructor `f1514`.
The same control flow is decompiled at lines 646141-646155.

The owner destructor releases every queued request and clears its count at
decompiled lines 208878-208901. Constructor `f1514` sets the next outgoing
request number to one at decompiled line 246028, and clears the received
sequence/counters immediately afterward. WAT lines 513034-513061 independently
show those initial values. Request writer `f1591`, decompiled lines
276670-276705, confirms that this outgoing counter supplies the sequence
stored alongside each queued request.

Consequently, a higher established epoch destroys old pending requests and
restarts request numbering. Replaying an old pending request into that newly
constructed owner would not preserve the observed original lifetime.

The recovered transport deliberately treats its *first* learned epoch as
initial adoption, preserving explicit commands already queued by asynchronous
homepage input before discovery/hello finishes. That is a named candidate
integration boundary, not a claim that original `f5145` preserves a request
across its strictly newer-epoch branch. Replacing an already started logical
session clears epoch, counters and requests. Physical reconnect only resets
the physical codec/outgoing buffers and rearms the same logical owner's
pending requests. Calling reconnect before a session has begun is a no-op.

## Sequence Before Dispatch

`f5145` determines the skip-effects argument and advances the received reliable
sequence *before* calling the command dispatcher `f2418`. The exact WAT is
lines 1967666-1967686; decompiled lines 646368-646376 show the same order.
Sequence zero has effects, an old/non-increasing sequence skips effects, and
a newer nonzero sequence is committed before application payload reading.

The bounded candidate can diagnose a truncated payload that the original's
fallback reader would consume without an equivalent failure flag. This
diagnostic does not justify rolling back the original delivery sequence.
A repaired duplicate of the same sequence remains skip-effects. The candidate
also commits delivery before reading the application command varuint, matching
the original dispatch boundary.

## Typed Changes And Verification

`HomeTransport` now has named physical-reset and logical-reset operations and
an explicit started-session flag. The application/runtime path introduces no
original heap addresses or layout simulation.

`tests/client/home-transport-core.test.cpp` checks:

- A pre-discovery command survives first begin and first epoch adoption.
- A newer established epoch drops old pending requests and restarts at one.
- A same-owner physical reconnect retains epoch, sends resume hello and
  replays the unacknowledged request with its original number.
- A same-epoch resume retains the delivered reliable sequence, snapshot
  tick and request ACK. A repeated delivered command has no effects, an
  acknowledged request is not replayed, and the next request number continues.
- A lower same-epoch snapshot does not roll tick or ACK backward. A higher
  epoch accepts its new owner's lower reliable sequence and resets prior
  tick, ACK and request numbering; explicit fresh begin resets them too.
- Fresh begin clears old logical state and accepts a lower fresh epoch.
- A truncated profile advances delivery; a repaired duplicate has no effects.
- A truncated command varuint still follows the original delivery-before-
  dispatch ordering.

Native strict compilation and execution passed with C++20,
`-Wall -Wextra -Werror -fno-exceptions`. The same cases passed ASan and UBSan.
The existing codec/reliable-body library is used unchanged as a black box;
neither its internals nor any cryptographic property was analyzed.
