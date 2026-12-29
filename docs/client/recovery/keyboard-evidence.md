# Keyboard Input Recovery

This is a bounded semantic input module and optional Emscripten HTML5 host
binding. It creates no display surface and does not install or replace the
production client. It does not execute the frozen client.

## Static Source

The target is build `52618caec8c835bda88ce34c17aa6214ef3f7f84`,
`reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
The decoded WAT has SHA-256
`0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
The existing independent REA identity is retained in
`static-evidence.json`; this slice uses ordinary static WAT/data inspection,
not new REA execution evidence or a runtime comparison.

`f3039` (WAT lines 1347297-1347526) reads the original Emscripten keyboard
event's DOM `keyCode`, rejects values above 222, and looks up an ordered
223-element unsigned 32-bit scancode table. The table's original byte sequence
has SHA-256
`6a3932f2670dc42d2d1ad0322372b797da092de3548b899b7b5b97d274dab9fe`.
The candidate stores those scancode values as immutable typed data, not frozen
addresses. The original JS `Nb` callback supplies `event.keyCode`, `key`,
`location` and other event fields.

For zero keyCode, the exact `SoftRight` key maps to 270 and `SoftLeft` to 271.
Other unmapped values do not dispatch. Right-side location changes scancodes
224-227 to 228-231; keypad location remaps number, Enter and navigation
scancodes through the explicit `f3039` branch table. It does not substitute the
browser `code` string or assume the current keyboard layout.

The homepage mappings are `C` 67 to native 6, `X` 88 to 27, `Z` 90 to 29,
and Escape 27 to 41. Alt maps to 226 or 230 by location. Those values are the
inputs expected by the existing home toolbar and localization contracts.

`f1134` (346788 onward) owns native platform keydown/keyup and repeat-event
construction before application dispatch. This module does not reconstruct
its full SDL event queue, modifier mask, event filters, source merging or
window-management side effects. Instead its typed `KeyEvent` is the input to
the application-owned state transition proven in `f1927`.

## Owned State

The keyboard part of `f1927` (751942-752034) consumes keydown 768 and keyup
769, normalizes right Shift 229 to 225, and permits indices through 511.
First keydown sets held and one-frame pressed. Further keydown while held
does nothing. Keyup sets one-frame released only for a held key. Press and
release can both be true in one frame, including a down/up/down sequence;
the transition does not clear the opposite edge.

At the `f1925` frame tail (751538-751542), the two contiguous 512-item edge
arrays are cleared while held remains. `Keyboard::finish_frame` names that
boundary. Callers must run it after the input consumers and rendering, not
before sampling the edges. The browser `FrameLifecycle` now invokes
`client_keyboard_finish_frame` after the supplied flush callback, and
`initialize`/`client_runtime_reset` clear the keyboard state in the browser
runtime.

The exported original window-blur function `xg` resolves to `f6977`
(2126005-2126058). It clears held and marks released for each formerly held
item, retaining existing pressed edges. Original JS invokes it for window
blur and hidden visibility changes. `Keyboard::release_all` preserves that
behavior. `reset` is the separate complete lifecycle reset.

The core uses a fixed 512-item `std::array`; event dispatch has no allocation,
hash lookup or frozen linear-memory dependency. Native input outside the
array is rejected without narrowing the identifier.

## Browser Binding

`client/host/keyboard_runtime.cpp` binds generated Emscripten HTML5 keydown,
keyup, blur and visibility-change callbacks only when explicitly attached.
The callbacks translate named event fields into the typed model. Attachment
is idempotent, failed attachment rolls back the module's registrations, and
detachment unregisters them and releases any held state. The detach release
is candidate lifecycle policy, not an observed frozen detach function.

The callbacks return false and do not change `preventDefault`, construct
text inputs, or automatically activate a toolbar page. The original global
capture policy, text-input focus, page/focus gates and complete SDL queue are
not recovered here. Root integration must apply those gates before consuming
pressed shortcuts. The host's window event target is an explicit optional
candidate integration boundary, not a claim that every original event
registration/filter has been restored.

## Candidate Verification

`tests/client/keyboard-core.test.cpp` covers the homepage keys, left/right
modifiers, all evidenced keypad remaps, zero-key special names, malformed
identifiers, repeat suppression, same-frame opposing edges, right-Shift
normalization, separate Alt keys, blur, frame-tail clearing and lifecycle
reset through the independently compiled core.

`tests/client/keyboard-runtime.test.mjs` invokes the generated browser module,
including native APIs and actual Emscripten callbacks on mock EventTargets.
It covers all four homepage shortcuts, repeat keydown, keyup, blur, visible
versus hidden transitions, idempotent attach/detach and listener removal.
Mock EventTargets do not establish trusted browser input or complete
homepage behavior. No original/candidate comparison is performed.
