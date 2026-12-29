# SDL2 Browser Library Evidence

This is an independent library fixture, not homepage acceptance. It does not
execute or alter the original client, add application UI, contact authorization
services, or change the production CMake source list. The fixture's colored
rectangles exercise SDL's software surface, not the recovered game's renderer.

## Reproduce

From the repository root:

```sh
node tools/client/recovery/library-browser-probe.mjs --build \
  --candidate build/client/library-browser-fixture \
  --out reports/client/library-browser-20261229
node --test tests/client/library-browser.test.mjs
```

The build requires the already-cached official SDL2 port archive at
`build/client/library-reuse-20261228/cache/ports/sdl2.32.10.zip`. It verifies its
SHA-512 against the installed official port metadata before compiling. No library
download occurred in the recorded run. A loopback listener and Chromium process
must be allowed by the execution sandbox. `WORLD_BROWSER` selects another local
browser executable; all page requests remain restricted to the fixture origin.
The browser, contexts, and HTTP server are closed on success or failure.

The manifest records the compiler executable hashes from
`client/toolchain-lock.json`, official SDL source hashes, archive and linked
library hashes, Emscripten glue hashes, Playwright source hashes, build arguments,
and output asset hashes. The runner validates those asset identities before
serving them. Assertion failures retain a failed device observation in
`report.json` instead of silently dropping that device.

## Recorded Result

Recorded on December 29, 2026 with Emscripten `6.0.10-git`, its official SDL2
`2.32.10` port, Playwright `1.49.1`, and Google Chrome `159.0.8154.113`.

| Viewport | DPR | SDL Logical Surface | Canvas Pixels | Result |
| --- | ---: | --- | --- | --- |
| Desktop 960x640 | 1 | 960x576 | 960x576 | passed |
| Desktop 960x640 | 2 | 960x576 | 1920x1152 | passed |
| Mobile 390x844 | 2 | 390x780 | 780x1560 | passed |

Each page reserves 64 CSS pixels for an external DOM input. Initial and resized
logical/pixel dimensions match the canvas's CSS size and device pixel ratio.
Resize round trips pass at 912x604 desktop and 342x808 mobile viewports.
Screenshots were visually inspected at all three sizes. Canvas-pixel checks
confirm opaque, nonbackground content and changed pixels across advancing frames.

Observed and asserted behavior:

- One trusted mouse move, down, and up produces exactly one corresponding SDL
  event at the same CSS coordinates, at both device pixel ratios.
- Trusted `c` keyboard input yields scancode 6, keycode 99, one down/up pair,
  and one text event. ASCII `Cafe` yields four text/down/up events.
- A DOM input outside the canvas accepts `outside` without generating SDL
  keyboard or text events because the official keyboard-target hint is
  explicitly set to `#canvas`.
- Repeated A down yields repeat flags `0,1`. Real tab switching produces trusted
  window blur/focus and SDL focus-lost/focus-gained. Blur clears the held key and
  produces SDL A up without waiting for a browser key-up.
- Playwright normally forces focus through
  `Emulation.setFocusEmulationEnabled(true)`. The probe explicitly disables this
  automation setting before switching tabs; it never dispatches fabricated DOM
  blur/focus events.
- Pixel-mode DOM wheel values map through the official backend's division by
  100 and Y sign inversion. This browser/driver emits DOM deltaY 100 at DPR1 and
  50 at DPR2 for the same automation command. The native preciseY values are
  therefore -1 and -0.5. SDL's integer wheel accumulator yields -1 and 0 for
  these first events; the fixture compares against the observed DOM values.
- A trusted mobile tap produces exactly one SDL finger-down/up pair at
  normalized coordinates `(120/390,160/780)`. Official hints disable both
  touch-to-mouse and mouse-to-touch conversion; no duplicate mouse pair occurs.
- One JS-owned rAF loop polls SDL. A second start is rejected, pending rAF
  count never exceeds one, native frame count equals callback count, and no
  duplicate rAF timestamps occur. SDL does not install a second frame loop.
- `SDL_StopTextInput`, RAII `SDL_DestroyWindow`, and `SDL_Quit` leave
  `SDL_WasInit(0)==0`, canvas dimensions zero, no pending rAF, and no later
  native frame/event-counter changes after further trusted input.

## Listener Ownership

The fixture audits listener identity, registration stack, target, and removal
without substituting its callbacks. All 20 SDL HTML5 event listeners are removed
by window destruction. Seven audited listeners remain, but they have separate
owners:

| Owner | Remaining | Source |
| --- | ---: | --- |
| SDL HTML5 callbacks | 0 | `SDL_emscriptenevents.c:959-1047` |
| Emscripten Browser module | 1 | `src/lib/libbrowser.js:152` |
| Playwright hit-target interception | 6 | injected `_setupHitTargetInterceptors` |
| Unclassified | 0 | none |

The single SDK listener is `document:pointerlockchange`, registered by
`Browser.init()` when creating the software-surface context. It is not tracked
by `JSEvents` and is not removed by `SDL_Quit`. The six automation listeners are
window mousemove, touchstart, touchend, touchcancel, mousedown, and mouseup.
Their stacks identify `addHitTargetInterceptorListeners`, which is independently
present in the retained Playwright source. No fixture cleanup workaround removes
either category. Complete Emscripten-module teardown is therefore not established.

## Reuse Boundary

The official port is a verified candidate for mouse, keyboard, touch, focus,
resize, and DPR handling under this pinned SDK. Use `--use-port=sdl2`, keep one
frame-loop owner, poll semantic `SDL_Event` values, and explicitly select the
keyboard target. Do not also register another application's callbacks for the
same inputs.

Production replacement still requires an original-client differential for key
mapping, edge clearing order, focus policy, wheel units, touch policy, and frame
timing. The fixture's software-surface renderer must not replace the recovered
draw commands. SDL canvas-size/context ownership must be reconciled with the
existing renderer before integration. SDL's module-global event ownership and
the retained SDK pointer-lock listener also prevent claiming arbitrary repeated
module creation/destruction is clean.

IME/composition, paste, mobile soft keyboards, non-ASCII text input, audio,
pointer lock/fullscreen, multiple windows, WebGL, Skia, and original-client
animation equivalence are unverified. The SDL backend's keypress text path alone
does not establish the original text editor's complete behavior. Neither fixture
success nor the port version identifies the version used by the frozen client.

Artifacts:

- `build/client/library-browser-fixture/manifest.json`
- `reports/client/library-browser-20261229/report.json`
- `reports/client/library-browser-20261229/desktop-dpr1.png`
- `reports/client/library-browser-20261229/desktop-dpr2.png`
- `reports/client/library-browser-20261229/mobile-dpr2.png`

The independent browser regression test passed. No production integration has
been made by this probe.
