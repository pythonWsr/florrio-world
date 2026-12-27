# Settings Natural-Entry Preflight

`settings-natural-entry.mjs` is an explicit refusal boundary, not an O/R
comparison. It reads the frozen original JavaScript and Wasm, validates the
actual candidate binary against its manifest and current source inputs, and
optionally revalidates a retained natural original Settings sample. It never
launches a browser, invokes candidate code, changes original memory, or calls
the candidate's `settings_*` fixture exports.

## Observed Contract

The frozen JavaScript has 50 syntactic Wasm references covering 49 distinct
original exports. The current diagnostic and release candidates expose only
five of these with matching kinds: `Nf`, `Of`, `Pf`, `Qf`, and `yg`. Their
other Settings exports are explicit subsystem fixtures, not replacements for
the original entry points.

There is a specific startup blocker beyond the incomplete export surface.
Original `jd` conditionally calls `ji`. At byte offset 34195, `ji` obtains
`k._main`, allocates its arguments using `Ga`, and invokes main. The unchanged
wrappers bind `k._main` to Wasm export `ug`, and `Ga`/`k.stackAlloc` to `Bg`.
Both exports are absent from both current candidate binaries. The report
retains the exact source ranges and hashes. This is static startup-contract
evidence, not an observation of candidate execution. Other missing exports
can be lazy or environment-dependent; the report does not claim when each
would execute.

The optional original sample must be the 230-frame
`settings-adjacent-reopen` scenario in the declared `native-drained` cache
domain. Its original/browser/driver/host/instrumentation identities, native
input trust, parser readiness, six command-43 changes, no-op intervals,
checkpoint states and pixel hashes are revalidated. One original Settings
sample is not same-scenario original O/O calibration and cannot establish
candidate equivalence.

## Reproduce

```sh
node tools/client/recovery/settings-natural-entry.mjs \
  --candidate build/client/geometry-review-diagnostic-20261227 \
  --sample build/client/browser-derived-settings-native-drained \
  --out build/client/settings-natural-entry-diagnostic-new
node tools/client/recovery/settings-natural-entry.mjs \
  --verify build/client/settings-natural-entry-diagnostic-new
```

`--require-natural-entry` deliberately exits nonzero after a successful
preflight write or verification: the candidate natural route is not
established. A valid report always retains `status: "blocked"`,
`naturalCandidateEntry: false`, `comparisonPerformed: false` and
`semanticAcceptance: false`. Modifying these fields does not make a report
valid; verification independently rederives its contents. Unknown options
including fixture-driver substitutions, candidate manifest lies, source
drift, report overwrites and changed original evidence are rejected.

```sh
node --test tests/client/settings-natural-entry.test.mjs
CLIENT_SETTINGS_ORIGINAL_SAMPLE=build/client/browser-derived-settings-native-drained \
  node --test tests/client/settings-natural-entry.test.mjs
```

Default tests build fresh candidates and do not require generated browser
evidence. The environment variable adds validation and mutation rejection
against an existing real original sample. Existing diagnostic/release builds
can be selected using `CLIENT_DIAGNOSTIC_DIRECTORY` and
`CLIENT_RELEASE_DIRECTORY`.

## Retained Reports

The current reports bind the frozen geometry-review candidate binaries:

| Configuration | Report | SHA-256 |
| --- | --- | --- |
| diagnostic | `build/client/settings-natural-entry-geometry-review-20261227/diagnostic/report.json` | `fd673ae8c7bf885470530885bc21ee461950c3ec05e89ede4bfdc50eab4b201b` |
| release | `build/client/settings-natural-entry-geometry-review-20261227/release/report.json` | `1c44a5a211fc6b9dba9248b308e7bc56d7b7f6c5b33403b2be9138461308bb97` |

Both were independently reverified after writing. Each retains 23 driver,
decoder, protocol-build and parser dependency identities, revalidates the
original sample's 36 trusted actions and six changes, and reports 44 missing
host exports. Both preserve all four blocked/non-acceptance flags. The focused
tests pass all five cases with these two binaries and the retained original
sample.

The earlier `settings-natural-entry-post-review-20261227` reports are preserved
as historical observations bound to older binaries and an earlier driver.
They are not current reproducibility evidence after source/driver drift.

## Next Evidence

The next original experiment should observe `f426` registration and `f1925`
generation/reverse traversal while trusted Settings inputs run, retaining
native row transforms, callback ownership and generation state without
writes or direct callback invocation. Independently compiled startup,
frame/input registration, rendering, storage and network consumers must then
be connected before a same-scenario O/O and O/R browser comparison is valid.
This preflight does not complete P4 or a complete-client acceptance grade.
