# World View Decode Evidence

## Identity And Scope

The typed decoder `client/net/world_view_decode.{hpp,cpp}` recovers original
full view data and sparse fields `44-52`. It owns strings, optional values,
variant alternatives, and reference vectors; it does not emulate original
object layout.

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JS SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Existing artifact identity:
  `ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.

`tools/client/recovery/world-view-probe.mjs` adds exports for original world
construction, snapshot consumption, death-source, squad-inviter, and guild
invitation helpers. Its report verifies unchanged original code/data and
records original/candidate input and dependency hashes. REA MCP was
unavailable; these are ordinary local observations, not new REA Evidence.

## Fields And Order

The original full read order is:

| Sparse Field | Typed State | Wire Value |
| --- | --- | --- |
| 44 | `follow_handle` | Rotated fixed-width entity handle |
| 45 | `death_source` | Tagged variant |
| 46 | `squad_inviter` | Presence bit, optional C string |
| 47 | `camera_x` | Normalized float |
| 48 | `referenced_entities` | Size and full handles or indexed sparse updates |
| 49 | `guild_invite` | Presence bit, optional tag and name strings |
| 50 | `camera_y` | Normalized float |
| 51 | `zoom` | Normalized float |
| 52 | `flags` | Raw byte |

Native constructor `f729` initializes zoom to `1`, flags to zero, empty
strings/references, and absent inviter/invitation. The full read observes all
nine updates in that order; sparse reads observe only present fields.

Death-source tag `0` reads a literal string, `1` a validated mob descriptor,
and `2` a varuint narrowed to one byte. Other tags preserve the existing
alternative and consume no alternative payload. Invalid mob descriptors
normalize through the existing `PacketReader` descriptor primitive.

Optional presence is a packed bit, not a length-prefixed Boolean. Absent
optionals clear existing values. C strings own their decoded bytes and
respect the existing bounded reader's truncation diagnostics.

Full references read a size and that many fixed-width handles. Sparse
references resize while preserving the previous prefix, then apply
one-based cumulative indexed updates. A zero new size clears immediately:
there is no nested terminator to consume in that case. This boundary was
confirmed using a following real record and corrected during comparison.

## Camera Notifications

Original camera fields restart their interpolation timer on every received
field, including equal target values. They must not use the transform
decoder's changed-value-only notification behavior.

The unchanged original reader was given targets at these controlled times:

| Time | Target | Previous Interpolation Start |
| --- | --- | --- |
| 1000 | 12.5 | 0 |
| 1060 | 24 | 6.25 |
| 1120 | 24 | 15.125 |
| 1180 | 24 | 19.5625 |

Both camera-axis timestamps restart on all four updates. Typed observers
therefore receive every camera update and identify full versus sparse mode.
This is target/timer evidence, not a full rendered-camera acceptance.

## Exact Comparison

The probe performs 158 exact original-vs-native cases:

- Full defaults and distinct owned fields.
- All nine sparse fields and following-record boundaries.
- Reference grow, shrink, clear, and preserved prefix.
- Optional set/clear and bit cursor positions.
- All relevant death-source alternatives, invalid descriptors, and unknown
  tags.
- Float zero/subnormal/normal/extreme/nonfinite bit patterns.
- Truncated full, sparse, and direct helper inputs.

State values match exactly. Original helper cursor and bit-cursor values
match when directly observable. Complete snapshot paths use a following
real entity record to verify payload boundaries. Truncated record cases
compare the resulting state only, because the original queue owns its
reader internally.

## Remaining Boundaries

`maximum_view_references = 65536` is a recovery allocation bound, not an
inferred native limit. Invalid sparse-reference indices return an explicit
error before the indexed handle payload. Unknown fields return before their
payload; preceding mutations remain.

The original resolves entity handles through intrusive reference ownership.
The current decoder records raw wire identities. The exact comparison uses
live generation-valid handles and null; pending references, deletion-side
clearing, stale generation references, and re-resolution remain world-owner
work. No complete homepage, natural browser authorization, Ready activation,
or final rendering equivalence is claimed by this decoder test.

## Reproduction

```sh
node --test tests/client/world-view-probe.test.mjs
node tools/client/recovery/world-view-probe.mjs \
  --out reports/client/world-view-20261229/report.json
```

The test also compiles/runs `tests/client/world-view-core.test.cpp` with
`-Wall -Wextra -Werror`, including unknown-field, allocation-limit,
invalid-index, normalization, and incremental failure assertions.
