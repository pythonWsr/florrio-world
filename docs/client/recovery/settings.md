# Bounded Settings Module

This module is an independently compiled subsystem of frozen client build
`52618caec8c835bda88ce34c17aa6214ef3f7f84`, not a complete Settings screen or a
replacement client. It does not add DOM controls or new graphics to the original
client.

## Implemented Domain

`client/ui/settings.cpp` maintains three boolean fields: Equip drops (3),
Receive squad invites (8), and Hide other petals (11). Its explicit reset
fixture starts with values 1, 1, and 0 respectively. This is a bounded
parsed-profile fixture, not the complete original constructor/profile parser.

Page 1 and a float32 alpha whose double promotion does not compare below 0.9
enable input. This deliberately preserves the original unordered-NaN behavior
of `!(alpha < 0.9)`, rather than substituting `alpha >= 0.9`. The page identifier
retains its full 32-bit width and unsupported field IDs cannot wrap to a
supported field.
The alpha update follows the original f3969 double-precision `expm1` expression,
then stores float32. The account-data, profile-ready and initialized flags guard
serialization; initialization additionally guards field changes. Changes set
per-field and aggregate dirty bytes. A flush emits all dirty supported fields
in ascending order in one command-43 sparse-boolean payload, clears the dirty
bytes and appends to a bounded 16-entry queue. Queue removal is separate.

The standalone exports use the `settings_` prefix. Explicit fixture setters are
`settings_reset`, `settings_readiness`, `settings_sequence` and `settings_page`;
`settings_advance` updates alpha and `settings_alpha_step` exposes the pure
formula. Pointer press, move and release feed the bounded input adapter.
`settings_flush`, `settings_queue_count`, `settings_queue_read` and
`settings_queue_pop` expose the command queue. Queue overflow traps; the module
does not implement network backpressure, reliable transport or reconnect.

`client/input/settings_input.cpp` uses three fixed 25-by-25 rectangles centered
at (45,247), (45,279), and (45,310). These are **explicit fixture geometries
around naturally successful click points**, not independently recovered native
row bounds. A press followed by a release on the same enabled row toggles it;
a release outside that row does not. Global native input registration,
generation counters, focus, keyboard navigation, all other Settings fields,
storage persistence and rendering remain outside this adapter.

`client/input/rectangle.cpp` constructs affine rectangle corners and tests
inclusive convex boundaries. The accepted comparison domain is the five
declared finite, invertible affine images of the original 25-by-25 checkbox
rectangle. Arbitrary paths, degenerate transforms, nonfinite coordinates,
clipping and the complete original f949 hit-testing domain are not accepted.
Separate direct original-function negative regressions cover zero-area,
collinear, negative-orientation, signed-zero and nonfinite transforms without
promoting those cases into a complete accepted geometry domain.

## Original Evidence

The source identities are:

- Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JS SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Normalized WAT SHA-256:
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`,
  retained in `reports/local/client-update-52618cae/wasm-inspection.json`.

The WAT evidence separates the relevant mechanisms:

| Original Function | Evidence |
| --- | --- |
| f3969 | Page comparison, Settings alpha update, and the page/alpha argument passed to the interaction gate. |
| f2224 | Bound checkbox value and a 25-by-25 f418 path; native activation also uses generation/state fields not restored by this adapter. |
| f2421 | Profile/account/initialization/dirty guards; field values and dirty bytes; grouped command-43 serialization and dirty clearing. |
| f418 / f471 / f949 | Rectangle path construction, cached path preparation and original path hit testing. |
| f1925 | Native input-frame generation and reverse registry traversal; not restored here. |

The f2421 value/dirty pairs are 6245024/6245025 (Equip drops),
6245046/6245047 (Receive squad invites), and 6245052/6245053 (Hide other
petals). Aggregate dirty is 6245082; initialized is 6245084. The inline dirty
write in f2224 is not treated as proof of the aggregate dirty address.

The natural original-browser run
`build/client/browser-derived-settings-native-drained/` obtains profile
readiness from labelled, synthetic parser-domain network responses and drives
trusted mouse/keyboard input without memory writes or direct callback calls.
`build/client/browser-settings-native-drained-chain-2/report.json` verifies six
requests, the three fields in both directions, and no extra request after
blank clicks, close/reopen or drag-out release. See `browser-probe.md` for the
exact environment, cache-domain distinctions and preserved unstable native
counterexample. This evidence is original-only; it does not run the candidate.

The geometry probe is a different, explicitly isolated fixture. It appends
function exports to the original Wasm while preserving every other section,
prepares geometry inputs externally and invokes f418/f471/f949. The functions
perform zero host calls. Three repeated observations must agree. Candidate
corners and every declared hit result are compared exactly across five
matrices and more than 300 points. The comparison rejects missing cases or
probes, altered coordinates, invalid hit values, host calls and changed
instrumentation/driver provenance.

The alpha regression evaluates the source-derived f3969 expression with direct
calls to the unchanged original f392 (`expm1`) and f388 (`nextafter`). It checks
544 open/closed combinations across signed zero, subnormals, gate boundaries,
negative time, NaN and infinities. This is an externally evaluated expression,
not a call to the full original frame function. Non-NaN results are bit-exact;
NaN payload identity is not accepted. The negative geometry probe directly
checks original f418/f471/f949 for 22 transforms and six points each, retaining
float32 bit strings so evidence serialization cannot coerce NaN to null.

The geometry-review bounded machine evidence is
`build/client/settings-geometry-review-evidence-20261227/manifest.json`, SHA-256
`9cf823325623f1946f40aa71887edfaa2683f1cee48c053fd5969d68970480b3`.
It retains three identical original observations from independent Node
processes and binds `build/client/geometry-review-diagnostic-20261227`
Wasm `3b2a0cb2c100cedd7e744dd3c1828eb35a5337776dffed7614e02d30d1bfce3b` and
`build/client/geometry-review-release-20261227`
release Wasm
`459221be20dfe25bf461b172d050560e02c92bd6fe6768c7c13964892b2405cf`.
Each configuration has five rectangles/405 exact accepted-domain probes,
22 negative geometry cases/132 direct original comparisons, 544 alpha
expression cases and three fixed input rows. `semanticAcceptance` and
`naturalCandidateEntry` remain false. The earlier pre-review and
`settings-post-review-evidence-20261227` artifacts are retained for audit
history only, bound to their respective older candidate binaries.

The matching natural-entry preflights are recorded separately in
`build/client/settings-natural-entry-geometry-review-20261227/`. Both remain
blocked with 44 missing host-referenced exports, including startup exports
`ug` and `Bg`. They revalidate the one natural original sample and do not
invoke a candidate. See `settings-natural-entry.md` for their identities,
static-contract boundary and remaining O/O and O/R evidence.

## Reproduce

```sh
node --test tests/client/settings.test.mjs
node --test tests/client/browser-recovery.test.mjs tests/client/replay.test.mjs
node tools/client/recovery/build.mjs --config diagnostic \
  --out build/client/settings-diagnostic-new
node tools/client/recovery/settings-input-probe.mjs \
  --candidate build/client/settings-diagnostic-new
```

Build output directories must be new. The focused Settings test builds both
diagnostic and release configurations, checks individual/grouped command
bytes, sequence 127/128, dirty and readiness gates, input edges, drag-out,
queue read bounds, no duplicate flush, NaN alpha, identifier width, direct
negative geometry and mutated/invalid geometry evidence. Queue regressions
cover uint32 sequence wrap, head/tail wrap, overflow before mutation, retry
after draining, canceled presses and toggling back before a flush. The bounded
queue is intentionally not claimed equivalent to the original growing queue.
It imports no plan files and does not use the project server as an oracle.

## Remaining Acceptance

These exports are explicit subsystem entry points, not the natural candidate
JS startup, frame dispatcher, native Settings renderer, original input
registry or storage path. Full browser candidate/original replay and P4
acceptance remain open. The bounded comparisons must not be used to mark the
complete Settings workflow, H/B coverage, or a visual-equivalence grade as
accepted.
