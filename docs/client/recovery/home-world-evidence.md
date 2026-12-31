# Homepage World Snapshot Evidence

## Scope And Identity

This pass restores owned homepage snapshot state in
`client/net/home_world.{hpp,cpp}`. It does not replace the world renderer, accept
unknown snapshot data, or establish live authorization.

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JS SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Existing artifact identity:
  `ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.
- Static navigation: `/private/tmp/florr-client-52618cae.dcmp` and
  `reference/52618cae/evidence/entity/f1568.wat`.
- Runtime observation:
  `tools/client/recovery/home-world-probe.mjs`, using the original module with
  only function exports added. Original code, imports, tables, and data remain
  unchanged, with section and function hashes retained in the report.

REA MCP was unavailable. The local static and execution observations below
are ordinary analysis, not newly produced REA Evidence. Original function
numbers and memory locations occur only in analysis/probes, not runtime code.

## Snapshot And Mutation Order

The logical snapshot is opcode `1`, epoch, tick, acknowledgment, and byte
length of the complete deletion/entity block. `HomeTransport` delivers the
whole logical frame; `HomeWorld::apply_snapshot` owns its bounded parsing.
The original queue entry starts after opcode and epoch.

Original `f1568` writes current tick and acknowledgment on every snapshot,
retains the maximum tick, and applies entity changes only when the received
tick exceeds the previous maximum. An old/equal tick skips exactly the
declared entity block. Current acknowledgment is not monotonically clamped
inside this world reader; transport acknowledgment handling is separate.

The entity block contains:

1. A deletion count, one skipped byte, and that many fixed-width handles.
2. A second skipped byte.
3. Entity records ending with a zero fixed-width handle.

Entity handles are decoded by rotating the fixed-width wire integer left
15 bits. WAT deletion reads at lines 1420-1530 and record reads at lines
2195-2250 establish both halves of the rotation; the C-style decompiler
incorrectly drops the right-rotation contribution in some expressions.

Records read a header XOR `203`, then install/ensure listed components, then
decode full or sparse payloads. The supported header forms are full `1`,
component bitmask `16`, skipped component list `64`, and arriving `128`.
Arriving is latched rather than cleared by a later non-arriving record.
Component bitmask bits 30/31 are ignored in the original installer.
Cumulative component and sparse field deltas use XOR `1`, with zero decoded
delta as terminator.

The original installer `f2372`, C-style 401692 onward, ensures listed
components. An empty list does not remove previously installed components.
Full payloads walk all installed components, not merely newly listed ones.
Sparse fields auto-install their owner even when the component list is
skipped.

## Owned Entity And View Lifetime

Original view constructor `f729`, C-style 150642-150803, appends new view
components to a dense collection. Destruction in `f2420`, view portion
425635-425747, removes with swap-last and repairs the moved pool index.
`HomeWorld` expresses this as an owned entity map, optional typed components,
and a dense vector of view handles.

The ten original-vs-native lifecycle observations establish:

- Install order `[32774, 32770, 32775]` is retained; it is not handle sorting.
- Ensuring an existing component does not reorder it.
- Deleting the middle entry yields `[32774, 32775]`.
- Deletion for another generation of the same slot is ignored.
- A record for another generation of an already-live slot updates its
  existing state while retaining the original live identity.
- Deleting the first view swaps the last into the first position.
- A new generation installed after deletion appends.
- Bitmask installation ignores the two high bits.
- A skipped component list still permits sparse view-owner installation.
- An old tick preserves entities/views while updating current tick and ACK.

The title selector uses the actual first view, then mask `4` in its flags;
mask `2` is a separate Ready checked state. See
`home-readiness-evidence.md`. `first_view()` exposes retained partial state:
a later unsupported field does not undo earlier installation or flags.
Completeness diagnostics must not be misrepresented as an original title
gate.

## Supported Homepage Data

The ordinary homepage fixture contains full radius/transform, map resource
`40`, clock `92/94`, camera `47/50`, view `44/51/52`, and shop `36/37`.
Its literal bytes were consumed by unchanged original `f1568`. The semantic
test no longer includes or invokes current-server writers: bounded,
test-local `PacketWriter` helpers construct the lifecycle fixtures, and the
ordinary six-record fixture retains the independently verified bytes.

One complete six-record snapshot is consumed by unchanged
original `f1568` and by `HomeWorld`. The resulting radius, position, angle,
map handle, arrival flag, map resource kind/seed, camera, zoom, view flags,
Unix/monotonic clocks, ten shop descriptor/discount pairs, and rotation
deadline are exactly equal.

Recovered typed data:

- Full radius: flags byte then normalized float.
- Full transform: normalized `x`, normalized `y`, map handle, fixed-width
  angle multiplied by exact double `0x1.922147658a371p-14`.
- Sparse transform: fields `29`, `30`, `32`, delegated to the existing typed
  transform decoder.
- Map resource `40`: varuint narrowed to `uint16_t`, followed by varuint seed.
  `f2370`, C-style 401413-401600, writes this pair; `f1065` initializes the
  absent resource-kind sentinel to `65535`.
- View full and fields `44-52`: delegated to the typed view decoder. See
  `world-view-evidence.md`.
- Shop `36`: `f1608`, C-style 278945-279055, consumes exactly ten petal
  descriptors and varuint discounts narrowed to a byte.
- Rotation `37`, Unix `92`, monotonic milliseconds `94`: normalized doubles.
  Nonfinite and subnormal inputs normalize to positive zero.

The Transform payload's handle is its intrusive map reference, also updated by
sparse field `31` in the original. It is not the composition parent: that
separate relation belongs to the entity header's linked component and is read
after the full component payloads. `HomeWorldTransform::map_handle` retains the
decoded wire identity; map-reference lifetime resolution and header relation
support are not added by this semantic naming correction.

Shop fields `36/37` install component `9`; Unix/monotonic fields `92/94`
install inline component `25`. Both use the same original backing allocation,
but have independent component membership, presence flags, defaults, and
lifetimes. The old `component-inventory.json` label for component `9`, and
`projection-fields.json`'s component label on time fields, conflate them.
Direct original WAT takes precedence: field `37` around lines 33795 onward
uses entity flag byte `58` mask `1` and backing shop member `8`; field `92`
at lines 49348 onward uses entity flag byte `60` mask `1` and time member
`504`. Time construction initializes Unix seconds and monotonic milliseconds
independently of shop state.

The selected world's backing allocation is reached through world-owner
member `1396`. Field `92` writes the normalized Unix-seconds double at backing
member `536`, and field `94` writes monotonic milliseconds at `560`.
The Ready composite's LockedInHel deadline comparison follows this same
owner path; the deadline itself is a separate optional profile value.

Original `f2420`, C-style 426569 onward, clears time's registry presence byte
`4` when destroying component `25`, without clearing shop. Shop destruction
likewise clears its own presence byte. Six additional unchanged-original
comparisons use different entity handles for shop and time: deleting either
retains the other, reconstructing shop zeros only its offers/deadline, and
reconstructing time zeros only its clocks. Typed `shop()` and `time()` expose
presence independently; no original object layout is reproduced.

The current implementation supports one owner per singleton component and
explicitly rejects a second shop owner or second time owner before its
payload. General same-component multi-owner overwrite and removal effects
are not guessed.

## Active Owner And Time Presence

The selected owner's byte used by `f1442`, `f2009`, and `f3674` is not an
independent "world gate." It is exactly the registry presence flag for time
component `25`: the selected registry starts at owner member `8`, and its
time-presence byte is registry member `4`. The same owner's registry backing
pointer and the time object's Unix-seconds member resolve to the field `92`
storage described above. Shop-only snapshots therefore do not establish
this chooser/countdown gate.

`tools/client/recovery/home-world-presence-probe.mjs` directly exports unchanged
`f1514`, `f1568`, `f1225`, and `f2009`. Its twelve original lifecycle
observations construct the actual selected registry, then use entity
snapshots to install and delete components. They establish:

- A constructed active owner, empty snapshot, and shop-only snapshot all
  leave time absent and the chooser hidden.
- Unix field `92`, monotonic field `94`, and explicit component `25`
  installation independently establish time membership. Default Unix time
  is zero, including a monotonic-only installation.
- Deleting shop retains time; deleting time hides the chooser.
- Updating Unix time past the optional profile deadline changes the chooser
  gate; deadline equality is not locked.
- Deactivating the selected owner hides the chooser even if its time state
  remains allocated. Clearing and reconstructing the registry removes time.

Retained report: `reports/client/home-world-presence-20261229/report.json`,
SHA-256 `1043bf261d6aca8b1af0264ffb543eb18e702a3bafb22a38ed9a189b90a11c5c`.
`tests/client/home-world-presence-probe.test.mjs` checks these observations.
Profile/resource initialization and deadline `101` are explicit controlled
fixture inputs; this is not natural startup or authorization acceptance.

Static startup context is separate from that runtime observation. Original
`ug` / `f3395`, decompiled lines `515011-515035`, sets the selected owner
active and constructs its registry before entering `f1925`. Original
`f1925`, `315250-315300`, may destroy/reconstruct it when the selected
descriptor/status changes. Higher-epoch `f5145`, `646135-646155`, clears the
queued snapshots and registry then reconstructs it. First epoch adoption is
therefore not equivalent to active-owner creation, and receiving a snapshot
alone is not equivalent to time membership.

The Ready toggle request `f1501` instead tests the active selected owner and
first-view flag mask `2`; it does not require time presence. The stage selector
`f665` uses first-view flag mask `4` and account/profile gates, also not time
presence. See `home-readiness-evidence.md`; these consumers must not share an
invented common readiness flag.

## Explicit Boundaries

Unsupported paths stop before the unknown payload and return entity,
component/field, and exact cursor diagnostics. Earlier mutations remain:

- Unknown component IDs and sparse fields.
- Extended/unrecovered header bits.
- Full shop, region, and time schemas, even if these components were previously
  installed by sparse fields.
- A second owner for the same shop or time component.
- Nonempty embedded command streams.
- View reference allocation bounds and invalid sparse reference indices.

The entity terminator must coincide with the declared block boundary. After
the block, this implementation consumes the known two-byte trailer, empty
command-list terminator, two skipped bytes, and trailing zero varuint.
Nonzero command tags return `unsupported_command` before command payload.
No arbitrary length is guessed or silently skipped.

Epoch is an explicit owner boundary: `reset(epoch)` clears the owned state.
An epoch mismatch returns without resetting. The host resets before first
epoch adoption or a higher epoch, and retains the world on physical socket
close or same-epoch resume. See `home-transport-lifecycle-evidence.md`.

The standalone view decoder retains raw wire identities. `HomeWorld` now
separately owns requested view identities, resolved values and pending-reference
lifetimes; see [Reference Lifetimes](home-world-lifetime-evidence.md).
Transform map references, camera interpolation, map asset loading and rendering
remain incomplete.
Rift field `71` remains unsupported. These controlled queue comparisons do
not constitute a browser Hello/account authorization acceptance.

## Reproduction

```sh
node --test tests/client/home-world-probe.test.mjs
node tools/client/recovery/home-world-probe.mjs \
  --out reports/client/home-world-20261229/report.json
```

The probe compiles/runs `tests/client/home-world-core.test.cpp` with strict
warnings, compares ten view/tick and six independent shop/time lifecycle
cases, and compares the complete ordinary homepage fixture. The recovery test
and original/candidate probe compile with `-Iclient`, `-fno-exceptions`, and
`-fno-rtti`, without server headers, server include roots, or server libraries.
The current server remains a separate black-box interoperability target, not
the source of client behavior or the semantic fixture implementation.
Core assertions also cover unsupported boundaries, second same-component
owners, retained mutations, old/equal ticks, epoch reset, installed-component
full walks, and every truncated prefix of a valid frame. No original
artifact is a client build/runtime dependency.
