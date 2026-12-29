# Client Source Recovery

Target build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.

This is an active, partial implementation and an evidence toolkit, not yet a
replacement client. None of the A/H/B/P work packages is signed as fully
accepted. The production startup still selects the original client. No server
behavior or new client display has been added.

## Status

The active semantic evidence was collected on December 28, 2026 (UTC+08:00);
the archived differential reports retain their own collection dates.
The active recovery line is based on `54ac32603d0a7eb01a3a21215cd31c38fdb350f8`;
earlier evidence recorded base commit `bc89f70e3204bbded2b8800c9600bc9cdce153c3`.
Each report records its actual input and driver hashes.
Task identifiers below are reporting labels, not runtime inputs.

Recovery is active. New work is being implemented on top of the current source
using the pinned Emscripten runtime and standard runtime libraries. The goal is
to restore high-level client semantics and data contracts; direct frozen-heap
address-plus-offset code, broad handwritten standard-library replacements, and
new client visuals are out of scope. The historical reports retain their
original conclusions and are not rewritten by this status update.

| Task | Delivered | Still Required |
| --- | --- | --- |
| A1 | Frozen file/resource identities, binary parser, WABT/engine cross-checks, original JS host AST archive and bounded project startup audit | Complete transitive original/project host-chain audit and independent acceptance |
| A2 | Instruction spans, blocks, control edges, calls, table slots, cross-block value flow, bounded pointer traces and conservative selector analysis for all 8,269 indirect sites | Complete pointer provenance, 8,265 unresolved selectors, feasible targets and JS/business dispatch |
| A3 | Nine-category registry, host AST denominator, source cards/invalidation, bound O/R review checks and actual candidate Wasm/object structural audits | Complete semantic denominators, behavior cards, compiler-backed source provenance, original mappings and project differences |
| H1 | Isolated original-function processes, original browser probes and a real loopback HTTP/WS guest/profile session | Accepted cold-start host, complete offline resource/request schedule and lifecycle |
| H2 | Three-run original XP calibration, typed state comparison, world probes and browser settings state/request observations | Full write order, aliases, host callbacks, HTTP/WS and instrumentation equivalence |
| H3 | Exact RGBA comparator, original Web command bytes and unchanged-JS layer/pixel replay | Natural browser frames, input routes, login/map/interaction samples and full renderer matrix |
| H4 | Nineteen single-error comparator controls, ten identity/incomplete-input rejections, real original negative control | Faults through actual browser/game paths, complete H3 and semantic coverage prerequisites |
| B1 | Independent C++20 diagnostic/release builds, locked compiler, strict floats and host ABI subset roundtrips | Complete-client host compatibility and independent acceptance |
| B2 | Typed numeric/clock/random primitives, packet readers/writers, localized arguments and catalogs, ordered string/resource registry, tutorial progress, player-byte reader/decoder/renderer, owned world entity/player-byte lifecycle, typed player-frame projection, bounded native path stroker/flattener, Web cache/commands, input registry, Checkbox and bounded Settings state, frame timing, viewport/navigation, twelve toolbar descriptors with bounded activation/fade state, and an Emscripten browser text-measurement host | Complete-client startup, homepage display/event integration, remaining world/renderer/object/container consumers, allocator equivalence and cross-subsystem lifetime semantics |
| P1 | Both configurations match 398 XP boundary inputs and stateful/extreme-i64 cases; 512 seeded prior-state cases | Full-client entry/consumer evidence, side-effect order and prerequisite acceptance |
| P2 | All 256 byte values, absence/adjacent records, full/sparse readers, 1,048 explicit decoder-to-renderer bridges and 1,901 bounded native-frame comparisons per configuration | Natural frame routes, all consumer/alias meaning, view changes and complete lifecycle |
| P3 | Original/candidate Web command and unchanged-JS pixel replay; prior-state, phase, visibility and value-change cases; original deletion/reuse observations | Natural entry, full renderer variants, candidate lifecycle/reuse and complete environment matrix |
| P4 | Natural original loopback Settings input; bounded candidate fields/queue/input; five rectangle images, 405 hit probes and 544 alpha cases per configuration; actual unchanged-JS startup preflight | 44 missing original-host exports, natural candidate input/rendering, full-client O/R comparison, all controls and cancellation/reopen matrix |

Zero accepted obligations is intentional. Unknown paths are not treated as
unused or inapplicable, and subsystem tests cannot grant full task acceptance.
`client:coverage --stage release` exits nonzero while these gaps remain.

## Entry Points

Use a new output directory on every run:

```sh
npm run verify:reference
npm run client:inventory -- --build 52618cae --out reports/local/client/example-inventory
npm run client:coverage -- --scope all --stage inventory --inventory reports/local/client/example-inventory --out reports/local/client/example-coverage
npm run client:baseline -- --suite experience-boundaries --repeat 3 --out build/client/example-original
npm run client:check-harness -- --suite mutations --out build/client/example-mutations
npm run client:build -- --config diagnostic --out build/client/example-diagnostic
npm run client:build -- --config release --out build/client/example-release
npm run client:build -- --config diagnostic --runtime browser --out build/client/example-browser-diagnostic
npm run client:build -- --config release --runtime browser --out build/client/example-browser-release
npm run client:diff -- --baseline build/client/example-original --candidate build/client/example-diagnostic --suite experience-boundaries --out build/client/example-diagnostic-diff
npm run client:diff -- --baseline build/client/example-original --candidate build/client/example-release --suite experience-boundaries --out build/client/example-release-diff
npm run client:probe-world -- --case player-sparse-byte --out reports/local/client/example-player-byte
npm run client:probe-world -- --case web-arrival --out reports/local/client/example-web
npm run test:client-semantic
npm run test:client-recovery
```

`test:client-semantic` is the active candidate-only verification entry point.
It exercises the independently compiled candidate through its public semantic
exports and does not run the frozen client or compare candidate output with a
frozen baseline. `test:client-recovery` remains available for the archived
recovery suites; those suites include original-client differential probes and
are not the validation command for this active phase.

The semantic runner supports focused groups:

```sh
npm run test:client-semantic -- browser
npm run test:client-semantic -- standalone
npm run test:client-semantic -- core
npm run test:client-semantic -- original-probe
```

`original-probe` retains the original-dependent extraction and function
comparison assertions and is excluded from the default `all` run. It requires
the selected reference artifacts. The isolated `legacy` group keeps the old
`/1` heap-bridge assertions and only runs a configuration when
`CLIENT_LEGACY_BROWSER_DIAGNOSTIC_DIRECTORY` or
`CLIENT_LEGACY_BROWSER_RELEASE_DIRECTORY` explicitly selects a retained `/1`
fixture. Without one it reports a named skip; a current `/2` browser build
cannot satisfy those tests. Neither group establishes current homepage
acceptance.

The active suite builds and checks standalone and ordinary Emscripten browser
candidates in diagnostic and release configurations. Browser manifests remain
`homepage-in-progress` and explicitly keep `homepageComplete` and
`productionSelected` false. Test counts are recorded with the actual run in
`RECOVERY.md`; the original-probe and legacy results are reported separately.

The real-browser subsystem fixture also passed diagnostic/release on desktop
and iPhone-sized mobile emulation (four checks total): all twelve toolbar
descriptors, bounded activation/fade exports, 80 text widths and eight font
bounds per check passed. The local `Game` font loaded, Emscripten heap views
were shared, and no fixture exception, stderr, visible canvas or body text was
produced. This validates only the recovered text and toolbar contracts; it is
not homepage pixel or natural-input evidence. See
[Browser Runtime Validation](recovery/home-runtime-validation.md) for the
retained artifact identities and reproduction path.

The homepage semantic slice now exposes all twelve toolbar descriptors,
native-code shortcuts, pointer-generation checks, page toggles and the
group-0 availability fade. These are model/ABI contracts, not a visible or
fully interactive homepage. Root UI construction, widget/icon/title providers,
resource/network startup, natural event routing, remaining fades/tooltips and
page renderers must still be connected before replacing the production client.
The existing host continues to select the original client.

The C++ build reads `client/` and its pinned toolchain, not the original Wasm,
WAT, plans, protocol specifications or server. Original binaries are used only
by extraction and comparison tools. The original and candidate execute in
separate processes for the XP differential run; the candidate receives inputs,
not original observations.

Large reports are ignored local artifacts. The following tracked documents
provide reproducible contracts and record their limitations:

- [Inventory And Coverage](recovery/inventory.md)
- [Static Observation](recovery/inventory-observation.json)
- [Indirect Selector Provenance](recovery/indirect-selectors.md)
- [Selector Observation](recovery/indirect-selectors-observation.json)
- [Finite Selector Roots](recovery/indirect-selector-roots.md)
- [Candidate Structural Audit](recovery/candidate-audit.md)
- [Independent REA Identity Check](recovery/static-evidence.json)
- [Partial Source Cards](recovery/subsystem-cards.json)
- [Replay And Comparators](recovery/replay.md)
- [C++ Core And ABI](recovery/core.md)
- [World Subsystem Probes](recovery/world.md)
- [Player Byte Consumers](recovery/player-byte-consumers.md)
- [Player Native Frames](recovery/player-frame.md)
- [Native Path Boundaries](recovery/native-path.md)
- [Bounded Settings](recovery/settings.md)
- [Frame Lifecycle](recovery/frame-lifecycle-evidence.md)
- [Home UI Coordinates And Navigation](recovery/home-ui-evidence.md)
- [Home Toolbar](recovery/home-toolbar-evidence.md)
- [Home Toolbar Availability Fade](recovery/home-animation-evidence.md)
- [Browser Runtime Validation](recovery/home-runtime-validation.md)
- [Checkbox Row](recovery/checkbox-row-evidence.md)
- [Text Measurement And Browser Runtime](recovery/text-measurement-evidence.md)
- [Settings Natural Entry Preflight](recovery/settings-natural-entry.md)
- [Original Web Lifecycle](recovery/web-lifecycle.md)
- [Project Startup Audit](recovery/startup-audit.md)
- [Original Browser Probe](recovery/browser-probe.md)
- [Run Evidence Index](recovery/run-observation.json)

## Verification Boundary

The historical snapshot passed all 138 recovery tests with zero failures or
skipped tests. This includes the candidate-audit coverage integration and six
new original lifecycle-boundary tests. The preceding frozen
`geometry-review` batch passed all 131 tests using its diagnostic/release
builds and the retained natural Settings browser sample.
A prior run passed 130/131 because its sample path
pointed to a decoded-chain report without `observation.json`; the corrected
sample also passed all five focused preflight tests. Earlier serial checks
passed all 130 existing project unit tests. The evidence index distinguishes
these runs from later source changes and retains the failed contention run.
Both configurations also passed 4,320 Web arrival frames and 1,235 Web
prior-state/cache frames through the unchanged JS command interpreter, with
zero command or pixel differences in the bounded replay domain.
Those historical results do not establish natural browser equivalence, full
A/H/B/P completion, performance acceptance or permission to replace the
original. Active-phase verification is reported separately by
`test:client-semantic`; its result must not be merged into the historical
differential counts.

The optional partial cards can be checked with:

```sh
npm run client:coverage -- --scope all --stage inventory --cards docs/client/recovery/subsystem-cards.json --out reports/local/client/example-source-cards
npm run client:probe-browser -- --out build/client/example-browser --frames 120
```

The cards remain blocked, including the partially mapped renderer. They do
not replace the independent original denominator. The browser evidence is
split between an original-only cold-start probe and a synthetic, parser-domain
loopback discovery/profile fixture; neither is a production startup replacement.

The next recovery blockers are complete value/consumer tracing, feasible
indirect-target sets, full foundational client startup, natural settings
candidate entry, and the remaining renderer/lifecycle/environment matrix.
No fabricated reviewer signature or future task result is included.

See [Semantic Runtime Recovery](recovery/semantic-runtime.md) for the active
candidate-only contract and its verification boundary.
