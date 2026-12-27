# Indirect Selector Provenance

```sh
node tools/client/recovery/indirect-selectors.mjs --build 52618cae --out reports/local/client/indirect-selectors
node --test tests/client/indirect-selectors.test.mjs
```

This is a separate original-bound static supplement. It does not change the
binary inventory generator, its nine category files, the original archive,
candidate runtime or shared replay drivers. It reuses the current per-function
stack/local value-flow graph and independently enumerates every original
`call_indirect` and `return_call_indirect` site. Empty denominators, changed
identities, invalid graph invariants and missing sites fail. Output directories
must be new; `--help` lists all supported arguments.

## Value Contract

The last input of each indirect-call operation is its table selector.
`selectorValue` is that function-local value ID. Constants, local-zero values,
local copies, exact integer operations, selects and phi inputs can contribute
finite unsigned bit-pattern alternatives. i32 alternatives are JSON numbers;
i64 intermediate alternatives are decimal strings. Signed/unsigned comparisons,
wrapping arithmetic, division/remainder, masked shifts, rotations, counts and
integer width/sign extensions preserve Wasm semantics. Division by zero and
signed division overflow are recorded separately as expression traps.
Tests compare all supported transfer opcodes with the independent WebAssembly
engine, including integer boundary and deterministic generated inputs.

Both arms of an unknown select condition remain in the finite range.
Its condition can remain opaque without making that range incomplete when both
arms are bounded. A known condition selects its corresponding value range.
Select operands are eagerly evaluated: an unconditional trapping discarded arm
still prevents a selector result. Phi nodes union all structurally reachable
predecessors, without claiming any path is feasible. Cyclic provenance is
explicitly unknown, even if a separate entry arm contributes finite alternatives.
The analyzer does not solve loop invariants or eliminate correlated alternatives.

`selector.complete` means the finite result set bounds the selector expression
on executions that reach it. It does not mean its listed values are all
reachable, that every dependency has semantics, or that the indirect call has
been observed. When false, listed values come only from resolved structural
arms and are not an exhaustive selector bound.

Loads stop at an `opaque-memory-load` frontier, not at the load's address value.
Globals, table reads, call results and unsupported integer sources also remain
opaque. Parameters retain their unknown frontier. Missing type information
inside an unresolved cycle is `unresolved-merge-type`, not a noninteger claim.
Unknown records identify the function-local value and, for operations, original
function offset and opcode. No memory contents, reaching writes, function
returns, host state or server implementation are substituted.

## Initial Table Contract

Each resolved i32 bit pattern is an unsigned table index. The report joins
it with the original initial element table and records slot, function target,
target type and full structural signature. Equal signatures match even when
their type indices differ. Initial outcomes are:

- `signature-compatible-target`
- `signature-mismatch-trap`
- `null-trap`
- `out-of-bounds-trap`
- `opaque-imported-table`

An out-of-bounds index is out of the initial declared table, not proof that
the same runtime index traps after growth. Unwritten imported slots remain
opaque. For an imported table, the declared minimum is only a lower bound:
indices above it retain unknown initial bounds unless they also exceed a
declared maximum. A regression test supplies an eight-slot host table to a
four-slot-minimum import and successfully invokes slot five in the real engine.
All sites explicitly retain `initialTableOnly: true`,
`feasibleTargetsComplete: false` and unresolved runtime table mutation.
The absence of Wasm table-write instructions does not rule out JS-side writes.

## Bounds And Artifacts

`sites.ndjson` has one row per original site, with its stable original key,
absolute and function-relative offsets, call type and signature, selector
result, initial table outcomes and unresolved boundaries.
Structurally unreachable operations remain rows without an evaluated selector;
this is not a semantic unreachability proof. A flow budget failure likewise
keeps every affected original site as `flow-unresolved`.

Defaults bound each selector traversal at 10,000 values, depth 256, 64 distinct
alternatives per value and 4,096 operand combinations per operation. The CLI
exposes `--max-values`, `--max-depth`, `--max-alternatives` and
`--max-combinations`. Depth cannot exceed 1,024. Hitting a bound produces an
explicit unknown reason, never a truncated complete set. Per-function graph
budgets are separately exposed as `--max-flow-values` and
`--max-flow-local-phis`, defaulting to the existing 2,000,000-value and
1,000,000-local-phi bounds.

Only functions containing indirect calls are analyzed. Function graphs are
discarded sequentially, and operation/slot lookup maps avoid repeated scans.
The writer streams site rows, counts every denominator item, and hashes the
exact NDJSON bytes. `identity.json` binds original Wasm/JS/archive hashes,
all four generator source hashes, budgets and Node/V8 environment.
`summary.json` records statuses, initial outcomes, unknown-reason site counts,
artifact identity, elapsed time and peak RSS. Unknown-reason counts overlap.
Timing and peak RSS are observations, not a comparative performance result.

## Current Observation

The frozen build has 8,269 original sites in 3,481 functions. Four sites have
finite structural selector ranges:

| Original Function And Offset | Initial Slot Alternatives |
| --- | --- |
| 646 + 1560 | 1365, 1366, 1367 |
| 814 + 728 | 1435, 1436 |
| 814 + 847 | 1434, 1435 |
| 1786 + 327 | 1428, 1429, 1430, 1431 |

The remaining 8,265 sites are unresolved. Including partial arms, there are
23 listed slot alternatives: 11 on complete finite ranges and 12 on unresolved
partial ranges. They classify as 22 initial signature-compatible targets and one
initial null-slot trap. This is not a count of distinct functions or feasible
edges. No behavior is accepted and runtime/feasible target completeness stays
false. The reproducible observation and final artifact identities are recorded
in `indirect-selectors-observation.json`.

The next main boundary is the 8,239 site records that reach opaque memory loads.
Closing any such family requires allocation/pointer provenance, reaching
table-selector writes and alias/lifetime evidence, plus host table mutations.
Finite selector analysis alone cannot close A2 or the dispatch denominator.
