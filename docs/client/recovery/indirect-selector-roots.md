# Finite Selector Roots

This static record explains the four finite ranges in
[indirect-selectors.md](indirect-selectors.md). The exact original bodies,
source byte spans, initial table entries, signatures, caller lists and capture
instructions are bound in [indirect-selector-roots.json](indirect-selector-roots.json).
It adds no finite sites, accepted behavior or observed indirect calls.

The source was independently disassembled with WABT 1.0.42 from the current
frozen `reference/52618cae/client.wasm`, not from an older archived WAT file:

```sh
wasm2wat reference/52618cae/client.wasm
node --test tests/client/indirect-selectors.test.mjs tests/client/value-flow.test.mjs tests/client/inventory.test.mjs
```

Offsets below are measured from each original function body, including its
local declarations. `pN` means the original zero-based parameter.
`U32` and `U8` mean capture-time little-endian loads, not current rereads.
All expressions use Wasm i32 wrapping semantics.

## Parameter-Owned Queue Predicate

At `f646 +1560`, local 4 holds a phi of constants assigned at `+1489`,
`+1515` and `+1523`. The branch table at `+1507` dispatches on `p1 - 3`:

| Local Input Condition | Initial Slot | Original Target | Type |
| --- | --- | --- | --- |
| `p1 == 3` | 1367 | f3018 | `(i32, i32) -> i32` |
| `p1 == 4` | 1366 | f3020 | `(i32, i32) -> i32` |
| `p1 == 6` | 1365 | f3021 | `(i32, i32) -> i32` |

Other values bypass this invocation's queue walk. This says nothing about
recursive invocations: f646 also has direct calls to itself.

The first argument is a temporary payload at `local7 + 8` on the original
64-byte stack frame. Its word at `+0` is 512, word at `+8` comes from
`U32(p0 + 4)`, and byte at `+12` is the low byte of `p1`. The second argument is
the current list node, starting at `U32(4611624)` and following `node + 72`.
A nonzero pointer at `U32(6563512)` with its low flag bit set bypasses this
block; a null queue head bypasses its loop. Earlier event-specific branches
can also return before reaching it.

The target bodies return zero only when the node's type word is 512, its
`+8` word matches the incoming payload's `+8` word, and its `+12` byte matches
3 for f3018, 4 for f3020, or either 5 or 6 for f3021. Otherwise they return one,
assuming the loads do not trap. The caller's zero-result branch unlinks the
node. The payload, predicates, unlinking and original window/video diagnostics
support a window-event queue-maintenance role; the original symbol name and
allocation/lifetime ownership remain unknown.

## Captured-Byte Conversion Pair

Both f814 sites share one captured byte:

```text
map     = U32(p0 + 52)       // +52
encoded = U32(map + 12)      // +273
mode    = U8(encoded)        // +278
```

`+515` compares that byte with 2. Two selects at `+518` and `+529` assign
locals 12 and 13. Neither local is subsequently reassigned.

| Site | Captured Byte Condition | Initial Slot | Original Target |
| --- | --- | --- | --- |
| f814 +728 | `mode == 2` | 1436 | f3245 |
| f814 +728 | `mode != 2` | 1435 | f3246 |
| f814 +847 | `mode == 2` | 1434 | f3247 |
| f814 +847 | `mode != 2` | 1435 | f3246 |

All targets have `(i32, i32, i32, i32, i32) -> i32`. The operand order is
destination, encoded source cursor, nonzero run length, captured encoded-data
pointer, and the format pointer loaded from `p0 + 4`.

The entry flags require bit 1 set and bit 0 clear. The captured map's byte
at `+69` must have bit 5 clear, and the size/allocation path must succeed.
Each call additionally requires its own nonzero run header. The first phase
can terminate the operation before the second phase. These are necessary
source guards, not a full feasibility predicate.

The f3245 loop reads two source bytes per item and returns `count << 1`.
The f3246 and f3247 loops read four source bytes and return `count << 2`;
f3247 has a distinct packed-channel calculation. All three write four
destination bytes per item and use additional format fields and memory tables.
This supports an encoded-run/pixel-conversion role, not complete conversion
semantics. The byte remains an opaque memory input even though both select
arms give a finite selector bound.

## Format-Width Fill Dispatch

At `f1786 +327`, the format pointer is captured as `U32(p0 + 4)` at `+108`;
`U8(format + 9)` at `+214` determines the row writer. The branch table at
`+222` dispatches on that byte minus one:

| Byte Width | Initial Slot | Original Target | Caller Color |
| --- | --- | --- | --- |
| 1 | 1431 | f3250 | `x \| (x << 16)`, `x = p1 \| (p1 << 8)` |
| 2 | 1429 | f3252 | `p1 \| (p1 << 16)` |
| 3 | 1428 | f3253 | Unchanged |
| 4 | 1430 | f3251 | Unchanged |

All four signatures are `(i32, i32, i32, i32, i32) -> ()`. The arguments are:

```text
pixels + pitch * clipY + byteWidth * clipX
pitch
selected color
clipWidth
clipHeight
```

These values come from the `p0` fields recorded in the JSON. The target loops
write one, two, three or four bytes per pixel respectively. They advance each
row by the supplied pitch; the one- and two-byte variants also use grouped
stores with the caller's shift/OR-expanded color. No unproved width mask on
the incoming color is assumed.

The call requires nonzero `p0`, nonzero width/height/pixel-pointer fields,
positive signed clip dimensions, and a captured bit-depth byte above 7.
The lower-bit-depth path exits through a bulk fill or a surface-format error.
Unsupported byte widths call the original error helper and leave before the
indirect site. Embedded `SDL_FillRect` and `SDL_FillRects` diagnostics support
the surface-fill role without recovering its original source symbol.

## Remaining Boundary

There are 11 site/slot alternatives but only 10 distinct slots and targets,
because f814 shares slot 1435. All initial signatures match. None of this
proves an actual call, feasible path, complete native helper contract,
candidate equivalence, pointer lifetime, or later table contents.

The three source functions have exact syntactic direct callers in the JSON;
the table targets have no direct callers in the binary inventory. The latter
is expected for this static representation and is not unreachability proof.
Original C/C++ ownership names and the remaining 8,265 unresolved selector
sites remain open. A2 and A3 are not closed.
