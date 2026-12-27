# Isolated Replay And Comparison

Target: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
This is an implemented **function-subsystem** driver, not a completed browser
replay harness. It does not load the project server or use server-generated
values. Production client selection and the frozen original files are unchanged.

## Commands

```sh
npm run client:baseline -- --suite experience-boundaries --repeat 3 --out build/client/example-original
npm run client:diff -- --baseline build/client/example-original --candidate build/client/example-diagnostic --suite experience-boundaries --out build/client/example-diff
npm run client:diff -- --baseline build/client/example-original --candidate build/client/example-release --suite experience-boundaries --case experience-boundaries --out build/client/example-release-diff
npm run client:check-harness -- --suite mutations --out build/client/example-mutations
node --test tests/client/replay.test.mjs
```

All output directories must be new. Unknown options, unsupported suites, empty
selections, missing shards, incorrect hashes and fewer than three calibration
runs fail. `--help` describes each implemented interface. `diff` cannot generate
or update a baseline.

## Identity And Isolation

The original worker verifies the frozen Wasm and JS hashes before instantiation.
Only additional function exports are appended in an in-memory copy. Every other
section is compared byte-for-byte by SHA-256, including code and data. Neither
the original nor the diagnostic copy is written as a candidate. No constructors
or browser entry points run; every imported function throws immediately.

Each original repetition is a fresh Node process with fixed `TZ=UTC` and
`LANG=en_US.UTF-8`. The original has no usable host imports and therefore cannot
perform network, storage, drawing or other external calls. Child-process time,
stdout and stderr are bounded, and nonzero exit, overflow and incomplete event
consumption fail. This is not an OS network sandbox for arbitrary scripts.

The baseline signs the exact fixture, Node/V8/OS/architecture environment,
original/JS identity, comparison version and driver source hashes. Every original
run has a separate hash. A changed environment, input or driver invalidates the
baseline instead of silently regenerating it. The comparison controller alone
reads the original runs. The candidate process receives only the input fixture
and its own build path, never original observations.

## Fixture And Observation Contract

`tools/client/recovery/fixture-schema.json` describes the in-memory fixture.
`validateFixture` additionally checks signed-i64 ranges, safe integers,
contiguous event sequence, monotone logical time/frame, unique shards, and exact
per-shard event counts. The stored form separates `manifest.json` and
`events.ndjson`; the manifest adds `eventsSha256` and `fixtureSha256`.

`experienceFixture()` deterministically constructs 822 events:

| Shard | Events | Scope |
| --- | ---: | --- |
| `boundaries` | 796 | Reset plus update for each of the 398 XP boundary inputs |
| `sequences` | 11 | Nonzero initial state, increments, decrements and unchanged totals |
| `limits` | 15 | Negative and extreme signed-i64 inputs, maximum and decreasing level |

The boundary input formula is an external stimulus-selection algorithm, not an
expected-output table. The actual original function calculates every expected
state. No candidate-generated values are used to construct expectations.

Every event is followed by the original's total XP (signed-i64 decimal string),
displayed level (u32) and remainder (signed-i64 decimal string). Observations
retain source event sequence, integer logical microseconds, frame, phase and
the original obligation key ending in `/func/2544`.

`compareEvents` performs ordered, presence-sensitive comparisons. It reports
expected/observed/compared counts, mismatches, missing and extra observations,
per-layer counts and the earliest differing field with both complete events and
the last equal point. No reordering or ignored fields are permitted. A failed
candidate comparison also retains a shortest event prefix for investigation;
the prefix is not accepted as full-fixture coverage.

Signed evidence accepts JSON primitives, plain objects, dense arrays and safe
integer numbers only. Negative zero, fractions, unsafe integers, NaN and
infinities are rejected before hashing or writing, rather than coerced by JSON.
Floating-point observations must use exact typed bit strings such as
`{"f64le":"0000000000000080"}` for negative zero; i64 values use decimal strings.
The comparator version changes when this serialization contract changes.

`compareRgba` performs exact byte comparisons at original dimensions, reports
the first changed channel and integer pixel metrics, and never grants a visual
exception. This function subsystem does not generate browser images. The
separate [original browser probe](browser-probe.md) records an actual original
login canvas, but remains blocked and does not constitute replay calibration.

## Comparator Tests Versus Original Evidence

The `mutations` command separately reports:

- Nineteen independent synthetic observation mutations covering state, cursor,
  connection, bytes, send frame, storage, release, hit, focus, drawing, layer
  order, pixel, blink, glyph, dispatch, random read and coverage metadata.
- Missing and extra observation cases, with a specified first difference.
- Ten rejected fixture/baseline mutations: wrong build, empty inputs, missing
  shard, event gap, extra field, missing original repetition, changed driver,
  changed environment, wrong role and unstable baseline.
- A separate, unmodified **actual original** three-run negative control over
  all 822 supported function events.

Synthetic mutation records test the comparison machinery. They are not
observations of an original sparse field, UI, network session or rendering
path, and cannot close those obligations. The original negative control does
not validate the synthetic mutation scenarios' game semantics.

## Acceptance Status

| Task | Result | Remaining Conditions |
| --- | --- | --- |
| H1 | Blocked as a complete task | Original JS login cold start is observed separately; archived entry HTML, full browser scheduling and offline request fixtures remain |
| H2 | Partial | Isolated XP function and exact typed comparison work; memory write order, aliases, full host/HTTP/WS and original-export comparison remain |
| H3 | Blocked | Original login command buffers/RGBA are captured separately; complete layers, input routing and login/map/interaction O/O calibration remain |
| H4 | Blocked as a complete task | Comparator self-tests work; original browser mutations and prerequisite H3/A3 completion remain |

The three final XP fields alone do not prove all side effects or whole-client
P1 acceptance. No task is signed as `accepted` by this document. The separate
browser probe does not establish a map, real pointer input or visual E/V claim.
