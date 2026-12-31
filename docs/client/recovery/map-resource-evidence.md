# Map Resource Descriptor

This isolated recovery names the first map-resource component used by the
camera owner. It does not restore tile layers, procedural map generation,
collision, or rendering.

## Authority

- Wasm: `reference/52618cae/client.wasm`
- SHA-256: `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`
- Decompile: `/private/tmp/florr-client-52618cae.dcmp`
- WAT: `/private/tmp/florr-client-52618cae.wat`

The original resolver is `f_wq` / function 464. Its input is the region
component's `resource_kind:uint16`, `seed:uint32`, and an absent-resource
sentinel of `65535`. The resolver first checks the component's already-owned
resource. Otherwise it uses one cache entry per resource kind, keyed by the
last seed and a weak resource reference. A matching live entry is reused;
changing the seed replaces the entry. A previous component can keep its old
resource alive through its strong owner.

The recovered source anchors are:

| Behavior | Decompile lines | WAT lines |
| --- | --- | --- |
| Local resource, sentinel, kind/seed cache lookup and weak lock | 108369-108415 | 37474-37597 |
| Kind-name registry has exactly 30 entries | 162466-162489 | 227690-227739 |
| Static map width, height, tile width and tile height assignments | 108707-108725 | 38664-38739 |
| `repeat_border` lookup and JSON truth conversion | 108765-108809 | 38908-39087 |
| Default `repeat_border=false`, following flag=true | 283956 | 638743-638747 |
| Cache replacement and component strong ownership | 117542-117595 | 68638-68730 |
| Wire update clears the local resource before installing kind/seed | 401594-401597 | function 2370, final stores |
| Camera consumes the resource returned from the first region component | 430027-430039 | 1165454-1165507 |

The four JSON keys are observed at original data addresses 388414 (`width`),
370732 (`height`), 388386 (`tilewidth`), and 370716 (`tileheight`). The
property name is `repeat_border` at 380250. These are evidence-only locators;
candidate code uses named fields and standard smart pointers, not raw memory.

## Typed Descriptor

The resolver's four fields are the map document's:

| Descriptor field | Original resource field |
| --- | --- |
| `columns` | `width` |
| `rows` | `height` |
| `tile_width` | `tilewidth` |
| `tile_height` | `tileheight` |
| `repeat_border` | map property `repeat_border` |

The camera adapter maps these to the existing `CameraMapResource` factors:

```text
extent_x_a = columns
extent_x_b = tile_width
extent_y_a = rows
extent_y_b = tile_height
bounds_disabled = repeat_border
```

The 30 original resource kinds are represented, including procedural
`pyramid` (`63 x 63`) and `br/pyramid` (`23 x 23`). Their map layers remain a
separate recovery item. The seed is part of cache identity even when the
descriptor dimensions are seed-independent. The camera's map-transition
identity remains the complete owning entity handle, not this resource key.

## Validation

- `tests/client/map-resource-core.test.cpp`
- `tests/client/map-resource-probe.test.mjs`
- `tools/client/recovery/map-resource-probe.mjs`
- Native differential: 38 observations, 0 mismatches.
- ASan/UBSan differential: 38 observations, 0 mismatches.
- Pinned Emscripten SDK differential: 38 observations, 0 mismatches.

Reports:

- `reports/client/map-resource-differential-native-v2-20261231.json`
- `reports/client/map-resource-differential-sanitized-v2-20261231.json`
- `reports/client/map-resource-differential-sdk-v2-20261231.json`

The original probe appends only a test export for function 464 and implements
the browser `a.Ka` memmove import with the original JS's `copyWithin` operation
(`client.js` line 241). All other original code and data sections are
byte-identical. It compares 30 descriptors, absent sentinels, repeated local
resolution, same-seed sharing, changed-seed replacement, switching back to a
still-live older seed, and independent per-kind cache entries. Equivalent
resource owners are compared by reference groups rather than heap addresses.
The 28 nonprocedural descriptors also exactly match their embedded TMJ
documents; the reports retain the source hashes.

Core tests additionally cover weak-reference expiration and the asymmetric
dimension adapter. Original resource destruction is not executed here.
Kinds outside `0..29` and `65535` are rejected by the typed API as unsupported;
that rejection is not a claim about original malformed-input behavior.

No production caller, `HomeWorld`, `SessionWorldOwner`, or browser CMake target
is changed. `repeat_border` names the resource property; it must not be
renamed to hidden/invisible. The camera bounds helper's `bounds_disabled`
field receives it because that is the observed camera branch.

## Region Component Lifetime Contract

The original entity component is component ID `11`; its map-resource field is
wire field `40`. The component's dense owner pool preserves insertion order.
Installing an already-live full identity leaves its existing component in place.
Deleting the exact live identity removes it by swap-with-last, so the first
component can change only when the first entry is removed. A stale-generation
delete does not remove the current occupant of that slot.

The first map used by the camera is the first live component-11 owner identity,
including an owner whose resource key is the absent sentinel `65535`. Resource
resolution is a separate step and must not skip that identity merely because
the descriptor is absent.

Each field-40 replacement clears the component-local strong resource before
installing the new kind/seed, even when the pair is unchanged. Resolution is
lazy after replacement. The weak per-kind cache may then return a live
same-seed descriptor, but it does not retain old descriptors. The region
component's full wire payload is decoded in this order: referenced entity
handle, resource kind as a varuint narrowed to `uint16_t`, seed as a varuint32,
then the trailing component flag byte. The kind sentinel is `65535`.

These lifecycle facts are static/decompiled and original-only runtime
observations from the unchanged component/reference paths. They do not claim
map asset loading or renderer ownership. The typed `MapResourcePool` in
`client/world/map_resource.*` encodes only the exact-identity, dense-order and
lazy-resource portions; the world decoder remains responsible for deciding
which live generation receives each packet record.
