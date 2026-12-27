# Original Inventory And Coverage

The inventory is an evidence tool, not a rebuilt client. It reads an explicitly
selected immutable archive. It does not import production protocol constants,
read server source, read plan documents, download resources, or write original
artifacts.

## Commands

```sh
npm run client:inventory -- --build 52618cae --out reports/local/client/original-inventory
npm run client:coverage -- --scope all --stage inventory --inventory reports/local/client/original-inventory --out reports/local/client/original-coverage
npm run client:coverage -- --scope all --stage release --out reports/local/client/release-coverage
node --test tests/client/inventory.test.mjs
node tools/client/recovery/value-flow.mjs --build 52618cae --functions all --out reports/local/client/value-flow
node --test tests/client/value-flow.test.mjs
```

Every output leaf directory must be new. `--help` lists supported arguments;
unknown, repeated, missing and invalid options fail. Direct equivalents use
`node tools/client/recovery/inventory.mjs` and `coverage.mjs`.

## Provenance And Output

`identity.json` records full build and archive manifest identities, original
Wasm/JS hashes, independently verified resource identities, selected integration
host-chain file hashes, repository state, Node/WABT/compiler versions and exact
WABT section output. The integration inventory is explicitly separate from
original behavior. Missing optional compiler tools are reported, never replaced
by an assumed version. The command requires an available WABT `wasm-objdump`;
its section counts and byte ranges must agree with the independent parser.
Browser execution identity belongs to replay reports, not static inventory.

For build `52618cae`, the inventory also writes `startup-audit.json` and
exactly one `identity.integration.evidence` reference. It records the audit
schema, build, scope, size, digest and the existing original JS obligation
key. `client:coverage --inventory` rederives the entire audit using the
current sources and environment. Missing, duplicate, altered or relocated
references, forged reports and escaping symlinks are rejected, even when
artifact hashes are recomputed. This is project integration evidence, not
an O/R comparison or a new original obligation. Host discovery remains
incomplete. Other builds have an explicit empty evidence list rather than
silently inheriting this frozen build's audit.

`manifest.json` follows
`tools/client/recovery/inventory-schema.json`. Counts are computed from decoded
binary structures, not copied from documentation. WebAssembly engine imports
and exports independently cross-check the parser.

`wasm.json` includes signatures, all imported/internal functions, body SHA-256
and byte ranges, direct callers/callees, exports, memory/global/table limits,
all initial table slots including null slots, each initial write, active/passive
element segments, all data segments, indirect call sites and typed signature
upper bounds. A signature-compatible target is not a proven feasible target.
Wasm table mutation instructions are indexed separately; the absence of such an
instruction says nothing about host-side table mutation.

Large tables use NDJSON: `instructions`, `controls`, `blocks`, `branches`,
`memoryAccesses`, and `localAccesses`. Instructions use lossless tuples
`[functionOffset, byteLength, opcode, immediate]`; one line corresponds to one
function. Floating constants retain raw bits and i64 constants retain decimal
strings. Absolute instruction offsets are `function.fileOffset + functionOffset`.
All body bytes after local declarations are assigned to exactly one decoded
instruction and one basic block. Structured control graphs preserve both
conditional edges, every numeric `br_table` entry and its default, loop/backward
targets, returns and explicit traps. Select operations are separate obligations.

The nine category NDJSON files contain stable original keys, static origin,
`listed` semantic state and independent unknown reachability. Structural
function enumeration is complete; semantic control, dispatch, storage, host,
wire, visual, interaction and resource discovery is not complete. Discovery
gap rows cannot be removed or relabeled as inapplicable.

## Stack And Local Value Flow

`value-flow.mjs` adds a separate, executable intraprocedural def-use analysis.
It reads the same hash-verified original archive, not a protocol or server
implementation. It does not change `wasm-inventory.mjs` or invalidate existing
structural inventory artifacts. `--functions` selects `all` internal functions
or an explicit comma-separated list; unselected and budget-unresolved function
denominators stay visible. An unresolved function has no partial graph and is
never counted as analyzed. Unknown opcodes produce explicit unresolved records;
inconsistent stack/control invariants abort the report.

The analyzer validates structured operand-stack shapes, models block/loop
parameters and multi-value results, preserves the stack prefix on branches,
transfers label arguments, and distinguishes `br_if` fallthrough, every
`br_table` label/default, returns, tail calls and explicit traps. Structural
reachability excludes instructions after unconditional exits; it deliberately
does not remove either arm of a condition using observed or assumed values.

Reachable instructions receive stable function-local result IDs. Local reads
link to their reaching definitions; differing predecessor values create phi
nodes, including loop-carried cycles. Single-source and self-plus-single-source
phis may be collapsed. The bounded compaction pass can leave redundant phis
but never drops a differing source. This is a dependency graph, not symbolic
execution or a proof that a path is feasible.

`flow.ndjson` has one function record per selected original function:

- `values`: `[kind, owner, resultSlot]`, with `valueKinds` naming parameter,
  zero-initialized local, instruction result and phi records.
- `operations`: `[functionOffset, opcode, inputs, outputs, immediate]`.
  Inputs are in Wasm operand order; `call_indirect` includes the table selector
  after its declared arguments. Call results are explicit opaque definitions.
- `phis`: `[valueId, blockIndex, stack0OrLocal1, slot, [[edgeIndex,valueId],...]]`.
  Only structurally reachable predecessors contribute. Duplicate branch-table
  edges remain distinct edges.
- `uses[valueId]`: reverse operation/phi operand references. Direct branch and
  exit argument lists also appear on `edges`.
- `blocks` and `edges`: original-relative instruction boundaries, structural
  reachability, branch stack base/arity and explicit transferred arguments.
- `boundaries`: original operation IDs for calls, indirect calls, memory,
  globals, tables and bulk-memory/table operations.

`sourceValues` follows one dependency step. `traceValue` walks cyclic graphs
iteratively and, by default, stops at loads, call results and global/table
reads. Its `complete` means the requested graph traversal fit its budget, not
that an opaque frontier's semantics were resolved. Load address operands remain
available for explicit pointer-chain queries. Numeric/select dependencies are
conservative; no memory load is silently equated to a preceding store.

`identity.json` binds original Wasm/JS/archive hashes, generator hashes, selected
functions, budgets and Node/V8 environment. `summary.json` records the original
function/instruction denominators, all selected/analyzed/unresolved counts,
boundary counts, timing, peak RSS and a streaming digest of `flow.ndjson`.
Functions are emitted sequentially; the tool does not accumulate all graphs in
memory or duplicate the full structural inventory. Defaults cap a function at
2,000,000 values and 1,000,000 lazy local phis; `--max-values` and
`--max-local-phis` can lower or explicitly raise those bounds.

All current decoder opcodes have stack effects, including bulk operations and
tail calls. This does not recover reaching memory writes, allocation identity,
object lifetimes, interprocedural return/side-effect summaries, host state,
feasible indirect targets or cross-function aliases. Each function repeats
those open boundaries; semantic acceptance and alias closure remain false.

## Behavior Cards

Use a separate `world.client-behavior-cards/1` JSON document with `cards` and
optional `candidateSymbols` arrays. Select it with `--cards`; the default is
`docs/client/recovery/inventory-cards.json` when present. No empty accepted
registry is shipped.

Cards are linked by original `id` and require `build`, `owner`, `status`,
`reachability`, `gaps`, `dependencies`, `originalSha256`, and `originSha256`.
Traced cards add `origin`, `contract`, `effects`, and `edges` (or an explicit
`noEdgesProof`). Facts establishing a contract must be static or observed.
Implemented cards add source `path`, `symbol` and `sha256`; compared cards add
witnesses with case/command/environment, assertion and comparison counts,
test/report file identities and positive/negative/boundary declarations.
Comparison witnesses additionally identify the hashed candidate execution file.
The validator reads actual `florr.client-comparison/1` O/R reports and their
candidate observations: build, original, environment, candidate identity,
case, obligation, complete nonempty counts and zero differences must agree.
An original-only baseline or a hand-written `passed` flag does not establish a
comparison. All counts must be safe nonnegative integers (successful witness
assertion and comparison counts must be positive), the witness comparison count
must equal the report count, and candidate identity must contain a real SHA-256
distinct from the original module.

State history begins at `listed` and records evidence for each allowed
transition. A `previousStatus` cannot replace that history for promoted states
and must agree with its final transition when supplied. Acceptance requires a distinct reviewer, no gaps, known
reachability, positive/negative/boundary evidence, a full-client witness for
naturally reachable paths, and a complete independent proof for unreachable
paths. Diagnostic and release comparison evidence are both required. A status
assertion cannot manufacture missing evidence. Acceptance also requires a hashed
independent review document identifying the reviewer and exact original keys,
attesting contract, branches, consumers, effects, source and evidence review.
Discovery-gap rows cannot be promoted beyond listed/blocked/reopened.

Review files are JSON with schema `world.client-independent-review/1`; unreachable
proofs use `world.client-unreachable-proof/1`. Both contain `build`,
`originalSha256`, unique `originalIds`, `subjectSha256`, and `attestations`.
`subjectSha256` is produced by exported `behaviorEvidenceDigest(card)` and binds
the original identities, contract, effects, edges, reachability, dependencies,
owner, state history, implementation and witnesses. Reviews additionally contain `reviewer` and the
exact `unreachableProof` file reference when applicable. Review attestations are
`contractComplete`, `allBranches`, `allConsumers`, `allEffects`, `sourceReviewed`
and `evidenceReviewed`. Proof attestations are `allEntrypoints`,
`allDispatchTargets`, `allHostMutations`, `blockEquivalence` and
`counterexampleSearch`. Every required value must be boolean `true`; fields on
the file reference itself do not establish any attestation. Changed file
digests reopen cards; matching digests with malformed or unbound content fail.

Source, original, test, report or dependency digest drift reopens affected cards
transitively. Missing paths, missing dependency/edge targets, duplicate IDs,
unknown IDs and unsupported applicability states fail. `candidateSymbols`
provides reverse source-to-original accounting and must itself be independently
audited; declarations alone do not prove whole-source completeness.
All file references use canonical workspace-relative forward-slash paths;
dot aliases, traversal and escaping symlinks fail. Both declared and resolved
candidate paths reject `reference/`, and candidate implementation/symbol files
cannot be exact byte copies of the selected original Wasm or JS.

Supplying `--inventory` rechecks every artifact digest and rederives every
category's exact content from the original. Removing a row, duplicating a key,
altering a field, changing a generator, changing the build or changing a file
is rejected even if a report's count was also edited. The project host-chain
list and the bounded startup audit are checked separately from the original
denominator. The exported `verifyInventory()` API is asynchronous and must
be awaited so the startup audit verification cannot be omitted.

## Current Boundary

This establishes a reproducible structural inventory, executable cross-block
stack/local value flow and fail-closed coverage foundation. It does not finish
semantic inventory, whole-program pointer/alias provenance, heap/stack
ownership, JS selector/event analysis, message and field discovery,
render/input discovery or behavior sign-off. All current entries remain
`listed`; no behavior is accepted. Release coverage therefore exits nonzero.
Absence of a caller or observation is never treated as dead code.

Full dumps are large and remain in ignored local report directories. The
tracked summary is an observation with a reproduction command, not a substitute
for the dump. Re-run after tool changes and preserve previous report directories.

The full-function value-flow observation is recorded in
[`value-flow-observation.json`](value-flow-observation.json). The final report
analyzed all 7,572 internal functions and all 2,373,772 instructions with no
unresolved function. Independent review by `/root` checked control-stack,
branch-argument, lazy-local-cycle and phi-compaction behavior and found no
blocking issue. That review covers static structured value flow only, not
whole-program aliases, semantic acceptance or feasible paths.

The tool verifies artifact integrity and required review attestations, not the
truth of a human semantic argument. Independent review of contract completeness,
candidate symbol enumeration and every claimed effect remains mandatory. The
release gate is deliberately closed while any semantic denominator is incomplete.

## Latest Verification

The December 27, 2026 post-review run is summarized in
[`inventory-observation.json`](inventory-observation.json). The local reports are
`reports/local/client/inventory-post-review-20261227`,
`reports/local/client/coverage-post-review-20261227`, and
`reports/local/client/coverage-release-refusal-post-review-20261227`.
The frozen archive verifier accepted all 289 files and the original Wasm/JS
hashes remained unchanged. Inventory coverage rederived all artifacts and the
current startup audit; release coverage exited with code 1 as required.

The nine structural totals are functions 7,934; control 990,557; dispatch 26,571;
storage 404,239; host 413; wire 1; visual 1; interaction 1; assets 290.
The wire/visual/interaction rows are discovery-gap sentinels, not semantic
denominators. Accepted remains 0 and release readiness remains false.
The focused inventory, host AST and integration-evidence tests passed all 14
tests; the final inventory test run also exercised signed JSON attestations,
strict counts/history, path aliases and exact-original-copy rejection.

The independently regenerated host AST supplement contains 49,676 nodes,
1,120 functions, 140 numeric selectors, 87 event sites and 423 direct
memory-access records. Its syntax completeness does not promote any semantic
coverage. The inventory identity binds the 1,297,802-byte startup audit
with SHA-256 `90eb381d821bbce70d95dabb5eb032676239319b12dff848b4794a47eb0aa05a`.
