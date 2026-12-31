# Homepage World Reference Lifetimes

## Identity And Method

Authority is the frozen `52618cae` artifact, not the current server:

- Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JS SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Local WABT decompilation:
  `/private/tmp/florr-client-52618cae.dcmp`.
- Local WAT: `/private/tmp/florr-client-52618cae.wat`.

REA MCP remains unavailable. These are local static and runtime observations,
not newly produced REA Evidence. Diagnostic layouts occur only in probes and
this record. Production code uses typed fields and standard containers.

The differential appends exports only through the existing `world-probe.mjs`
helper. Original code and data sections are unchanged, with their hashes retained.
Snapshots are delivered to unchanged original `f1568`. No server implementation,
server writer, network fixture, or authorization substitute supplies expected
behavior.

## Original Behavior

The original entity-reference resolver is `f608 / f_kw`, decompilation
`135663` onward, WAT `134501` onward. Full view decoding calls it around
decompilation `257146`, not `f1270`. It returns an empty reference for identities
at or below `32767`. Otherwise it selects the live matching generation or
attaches the reference to a pending owner keyed by the complete identity.

Entity installation in `f1568`, decompilation `255350` onward, transfers pending
references to the newly present identity. Deletion around `255080` onward
transfers incoming references to the pending registry, clears their live values,
and then destroys/resets the entity. This is not permanent invalidation:

- Referencing a missing entity exposes zero until that identity arrives.
- Arrival later in the same snapshot also binds the reference.
- Deleting a stale generation leaves the live entity and its references alone.
- Deleting the live target exposes zero but retains the pending identity.
- An alternate generation using the same slot does not bind the old reference.
- Recreating the exact original identity binds the retained reference again.
- Replacing a field, shrinking a reference vector, or destroying its view
  releases those pending references.
- Vector growth preserves the prefix and initializes added entries as empty.
- Duplicate references, self references and independent view owners remain
  distinct; dense view removal still swaps the last owner into the removed slot.

These lifecycle effects were executed against the original, not inferred solely
from the intrusive-list implementation.

## High-Level Ownership

`HomeWorld` now owns requested identities separately from the view's currently
resolved values. A reverse index maps each target identity to typed reference
locations: a view owner and an optional vector index, with no index denoting the
follow field. Entity creation and deletion touch only incoming reference
locations for that identity; they do not scan all entities or view vectors.
No original hash table, linked-list layout, pointer arithmetic, or manual virtual
dispatch is reproduced.

`WorldViewReferenceObserver` reports each actual follow/vector assignment and
vector resize to the world owner. The unowned protocol decoder's default observer
still returns raw wire identities, preserving its separate decoder contract and
existing differential. Sparse updates retain untouched pending identities instead
of reconstructing them from currently exposed zero values.

Unsupported fields and malformed snapshots retain earlier mutations. The core
test includes a pending follow assignment followed by an unsupported field, then
later target arrival; the earlier assignment remains effective.

## Component One Bytes

Constructor `f1067 / f_boa`, decompilation `188590` onward, initializes the
component's three byte fields to zero. Its WAT starts at `317504`. The full
reader at decompilation `255432-255477` reads the three bytes in order. Sparse
fields `1`, `2`, `3` at `263007-263058` update them independently.

They are represented by `HomeWorldSceneFlags::{first,second,third}`. Names stay
neutral because the complete meaning and consumers are not recovered.
The differential covers all 256 values for each byte, default installation,
full replacement, independent sparse update, deletion and generation reuse.
The session-transition projection consumes only the separately established first
byte predicate; no invented common readiness gate is added.

## Validation

All three final reports contain **32 scenarios / 1,324 frames**, with zero
mismatches:

- `reports/client/home-world-lifetime-differential-native-20261230-v1.json`
- `reports/client/home-world-lifetime-differential-sanitized-20261230-v1.json`
- `reports/client/home-world-lifetime-differential-sdk-20261230-v1.json`

The SDK is checked against `client/toolchain-lock.json`. Candidate source hashes
are identical across these reports. The sanitizer run enables ASan/UBSan.
The focused Node batch passes five tests: the new lifecycle comparison, existing
homepage world comparison, existing view decoder comparison, account command 28
comparison and session-frame comparison. Independent `home-world-core` assertions
cover pending references, scene defaults/full/sparse updates, retained partial
mutations, reset and all previously established snapshot boundaries.

```sh
node --test tests/client/home-world-lifetime-probe.test.mjs
node tools/client/recovery/home-world-lifetime-probe.mjs \
  reports/client/home-world-lifetime-native-new.json
node tools/client/recovery/home-world-lifetime-probe.mjs \
  reports/client/home-world-lifetime-sanitized-new.json --sanitized
node tools/client/recovery/home-world-lifetime-probe.mjs \
  reports/client/home-world-lifetime-sdk-new.json --emscripten
```

Reports require new paths rather than overwriting previous evidence.

## Limits

The queue, original clock and snapshot inputs are explicit subsystem
preconditions, not natural browser startup or live authorization. The comparison
does not recover transform-parent reference lifetimes, all other reference-bearing
components, original allocation-failure behavior, nonempty embedded commands,
full scene rendering, or missing homepage page owners. The candidate's explicit
reference allocation limit remains a recovery bound, not an original limit.
This does not establish complete homepage, authorization or production-switch
acceptance.
