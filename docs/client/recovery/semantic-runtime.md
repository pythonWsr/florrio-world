# Semantic Runtime Recovery

This document describes the active recovery phase for the independently
compiled client candidate. It is deliberately separate from the archived
original-client differential reports.

## Scope

The implementation target is the high-level behavior exposed by the client:
typed state, protocol values, entity data, rendering commands, input state,
resource/cache ownership, and lifecycle transitions. The candidate is built
with the pinned Emscripten toolchain and uses the Emscripten runtime and
standard libraries where those facilities are part of the implementation.

The recovery code must not encode the frozen client's heap addresses plus
offsets as its semantic model. It must not replace large portions of the
standard library with handwritten low-level shims. ABI boundary code may
marshal values and enforce Wasm bounds, but the behavior behind that boundary
must remain expressed as named C++ types and operations.

This phase does not add display surfaces to the original client. Existing
client display and command interpretation remain the integration boundary.
It also does not compare candidate results with the frozen `client.wasm`.
Frozen-client comparison tools and reports remain available for a later,
separate validation phase.

## Build Independence

The candidate build reads `client/` and the pinned Emscripten toolchain. It
must not require `goals/`, the frozen Wasm or WAT, the server tree, protocol
specification files, or historical reports. Build outputs are written to new
directories and include a manifest containing the compiler, runtime and
candidate source identities.

```sh
npm run client:build -- --config diagnostic --out build/client/semantic-diagnostic
npm run client:build -- --config release --out build/client/semantic-release
npm run client:build -- --config diagnostic --runtime browser --out build/client/semantic-browser-diagnostic
npm run client:build -- --config release --runtime browser --out build/client/semantic-browser-release
```

The build remains an independently compiled Wasm module. The fixed memory and
function-table ABI is retained for the existing host integration, while
candidate-owned state and objects are allocated through the Emscripten runtime
allocator.

## Verification

The active verification entry point is candidate-only:

```sh
npm run test:client-semantic
```

The semantic suite is expected to cover:

- initialization and lifecycle reset;
- typed numeric and progression state;
- packet and entity data decoding;
- cache and rendering-command state;
- input and settings state transitions;
- allocation, ownership and queue behavior exposed through public exports;
- diagnostic and release builds where both are part of the candidate contract.

The suite must fail if a public semantic export is missing, if state escapes
its declared ownership, or if malformed input causes an undocumented host
call. It must not invoke the frozen module, use frozen observations as expected
values, or claim complete-client coverage from a subsystem-only test.

The current run completes 37 Node semantic tests and 73 standalone Emscripten
core programs, including diagnostic and release candidate builds. It also
builds and exercises the diagnostic and release browser candidates through
generated Emscripten module initialization, memory views, toolbar contracts and
text metrics.
The separate real-browser fixture passes diagnostic/release on desktop and
iPhone-sized mobile emulation (four checks total), with the local Game font,
direct original font expression, twelve toolbar descriptors, bounded activation
and fade queries, shared heap views, and no visible DOM canvas. The retained
run and reproduction path are recorded in
[Browser Runtime Validation](home-runtime-validation.md).
The core programs execute as non-modularized `.cjs` binaries; trap-mode cases are
required to terminate through an Emscripten Wasm `unreachable`.

`npm run test:client-recovery` is retained as an archived recovery entry point.
It includes original-client runners, browser probes, and differential tests, so
it is intentionally not run as part of this active candidate-only phase.

## Status Boundary

The recovery is active but incomplete. Existing subsystem reports and their
zero-acceptance conclusions remain historical records. A passing semantic
suite demonstrates only the candidate contracts it names; it does not establish
that every function, data segment, import, resource, visual path, or lifecycle
from the frozen client has been restored.

## Recovered Semantic Foundations

The current implementation replaces the copied arithmetic-library routines with
the pinned Emscripten C/C++ library operations. Numeric text parsing and
formatting use standard conversion functions. String registries own their keys,
preserve the recovered locale order, and canonicalize supported short aliases;
localized packet arguments own their text, and handles use named types rather
than retaining pointers into the frozen heap.

The locale catalog owns its dictionaries and compiles nested template syntax
when resources are loaded. It supports positional arguments, explicit
English/current-table references, fallbacks, inclusive argument ranges,
entity/rarity keys, numeric/time modifiers, and the input/math/comparison/choice
functions. Lookup context is inherited by nested references; a top-level
English fallback does not silently enable English lookup for every nested key.
Text arguments escape `<` and `>` unless the `raw` modifier is selected.
Alt-key state controls tooltip abbreviation. Unsupported modifiers report
errors even when an obsolete resource happens to contain them.

The generated locale data contains 99 resources and 1,107,434 UTF-8 bytes. Its
ordered content digest is
`835fa12d751ddfb1ce125cc4d1e4b369e21eb7341d39f9befc069ae90019ff57`.
Content identifiers use immutable indexed tables for 119 petal keys, 85 mob
keys and 10 rarity keys. These data are compiled from `client/`, without
reading `reference/` during a build or test.

Scalar and angular animation use typed states, explicit clock inputs and
`std::fmod`. Existing binary-layout marshalling is isolated in the host ABI;
the semantic animation routines do not access linear memory.

These contracts have focused candidate-only native/Emscripten tests. Static
WAT and embedded-resource inspection establish the recovered behavior; they do
not constitute execution or comparison of the frozen client.

World transforms now have named map, selection, parent-composition and cached
world-pose semantics. The host boundary performs map-table lookup and
reference-ring maintenance, then delegates interpolation, pending snaps and
selection offsets to the typed world model. Player-byte rendering consumes the
resolved pose and emits the existing Canvas command stream; an end-to-end
candidate test covers an unresolved child transform with a selected offset.

The player-byte draw core owns matrix-cache invalidation, parent matrix
composition, grayscale/tint modulation, byte-specific arcs and fill state.
Canvas command storage is a typed reusable stream with explicit path IDs and
no handwritten reallocating opcode buffer.

World state now has an owned, generation-aware entity store with player-byte
components, full and sparse packet updates, selection/collection/group
references, current-map readiness and reference cleanup on removal or slot
reuse. A typed player-byte frame projection preserves collection, group and
selection source order, excludes selected owners only from collection/group
routes, keeps selected-route duplicates, and gates work on map readiness.
The host ABI exposes this state through checked marshalling helpers and the
candidate build manifest includes the world lifecycle exports.

Health, shield, health flags, mana and slot counter/health/index now have
typed packet states. Position and angle packets queue the existing transform
interpolation rather than writing animation object layouts. One mixed entity
sparse consumer shares the delta base across those components and Web flags,
reports its cursor and unknown-field boundary, and preserves incremental
truncated-input behavior. Static evidence and the remaining envelope/full-record
boundary are recorded in [entity-state-evidence.md](entity-state-evidence.md).

Web components are also owned by the typed world state. A Web attachment keeps
its byte value, animation progress/phase, update epoch and dense live-pool
index. Sparse value updates preserve animation state; removal uses swap-remove
and generation-checked packet identity, while the existing renderer remains the
shared command/cache integration point. The draw entry has a separate
slot-based lookup to preserve the client's stale-handle draw behavior without
weakening mutation identity checks.

Input routing has an owned rectangular registry with generation-aware
caller-owned targets, reverse-order hit selection, press/release state,
hover/held state and retain-capture behavior. Settings state uses named toggle
members and now serializes its outbound command through the span-backed
`PacketWriter`. The writer recovers the directly evidenced byte, unsigned
varuint32, NUL-terminated string and type/rarity primitives with atomic
capacity failure and no allocation.

Random state uses `std::minstd_rand`, the standard uniform integer
distribution and `generate_canonical<float, 24>`. The client-owned random
object lazily initializes entropy through typed hooks; linear-memory state
addresses are accepted only by the host ABI as caller-supplied marshalling.
Invalid minstd seeds normalize to the engine's nonzero range, equal integer
bounds consume no sample, and full-width/reversed unsigned spans avoid
distribution overflow.

Tutorial progress now has an owned stage model with canonical persisted keys,
restore semantics, latched advancement, completed-achievement skipping and
explicit finish confirmation. Its small ABI exposes typed stage/state values
and caller-owned string copies without leaking the semantic object's layout.

Frame lifecycle recovery now owns the previous frame-start timestamp and the
surface/input/render/flush ordering boundary, including the initial-frame
before-main-loop rule. Viewport and navigation recovery covers the evidenced
desktop/phone/tablet scale, logical dimensions, quality-byte resolution scale,
page selection, settings shortcut and guarded dismissal semantics.

The toolbar model owns twelve ordered descriptors with page/group/category
metadata, title keys, social URLs and nullable provider interfaces. It keeps
pointer-release generations separate from enabled shortcut activation, uses
the current model's shortcut configuration, preserves page-0 actions, and owns
the bounded group-0 availability fade with the recovered double/float operation
order. Browser exports expose these contracts through ordinary generated
Emscripten module APIs. No DOM-key router, live providers, social-window action,
attention update or toolbar renderer is installed by this model.

Checkbox recovery composes the title, square and label through the caller's
affine transform, clips the row, and uses the transformed input rectangle.
Text measurement has an owned descriptor/cache policy and a browser host that
uses the original `Game, Microsoft YaHei, sans-serif` font expression on a
private canvas. Browser artifacts are ordinary generated Emscripten modules;
they add no visible canvas or replacement homepage.

## Remaining Boundaries

The locale evaluator's depth (64), output size (1 MiB), and evaluation-step
(100,000) limits are recovery-side safety limits, not inferred frozen-client
limits. The localized-packet argument limits are likewise explicit recovery
limits. The ABI now uses the recovered Park-Miller state transition and
unsigned inclusive-span sampling for `!rand`, including reversed signed bounds
and the full 32-bit span. The original engine's complete entropy and lifecycle
contract is not yet recovered.

The owned player-render command stream is cleared by `Of` together with the
other candidate runtime state. The wider world/renderer and some compatibility
entry points still need conversion from binary layouts into owned semantic
state. Full startup, resource consumers, complete native UI integration,
rendering coverage, browser event routing and cross-subsystem lifetime
behavior remain incomplete. The homepage is not displayed: its root/widget
construction, provider binding, remaining tooltip/notification animations and
page rendering are still required. Checkbox recovery currently has only a bounded
row/layout subset under static audit; its editable/focus attachment object and
full renderer modulation chain are not claimed as restored. Browser manifests
continue to mark the homepage as incomplete and production selection as false.
No new display surface is introduced by the locale or typed-state exports.
