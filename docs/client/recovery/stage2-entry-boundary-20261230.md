# Stage 2 Entry Boundary

This is a bounded static audit and local differential of the original
scene-entry boundary. No Ready button was clicked, no gameplay runtime was
exercised, and no server source was used as a specification. It does not accept
Stage 2 or a complete world renderer.

## Source Identity

Authority: `reference/52618cae/client.wasm`.

- Wasm SHA-256: `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`
- JS SHA-256: `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`
- Local WABT version: `1.0.41`
- Decompile: `/private/tmp/florr-client-52618cae.dcmp`
- WAT: `/private/tmp/florr-client-52618cae.wat`
- Decompile SHA-256: `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`
- WAT SHA-256: `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`

These are local WABT observations, not REA Evidence records. Function numbers
refer to this exact artifact. Numeric memory locators below are analysis-only
evidence and must not become candidate production object layouts.

## Ready Is A Request

The recovered Ready model remains the correct command boundary. Original
`f1501` (`f_teb`, decompile 244682-244785; body bytes 1196956-1197516)
enqueues reliable command `[93, desired_checked]` and installs an optimistic
checked value until `now + 1000ms`. It does not switch a local game scene.

The Ready renderer `f3674` activates it from the input block at decompile
531986-532010. Keyboard activation is tested before the pointer target-generation
gate; pointer release and touch release still require that gate. The existing
Ready model/widget/activation evidence covers this surface. Reimplementing Ready
again would not restore scene entry.

## Original Frame Ownership

The decisive call path is:

```text
f1925 main frame
  current-session virtual slot 3 -> f5441
    f1568 consume queued world snapshots
    f2422 transport flush
    f2421 world frame, control, camera and scene rendering
    f2422 transport flush
  f3969 root UI and overlays
```

Exact confirmation:

| Boundary | Decompile | WAT / byte call site |
| --- | --- | --- |
| Main-frame session draw, then root UI | 317146-317159 | WAT 749236-749262; indirect call 1709854, `call 3969` 1709871 |
| Native session frame tail | `f5441`, 674274-674474 | WAT 2065673-2065686; calls 4759968, 4759973, 4759986, 4759991 |
| World frame body | `f2421`, 426823-433759 | Body bytes 2633230-2687300 |
| Root overlay calls | `f3969`, 567899-567937 | Byte PCs `0x39df7b`/`0x39dfe6` to `f2242`; `0x39df84` to `f2241`; `0x39df9f`/`0x39dfdd` to `f2240` |

The native-session vtable at analysis locator 4423648 is data segment 651.
At Wasm file offset 9911711 its first seven table entries are
1922, 1923, 1910, 1924, 1925, 1926, 1927. The table resolves slot 1924
to `f5441` and slot 1925 to `f3468`. `f3468` checks whether the socket state
is `2` (decompile 517571-517575), not whether Ready or a profile is present.

`f2242` is a later overlay/minimap/text subtree. Connecting it alone cannot
replace the world frame. `f2240` is a gameplay petal/HUD pass, while `f2241`
composites an offscreen surface at parent alpha `0.85`.

## Scene Gate And Transition

`f1925` binds the active world/scene owner when the session socket becomes open,
then evaluates the scene gate at decompile 317060-317090. Its transition progress
is a separate float in `[0,1]`:

```text
float_delta = float(frame_delta_ms)
progress = clamp(float(progress + double(float_delta) / 1000 * direction), 0, 1)
```

The exact narrowing and clamp are confirmed at WAT 749070-749187. A distinct
socket-present animation uses an exponential factor and must not be substituted
for this linear transition. When progress is below `0.0001`, the session frame
receives an offscreen surface; otherwise it receives the main surface.

`f891` (decompile 170867-170901; WAT 256245-256350) resolves the first view in
the world's dense view collection and the view's followed entity. Its
`current_scene_flag` comes from that entity's component at analysis member 16,
byte 12. It is not account/profile readiness and is not the region resource.

The component constructor is `f1067` (`f_boa`, decompile 188590 onward). Its
component-mask bit is `1` in `f2372` (decompile 401736), and its three initial
wire byte fields are decoded by `f1568` at decompile 263007-263060:
field 1 updates byte 12, field 2 updates byte 13, field 3 updates byte 14
(calls to `f1067` at byte PCs 1327143, 1327239, 1327335).
The domain names of these bytes remain unproved; keep neutral names until their
remaining consumers are traced.

The view-follow relation is an owned reference, not an unvalidated integer.
`f729` constructs the view and appends it to the dense view collection
(decompile 150642-150803). The full decode passes the rotated wire handle through
`f608` (`f_kw`) and moves the intrusive reference into the view
(decompile 257120-257176). Entity destruction and slot-generation reuse must
therefore invalidate the followed relation before a later frame reads it.

## Camera And Scene Passes

`f2421` starts by scoping the original clock, saving the canvas, and updating
the control/camera-input owner through `f2416` (decompile 426823-426879).
It later invalidates every transform's resolved bit once per frame
(428759-428787) and builds frame lookup containers. Compiler-emitted hash-table
maintenance in this function is standard-library implementation, not domain
logic to reproduce manually.

The camera block is decompile 429832-430148. It requires both the first view
and the first map-resource component, samples view camera X/Y through the
original 120ms interpolation, combines view zoom with a local zoom multiplier,
and handles map-identity changes. It also contains clamping, followed-target
acquisition, and screen-shake smoothing; this audit has not accepted those
branches as a recovered camera.

The main rendering boundaries are:

- `f1073`: resource-driven backdrop, called at decompile 430224 and 432369,
  WAT 1166198 and 1173843. It is not just the homepage background.
- `f797`: camera-to-canvas matrix, called at 430840, WAT 1168426. It translates
  to viewport center, applies `zoom * max(width/1920, height/1080)`, then
  translates by the negative camera position (decompile 162296-162360).
- `f1558`: recursive entity dispatcher, called at 431560, WAT 1170897.
  It resolves selection/exclusion, culling, transform and angle, child drawing,
  and appearance variants before restoring canvas state.
- `f2409`: interleaved layer passes at 431554/431567, WAT 1170878/1170923.
  They cannot be replaced by one unordered entity loop.

Subsequent bounded recovery is recorded in
[camera-animation-evidence.md](camera-animation-evidence.md) and
[snapshot-playback-evidence.md](snapshot-playback-evidence.md): wire X/Y
interpolation, follow acquisition/position subexpressions and queue playback
time are locally differential-accepted. Map reset, zoom, shake, bounds and the
complete renderer described above remain outside those accepted slices.

Original world transform composition is `f452` plus `f2548`
(decompile 107409-107451 and 453636-453805). WAT 34769 onward confirms recursive
parent resolution, the `2^-52` parent-angle threshold, local sampling, and
composition. Existing `world/transform` is a relevant recovered primitive, but
its scene binding and pointer lifetime still need a typed owner.

## Current Candidate Boundary

Candidate source was inspected on December 30, 2026 while other restoration
work was active; line numbers may move.

| Candidate module | Reusable scope | Missing contract |
| --- | --- | --- |
| `net/home_world` | Homepage snapshot epoch/tick, dense view membership, scene bytes and generation-safe view references | Full map/world payload, camera animation owner and command stream |
| `net/world_view_decode.hpp` | Typed view wire values and per-update/reference observers | Camera interpolation ownership is not yet connected |
| `world/world_state.hpp:157` | Generation-checked entity store and selected render components | No view or map-resource component; not wired to clean browser snapshot owner |
| `world/transform.cpp:7` | Rebinding, interpolation and parent composition | `TransformState::parent` is a raw pointer; stable storage/rebinding is required before vector growth, removal or reuse |
| `world/camera` | Exact viewport rectangle, canvas scale and parent-affine projection | No follow, zoom-input, shake, map identity or bounds owner |
| `world/player_frame.cpp:7` | Bounded player-byte request ordering | Does not render a map or complete entity; manually set map/selection inputs are fixture scope |
| `render/web_render.hpp:14` | Bounded Web appearance variant | Not the complete `f1558` dispatcher or `f2421` scene |

Clean browser `HomeApplication::draw_home` at
`client/host/home_browser.cpp:227` currently always draws homepage background,
floating petals and title. `refresh_home_state` at line 1571 only projects the
first view into title/Ready facts. `HomeWorld::apply_snapshot` at
`client/net/home_world.cpp:345` explicitly returns `unsupported_command` for a
nonzero command tick. The browser source list in `client/CMakeLists.txt:20`
contains `net/home_world` but none of the `world/` frame modules above.

The older `host/player_frame_abi.cpp` is a linear-memory fixture adapter. Its
descriptor/offset mechanism is not a production bridge for the clean client.

## Smallest Next High-Level Work

First recover a typed scene-frame owner, not a placeholder game renderer:

1. Bind logical-session generation, current dense first view, followed entity
   and first-component scene flags with deletion/reuse invalidation.
2. Feed the existing normalized scene predicates from this owned state, and
   recover the original linear transition with its distinct socket animation.
3. Preserve original frame ordering: snapshot consumption, outbound flush,
   typed world/control frame, outbound flush, then root UI.
4. Add the camera/map owner only after its reference, interpolation, resource
   and lifecycle contracts are established against `f2421`.

Original-only differential fixtures should cover follow-to-null, deleting the
followed entity, generation reuse, deleting the first dense view with a later
view retained, map replacement, logical owner replacement versus socket
reconnect, and transition boundaries around `0.0001`/`0.9999`. Camera fixtures
must include repeated wire updates because they restart interpolation.

This is an implementation order, not acceptance of the complete entry lifecycle.
Remaining unknowns include the first component's full meaning, full
world command stream, map resources, camera branches, layer-pass contents and
complete entity appearance dispatcher. Ready runtime acceptance remains
separately gated on those recovered contracts.

## Recovered Transition Boundary

`client/browser/session_frame.hpp/.cpp` now owns a normalized scene snapshot:
logical generation, physical socket-open predicate, current dense first view,
generation-checked followed entity and the first scene byte. The five external
latches keep neutral names; no map-resource availability or profile readiness
is substituted for them. Observing a physical reconnect does not reset this
partial owner's progress. Explicit logical replacement does reset it; this is
an owner boundary, not acceptance of the original inactive-context initializer.

The original predicate slice in `f1925` is byte range
`0x1a141b..0x1a14ec`. For normalized inputs it equals
`socket_open && !home_scene_gate(input)`. The helper remains separate from
projection so external latch values cannot masquerade as decoded world facts.

The numeric range `0x1a14ec..0x1a165e` narrows the frame delta to float, promotes
that float, divides and multiplies in double, adds promoted prior progress, then
narrows the result. Its clamp is precisely `next < 0 ? +0 : min(next, 1)`.
Negative deltas are not clamped. Negative zero survives when the original
addition produces it; NaNs propagate. The distinct exponential socket animation
is a separate helper, described in the next evidence record.

Surface selection copies `0x1a16f0..0x1a16fd` unchanged. Its comparison is
`double(progress) < 0.0001`, not a float threshold or the negation of a strict
greater-than check. A NaN therefore selects the main surface. The helper's
`render_to_offscreen` field describes this selection only, not visibility of
a restored world.

`dispatch_session_frame` accepts typed effects and preserves
`consume_world -> flush_transport -> world_frame -> flush_transport -> root_ui`.
Transition observation precedes this dispatch, as in the original main frame:
snapshots consumed by the session callback do not retroactively change that
frame's already-computed transition. This scheduling helper does not implement
the missing world/control/camera pass.

## Local Verification

`tools/client/recovery/session-frame-probe.mjs` appends observers to the exact
original artifact. All 7,572 original function bodies and every section other
than function/export/code are checked byte-for-byte unchanged. The target,
numeric and threshold instruction bytes are copied unchanged; the complete
original `f891` is also exported unchanged. No original host import executes.

The observer setup is explicit: the target slice receives the already-computed
socket predicate, and the numeric slice receives declared delta, target and an
active-context local. The numeric slice contains the inactive initializer
branch but does not execute it. Threshold output is stored in a fixture-only
unused byte. These are bounded instruction-slice observations, not execution of
the complete original main frame.

The 2,014 comparisons consist of 1,024 predicate snapshots across both
active-context selectors and socket states, 736 raw-bit numeric boundary cases,
a 240-frame sequence, and 14 independent threshold cases. NaN payload bits are
normalized; all other result bits and comparison results are compared exactly.
Candidate core assertions also cover owned references, deletion/reuse, dense
first-view replacement, physical reconnect versus logical replacement, latch
projection and callback ordering. Original reference lifecycle acceptance is
tracked separately in the HomeWorld evidence.

Reproduction:

```sh
node --test tests/client/session-frame-probe.test.mjs
node tools/client/recovery/session-frame-probe.mjs reports/client/session-frame-differential-native-v3-20261230.json
node tools/client/recovery/session-frame-probe.mjs reports/client/session-frame-differential-sanitized-v3-20261230.json --sanitize
node tools/client/recovery/session-frame-probe.mjs reports/client/session-frame-differential-sdk-v3-20261230.json --sdk /opt/homebrew/bin/em++
```

Report paths must be new; the probe refuses to overwrite existing evidence.
Native, ASan/UBSan and pinned Emscripten/Node each passed all 2,014 comparisons.
The SDK probe verifies the toolchain lock and executable hashes. Candidate
source identities are checked before compilation and after verification.
The Node test also passed.

The next coherent batch extends this same probe with the independent socket
animation, the bounded root UI latch producer and exact camera projection.
See [camera-and-scene-state-evidence.md](camera-and-scene-state-evidence.md) for
the v4 evidence and current remaining gaps. The v3 reports above remain
historical evidence for their narrower 2,014-observation boundary.
