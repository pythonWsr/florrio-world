# Transform Linked References

This records original evidence and its bounded typed TransformOwner recovery.
No server implementation is used as a specification. The world decoder and
browser integration are separate from this investigation.

## Identity And Sources

Selected original: `reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
The JavaScript identity and unchanged original section hashes are retained in
`reports/client/transform-wire-original-v4-20261231.json`.

Local WABT decompile was used first; WAT confirms the membership tests, reference
locations, calls and store order. These are local static/execution observations,
not REA Evidence records.

| Subject | Original Functions | Decompile Lines |
| --- | --- | --- |
| Component27 installation | `f2372` / `f_gmc` | 401692-402476 |
| Full first/second reference replacement | `f1568` / `f_ihb` | 261729-261836 |
| Sparse dispatch and lazy installation | `f1568` / `f_ihb` | 263006-263010, 270316-270540 |
| Generic exact-identity reference creation | `f608` / `f_kw` | 135663-135790 |
| Entity deletion and pending reattachment | `f1568` / `f_ihb` | 255100-255423 |
| Outgoing component27 reference destruction | `f2420` / `f_coc` | 426587-426604 |
| Snapshot parent retention and detach | `f1251` / `f_dva` | 213466-213638 |
| Snapshot composition | `f2363` / `f_xlc` | 400115-400178 |
| Render composition | `f452` / `f_kq` | 107409-107451 |

The complete local listings are
`/private/tmp/florr-client-52618cae.dcmp` and
`/private/tmp/florr-client-52618cae.wat`. The durable original `f1568` WAT extract
is `reference/52618cae/evidence/entity/f1568.wat`; relevant ranges are
23652-24020 (full linked payload) and 52047-52670 (sparse linked fields).

## Distinct Relations

Component27 is installed by component-list ID27 or component-mask bit26. The
installer creates two independently registered entity references and sets the
entity component-membership bit4. This is **not** raw record-header bit4.

Full payload processing reads two handles in order when component27 is present.
Sparse fields100 and101 install it lazily and replace only the corresponding
first or second reference. Repeating a component-list entry preserves an
existing component. `f452`, `f2363`, and `f1251` consult the first reference for
parent composition. Updating only the second reference does not change the
observed snapshot pose; its broader purpose remains unknown.

Transform field31 and the full Transform payload's embedded handle are a third,
independent **map reference**. They must not become composition-parent updates.
All three references use the same generic original entity-reference lifecycle.

## Reference Lifecycle

The original-only probe executes full and sparse versions of the following:

- A requested missing full identity has a null live value, then binds when that
  exact identity arrives, including later in the same packet.
- Handles0 through32767 are null identities and do not bind.
- A stale-generation delete leaves the current live identity and references
  untouched.
- Deleting the exact target clears live values, but retains requests in the
  pending identity registry.
- Another generation in the same slot does not satisfy those requests.
- An incoming record naming a different generation while the slot is already
  live updates that live slot's payload without replacing its live identity.
  It does not make pending references to the incoming identity bind.
- After deleting that occupant, exact requested-identity arrival rebinds all
  surviving references.
- Replacing a reference unlinks its old live or pending registration; old
  identity reappearance no longer binds it.
- Deleting the owner destroys its outgoing map and component27 references.
  Recreating the owner starts with newly constructed references.

The probe observes three inbound registrations on a target shared by an owner's
map, first-linked and second-linked references, and zero after owner deletion.
Reference-only scenarios deliberately leave the Transform pool disconnected:
this establishes binding even for targets without a Transform without claiming
that such a target is valid for composition sampling.

These semantics can be implemented with typed exact-identity reference objects,
a slot registry and pending-reference lists. Intrusive pointers and original
memory locations are not required in recovered production code. Identity
arrival must resolve pending references before the snapshot-consumption pass.

## Snapshot Detach

The original snapshot resolver maintains a distinct optional cached parent pose.
When the first linked reference is live, it resolves that parent's snapshot
first and retains the parent's post-consumption composed pose, including its
full identity. Attachment does not convert the child's existing local scalar
state into a different coordinate system.

When no first linked parent is live but the cache was active, `f1251` rebases
the child's scalar **previous and target endpoints**, then clears the cache.
Statically, it looks up the cached parent's full identity. If still live it
resolves that parent's current snapshot and uses its before/after poses
respectively; otherwise both endpoints use the retained pose. Position
composition uses original float arithmetic; previous and target angles add
the corresponding parent angles. Inactive scalars become active with the
snapshot timestamp; already-active scalars retain their timestamps.

Rebasing happens before pending x/y/angle consumption. It does not rewrite the
wire fields. Consequently equal wire updates do not undo a rebase. The verified
zero-angle sequence is:

```text
child wire/local x=1; parent x=10
parent arrives: composed x=11, local x=1
parent deleted: composed/local x=11, wire x=1
another generation x=100: no binding, composed/local x=11
exact parent returns x=10: composed x=21, local x=11
```

Explicit null-parent replacement and target deletion both reach this detach
path. Replacing one live parent with another changes composition directly and
retains local scalar endpoints. The before/after snapshot poses are refreshed
even when all wire values are equal; equal-value preservation applies to the
scalar animation state, not those per-snapshot pose caches.

The rotated wire sequence uses snapshot clocks 1000, 1060, 1120, 1180 and 1240.
The initial wire angle 16384 is `1.5708202956104425`, not exactly pi/2, so the
child's composed `(3,4)` position is approximately `(5.999928,22.999905)` for
parent `(10,20)`. The parent pending update at 1060 samples the old endpoints
at fraction 0, so its cached after-pose and the child's composed pose are
unchanged in that snapshot. On parent deletion at 1120, both child endpoint
positions use the retained rotated pose. Already-active x/y keep timestamp 1000;
the inactive angle activates at 1120. Another generation does not bind, while
exact reappearance composes the retained rebased child endpoints with the new
parent pose.

WAT precisely confirms the float operations. Both x rebase endpoints use
`parentX + (localX*cos - sin*localY)`. Rebased y uses
`parentY + (localX*sin + cos*localY)`. Snapshot composition's y places parentY
last. These parentheses matter for single-precision rounding; the decompiler
omits them. The candidate uses ordinary Emscripten math functions.

## Lifecycle Phase

Reference replacement and deletion happen while `f1568` processes entities and
update registered live pointers immediately. They do not call `f1251` and do
not clear the render cache. At `f1568`'s tail, after entity records and commands,
the Transform dense pool's snapshot guards are all cleared, then every Transform
is resolved by `f1251`. Durable WAT lines 63045-63155 show the guard-clearing loops
and consumption call. Render function `f2421` separately clears the render
guard. Therefore a same-phase already resolved snapshot/render pose remains
cached despite structural changes until its respective boundary.

`TransformOwner` now has distinct `begin_snapshot()/consume_snapshot()` and
`begin_frame()` operations, with no implicit structural cache invalidation.
Deletion, pending exact-parent arrival and detach never by themselves trigger
endpoint rebasing.

## Verification And Boundaries

`tools/client/recovery/transform-wire-original.mjs` runs **11 scenarios /
62 observations**, with exports-only instrumentation and unchanged original
code/data sections. `tests/client/transform-wire-original.test.mjs` passes.

```sh
node --test tests/client/transform-wire-original.test.mjs
node tools/client/recovery/transform-wire-original.mjs /tmp/transform-wire.json
```

Exact-identity binding, reference cleanup, full/sparse linked-field meaning,
wire timing, rotated retained-pose detach/rebind and changing-clock activation
are observed. The separate snapshot differential covers 128 cases / 512 observations
with the cached exact parent still live and changing before/after poses, all
scalar activation masks and pending parent/child values. Native, ASan/UBSan and
pinned SDK candidates match all output bits and clock reads. See
`transform-owner-evidence.md` for report paths and integration contract.

Map-switch snapping, cycles, sampling a live
parent without Transform, the second reference's broader purpose, complete
Ready/Stage2 ownership and rendering remain unverified. The original sampling
functions assume a live linked parent has a Transform; a generic reference
being live alone does not establish this precondition.

The typed owner implements this snapshot rebase stage; its cycle rejection
remains a bounded candidate policy, not established original-world behavior.
