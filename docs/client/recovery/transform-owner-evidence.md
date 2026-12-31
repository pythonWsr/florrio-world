# Generation-Safe Transform Owner

This is a bounded typed owner around the recovered transform arithmetic. It
does not replace the existing `TransformState`, `TransformView`, or world
decoder interfaces.

## Original evidence

The selected frozen artifact is `reference/52618cae/client.wasm` with SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.

- `f452` marks the current transform resolved before recursively resolving its
  parent, samples local coordinates through `f2548`, rotates only when the
  absolute parent angle is at least `2^-52`, and adds the parent position.
- `f452` narrows the local angle to `float` before adding it to the inherited
  angle, and uses negative zero for independent-angle inheritance.
- `f2548` consumes pending map coordinates before sampling each axis and applies
  the selected offset only when the selected state is the exact current object.

These facts are from the local decompile/WAT artifacts
`/private/tmp/florr-client-52618cae.dcmp` and
`/private/tmp/florr-client-52618cae.wat` (WAT `f452`, decompile `f452` and
`f2548` ranges 107409-107451 and 453636-453805). No server implementation is
used as a specification.

## Owner semantics

`TransformOwner` stores each node in an individually allocated `Entry`, while a
slot vector provides generation-aware lookup. Growing the vector cannot move a
node. Parent and selection references use exact `EntityHandle` values, so a
deleted parent cannot be followed after its slot is reused by another
generation. Replacing or removing a parent clears borrowed live pointers while
retaining the full requested handle; arrival of that exact identity rebinds it.
Missing parents are valid references and resolve to no parent pose meanwhile.
An exact-parent reverse index retains child references, including missing
parents. Installing/removing a parent visits only its actual dependents;
replacing/removing an outgoing reference uses indexed swap removal. Installing
N unrelated Transforms is no longer quadratic in the pool size. Cycle checks
remain proportional to ancestor depth and are a bounded owner policy.

`begin_frame()` advances an owner cache epoch in constant time. Within a frame,
repeated resolution reuses the cached pose like the original `resolved` bit.
Direct state edits may call `invalidate(handle)` explicitly; parent changes,
independent-angle changes and owner installation/removal do not invalidate an
already resolved render pose. Changes to view/map inputs are expected at the
original render-frame boundary because the original cache is frame-scoped.
Resolution uses a reusable path vector, not recursive C++ calls. Each node is
sampled at most once per epoch; arithmetic and clock-read order remain
parent-first.

The original reference replacement/deletion paths change live references during
record processing, without clearing the render cache. `f1568` clears the separate
snapshot guard only after entity records and commands; `f2421` clears the render
cache at its own frame boundary. These static boundaries now control owner
invalidation instead of immediate structural invalidation.
The mutable accessor borrows only animation data; state inspection is const and
owner methods control parent links and independent-angle policy.

## Focused verification

`tests/client/transform-owner-core.test.cpp` covers:

- stable addresses after slot-container growth;
- parent deletion, exact-identity re-arrival and same-slot generation replacement;
- missing-parent references, cycle rejection and a 4,096-node hierarchy;
- generation-safe parent and selection links;
- per-frame cache invalidation versus same-frame cache reuse;
- selected-position offset ordering through the existing typed sampler.
- separate snapshot and render cache lifetimes, retained-parent endpoint rebasing,
  exact-generation detach/rearrival and dense-pool swap-removal consumption order.

The test is intentionally independent from the browser target and from
`HomeApplication`; it can be compiled with the owner, existing transform, and
scalar-animation sources.

The core test passes native C++20, ASan/UBSan and the pinned Emscripten 6.0.10
toolchain, including the 4,096-node chain. The prior `transform-core.test.cpp`
also passes without edits.

## Original Differential

`tools/client/recovery/transform-owner-probe.mjs` verifies both original
artifact hashes and appends only exports for the existing original functions.
The original code/data sections remain unchanged. It executes original
composition/local-position sampling with declared acyclic parent links, exact
selected objects, no active map, and a deterministic browser clock.

The **192 scenarios / 576 observations** include first resolution, same-frame
cached access, declared next-frame cache reset, independent angles, signed zero,
the rotation threshold, varying interpolation timestamps, separate clock reads,
and deterministic parent chains. The pinned Emscripten candidate is bit-exact
for all pose coordinates, angles, resolved flags and clock-read counts.

Native macOS `sin/cos` differs in some least-significant coordinate bits from
the original Emscripten library. Native and ASan/UBSan reports require exact
state/angle/read-count values but permit relative `1e-12` for positions only.
They retain all **72 exact mismatches** in `exactMismatches`; these runs are
explicitly labeled native portability checks, not bit-exact acceptance.

Reports:

- `reports/client/transform-owner-differential-native-v5-20261231.json`.
- `reports/client/transform-owner-differential-sanitized-v5-20261231.json`.
- `reports/client/transform-owner-differential-sdk-v5-20261231.json`.

Reproduce:

```sh
node --test tests/client/transform-owner-probe.test.mjs
node tools/client/recovery/transform-owner-probe.mjs /tmp/transform-native.json
node tools/client/recovery/transform-owner-probe.mjs /tmp/transform-sanitized.json --sanitize
node tools/client/recovery/transform-owner-probe.mjs /tmp/transform-sdk.json --sdk /opt/homebrew/bin/em++
```

These are local static/WABT and execution observations, not REA Evidence
records. No transport codec, authorization or cryptographic protection
function is executed. Complex map-snap branches, complete world ownership,
browser pixel equivalence and server exchange remain outside this boundary.

## Transform wire timing

The original `f1568` record decoder writes wire values first and queues only
changed transform coordinates/angles in pending slots. For a component already
present, a full payload does **not** reset scalar animation state: it preserves
the previous/target/timestamp values and only queues changed wire values.
Sparse fields 29 (x), 30 (y), and 32 (angle) follow the same comparison and
queue-on-change rule. Field 31 is the Transform's intrusive **map reference**;
it is not the composition parent.

The snapshot tail clears a distinct snapshot-resolution guard and then
iterates the Transform dense pool and invokes `f1251`
(`f_dva`) only when the pool owner is wired. Its consumption order is x, y,
angle. An inactive scalar is initialized with `previous = target = pending`
and the snapshot clock; an active scalar first samples its old interpolation,
then assigns the pending value as the new target and records the snapshot clock.
Pending flags are cleared before `consumeWorld` returns. Equal wire values do
not touch scalar state or the timestamp.

The tiny original-only probe
`tools/client/recovery/transform-wire-original.mjs` demonstrates these states
against the frozen Wasm. The harness must set the same owner linkage used by
the shipped runtime: `world + 1396` points at the renderer/system object, and
the first word of that object points at the Transform-pool owner. In the probe
this is `put(world + 1396, renderer)` followed by
`put(renderer, world + 8)`. Without the second linkage the decoder still
writes wire values and pending slots, but the dense-pool animation consumer is
not reached, so pending flags remain set. This is a harness precondition, not
a production TransformOwner policy.

At an initial update that changes a scalar from zero, with the linkage active,
the original leaves `previous = target = wire` and `active = 1`; a zero scalar
that does not change remains inactive. Later changed updates preserve the old
previous value while replacing target/timestamp. This confirms that
`TransformOwner` should model decode and snapshot consumption as separate
stages, and must not reinterpret the Transform map reference as
`set_parent`.

The same probe also covers a missing map identity: the owner Transform first
stores a null live pointer while retaining the full requested handle, then an
exact `32772` entity arrival rebinds the Transform intrusive reference even
when that target has no Transform component. This is independent of the
composition-parent relation stored in the entity's component27.

The snapshot-resolution guard and the render-resolution cache are separate:
the former is cleared by the `f1568` snapshot tail, while `f2421` clears the
latter at the render frame boundary. The owner must not collapse both into one
unconditional decode-time invalidation rule.

## Component27 Lifetime

The phrase "entity header flag4" must not be interpreted as record-header bit4.
The original's component27 sets membership bit4 in the entity's third component
membership byte. Its first reference supplies the composition parent; its
second reference is separate and retains a neutral name. Details, lifecycle
observations and the snapshot-detach boundary are in
`docs/client/recovery/transform-linked-reference-evidence.md`.

The owner now implements the bounded acyclic snapshot-consumption/rebase stage.
`TransformSnapshotState` names the before/after poses and retained exact parent
identity/pose. Sampling preserves original child-before-parent clock order;
pending consumption is x, y, angle. A reusable iterative work path avoids a
recursive C++ stack even for 4,096 parents. Dense iteration preserves original
swap-removal order.

The WAT, rather than the decompiler's flattened expression, establishes float
association: x is `parentX + (x*cos - sin*y)`; y is
`parentY + (x*sin + cos*y)` for rebase and
`(x*sin + cos*y) + parentY` for snapshot composition. Angles remain doubles.
The standard Emscripten `sinf/cosf` are used without custom replacements.

`tools/client/recovery/transform-snapshot-probe.mjs` covers **128 scenarios /
512 observations**: six rotation angles, all scalar activation masks, pending
parent/child updates, varying timestamps and per-read clock increments, cached
same-snapshot access, and detach with the cached exact parent still live.
All before/after poses, scalar endpoints, timestamps, flags, retained poses and
clock-read counts match exactly in native, ASan/UBSan and the pinned SDK runs:

- `reports/client/transform-snapshot-differential-native-v2-20261231.json`.
- `reports/client/transform-snapshot-differential-sanitized-v2-20261231.json`.
- `reports/client/transform-snapshot-differential-sdk-v2-20261231.json`.

## Integration Contract

1. Install new Transform components with zero animation state. Repeated full
   payloads retain existing scalar history.
2. Record changed wire coordinates/angles and queue only those pending values.
   Equal wire values must not overwrite rebased endpoints or timestamps.
3. Apply first-component27-reference changes and exact-identity deletion/arrival
   to live parent links during record processing. Do not clear snapshot or
   render caches at these mutations. Field31 remains a map reference.
4. At the original post-record/post-command snapshot boundary, call
   `begin_snapshot()` once, then `consume_snapshot(clock)`. No owner mutation
   performs this automatically; partial reader failure/exit policy belongs to
   the caller and is not established by this differential.
5. Call `begin_frame()` at the original render-cache clearing boundary, not
   unconditionally when a packet arrives. Snapshot consumption does not clear
   an already resolved render pose.

Direct animation borrowing plus the existing field queueing helpers is the
mutation interface; no heap offsets or copied original object layouts are
needed. Cycles, live parent identities without Transform, map-switch snapping
and the second component27 reference's purpose remain outside this owner
acceptance boundary.
