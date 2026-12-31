# Original Touch Routing Probe

Run the focused tests:

```sh
node --test tests/client/touch-routing-evidence.test.mjs
```

Print the complete observation report:

```sh
node tools/client/recovery/touch-routing-evidence.mjs
```

`openTouchRoutingOriginal()` exposes `createTarget`, `frame`, and `snapshot`.
Targets take `{ id, rect: [x, y, width, height],
kind: 'button' | 'gesture' | 'focus-button' }`.
The default kind is `button`. Frames accept ordered `targets`, ordered `events`,
optional `remove` target IDs, `rectangles` updates, `blur`, frame dimensions,
mouse fields and optional
`focus: { desktopPointer, dismissPressed, activationPressed, activationHeld,
activationKey }`. The activation key is `enter`, `return2` or `keypadEnter`.
Events take
`{ type, id, x, y }`: types are `begin`/1792, `end`/1793, and `move`/1794;
IDs are signed 64-bit decimal strings; positions are normalized float inputs.
The original Wasm multiplies the positions by each frame's dimensions.
`cancel` is an input alias for 1793, not evidence of browser cancellation
translation.

The source artifact is `reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
An appended test entry retains f1925's original local declarations and stack
allocation, then executes its unchanged instruction bytes
`[0x19ee1d, 0x19fcea)`, instructions 2365 through 4063. This includes generation,
dimension selection, mouse-field reset and target selection, contact reset,
ordered touch routing, and queue clearing. The observer then executes the
balanced original continuation `[0x19fef0,0x1a05c4)`, instructions 4297 through
5043, for Escape, non-text focus, generation, keyboard activation and cleanup.
The intervening pinch/cursor region is not executed. Only the appended entry's
stack restore and function end are new instructions. All 7,572 original function
bodies, the table, globals, and data sections are checked byte-for-byte.

Targets use unchanged f465(mode 1) button, f465(mode 0) focus-button and
f730 gesture constructors,
including their original vtables and callbacks. Rectangles and registration
use f418/f426. Removal invokes unchanged f370 and its f2444 owner detachment.
No JavaScript ownership, hit-test, release, or contact-removal algorithm is used.

The JSON report contains forty-two cases: independent signed-i64 contacts,
cross-target end, outside end, move out/back, same-frame tap, multi-frame hold,
cancel-as-end, missing start, target destruction, overlap ordering, distinct
click/gesture owners, and growth beyond five inline target IDs and thirty-two
inline contacts, current-geometry release testing, stale registrations,
registration reordering while held, and blur with active and pending contacts.
The gesture cases also cover gesture-only targets acquiring both owners,
frontmost gesture and button reordering, frame-start rather than event-start
history, independent owner destruction, stale gesture owners, current-geometry
release, gesture-vector growth, and ordinary mouse input on gesture targets.
Each frame includes every target's active/released/gesture
IDs, generation and mouse fields, plus contact positions, flags and owner
references.

The vector-growth case reaches the original large-copy import `a.Ka`. The
probe checks the original `client.js` SHA-256, verifies its exact function body
at line 241, and evaluates that unchanged function in a context containing only
the heap view. This is the original `P.copyWithin(a,b,b+c)` runtime bridge, not
a JavaScript touch-routing reference implementation. All other imports fail.

## Blur And Browser Collection

The optional `blur` operation invokes the unchanged original `xg` export
(f6977). Its held-key/mouse loop releases previously held entries, retains
pending pressed edges, and does not touch contact storage or the queued touch
events. The retained blur case observes both existing contacts and an event
queued before blur. A real input teardown is a separate operation in the
high-level candidate.

Static event-boundary evidence is independent of the routing slice: the
original touch callback f3041 converts the DOM identifier to signed int32,
then stores it as signed i64; CSS-relative signed-int32 coordinates are
normalized in f64 and queued in f32. End and cancel use the same end path.
Touch device registration happens even with an empty changed-contact list.
Startup disables synthesized touch mouse with `SDL_TOUCH_MOUSE_EVENTS="0"`.
The candidate browser host forwards these typed values; it does not route
contacts or create mouse edges.

## Candidate Differential

`touch-routing-probe.mjs` compares the high-level button/gesture registry
against these original observations frame by frame:

```sh
node --test tests/client/touch-routing-probe.test.mjs
```

The retained native, ASan/UBSan and pinned Emscripten v4 reports each contain
90 frames and zero mismatches:
`reports/client/touch-routing-differential-{native,sanitized,sdk}-v4-20261230.json`.
They compare independent target active/completed/gesture counts, contact counts,
current/stale generation, contact and gesture ID ordering, both owners,
current/previous coordinates as float32 bits, newly-started flags, and ordinary
mouse edges and hover. Absolute generation values and timestamps are excluded.

The subsequent wheel/focus reports supersede that bounded frame count:
`reports/client/focus-wheel-routing-{native,sanitized,sdk}-20261230-v1.json`.
Each has 42 scenarios / 159 frames and zero mismatches. They additionally
compare independent click, wheel and non-text focus identities and target
keyboard-down/pressed flags. Cases cover frontmost eligible wheel ownership
behind a non-wheel button, reordering, boundaries, stale registrations,
destruction, vector growth, touch independence, all three activation keys,
held/edge separation, Escape before reacquisition, touch-begin focus and
touch-physics mouse suppression.

Non-text focus is not keyboard-down. The fixture installs an already-cached
desktop/touch selector and a non-text query cache, not a reimplementation of
selector production or DOM focus. Production uses explicit typed capabilities;
mutating eligibility callbacks remain outside this boundary.

A gesture-capable target is also a valid click/mouse target. A front button
can own the click while a back gesture target owns the gesture, but a front
gesture target owns both. The previous position is captured at frame start,
not before each move event. WAT lines 745168-745177 confirm the history copy;
all expanded cases execute the original unchanged instruction slice.

The browser integration tests additionally cover title buttons, toolbar,
Changelog close, Settings tabs/checkboxes and nickname submission in both
diagnostic and release configurations. They do not establish complete
homepage input equivalence.

## Limits

- SDL/browser event collection before instruction 2365 is omitted.
- Pinch-distance accumulation after instruction 4063 is omitted.
- Text focus, IME and selector-cache production are not accepted; only
  non-text focus is exercised in the balanced continuation.
- Rendering, target-list swapping, cursor host effects and gameplay are omitted
  from the original instruction-slice observer.
- Rectangles are registered explicitly without an outer clipping path.
- The existing original cached clock is supplied deterministically. Only the
  verbatim original `a.Ka` large-copy bridge is accepted; all other imports fail.
- REA was unavailable. Static boundaries were independently checked with the
  retained WABT decompile/WAT and instruction index; runtime results come from
  executing the original bytes in Node's WebAssembly engine.
