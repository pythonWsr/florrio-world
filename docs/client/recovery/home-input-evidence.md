# Homepage Pointer And Touch Input

Date: 2026-12-30. This is bounded input recovery, not complete homepage or
authorization acceptance. Production still selects the frozen client.

## Original Authority

Frozen artifact: `reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
The local WABT decompilation is
`/private/tmp/florr-client-52618cae.dcmp`; its WAT counterpart has the same
basename. These are independent WABT/Node observations, not REA Evidence.
REA's previously recorded stale registration remains unresolved.

| Boundary | Original Evidence | Recovered Behavior |
| --- | --- | --- |
| Frame touch routing | f1925, decompilation lines 315930-316270; unchanged instruction slice `[0x19ee1d,0x19fcea)` in the retained probe | Begin chooses the last eligible button and an independent gesture owner; move retains those owners; end checks the original owner's current geometry and removes the contact. |
| Owner destruction | f370 calls f2444 | Forgetting a target nulls matching owners without deleting their contacts. |
| Browser collection | f3041, decompilation line 483881, table slot 1531 | Signed-int32 DOM identifiers extend to i64; signed-int32 CSS-relative coordinates normalize in f64 and queue in f32. Empty changed-contact callbacks still register the device. Cancel and end share the end path. |
| Touch mouse synthesis | Original startup SDL hint | `SDL_TOUCH_MOUSE_EVENTS="0"` suppresses compatibility mouse input. |
| Window blur | JS bridge 72, export `xg`, f6977; decompilation line 694272, WAT line 2126006 | Release held mouse/key entries, preserve pending pressed edges, and leave active contacts and queued touch events unchanged. |
| SDL focus/visibility | f3042/f3034, decompilation lines 483924/483565 | Focus releases keyboard and emits focus state; visibility emits shown/hidden state. Neither synthesizes touch-up. |
| Changelog close cursor | Root f3969 at decompilation lines 587559-587560 and 587963-587967; f759 at 154749; f470 at 118386-118398 | The custom-painted close uses generic button registration with pointer flag enabled. Vtable query f1574 returns that flag; text query f434 returns false. |

The blur observer invokes the real original export, not an implementation of
its loop. It observes two retained contacts and an event queued before blur.
The optional gameplay blur callback f3975 only sends current gameplay input
when a game connection exists; it does not clear touch ownership.

## High-Level Implementation

- `client/input/registry.*` owns typed signed-i64 contacts and caller-owned
  target references. Button and gesture owners are selected independently from
  reverse registration order; a contact may belong to both at once. Gesture
  targets expose typed current/previous points and newly-started flags, while
  button counts remain per target. A gesture-capable target can itself own the
  ordinary button and mouse input; capability is not a disjoint input mode.
  The previous point is captured once before the frame's queued events, so
  multiple moves retain the frame-start history. Geometry is resolved at release time;
  reordered registrations do not retarget an existing contact. Stale
  generations cannot activate a control.
- `client/browser/home_scene.*` queues typed normalized events and resolves
  current frame dimensions and fake-landscape orientation after resize.
  `blur()` and teardown `reset_input()` have distinct lifetimes.
- `client/browser/home_runner.mjs` only adapts changed DOM contacts, original
  coordinate conversion and device callbacks. It does not select targets or
  invent mouse edges. Mouse position and pending edges survive blur.
- Buttons, title, toolbar, Settings tabs/checkboxes, Account controls,
  Changelog close and nickname submission consume retained target completion.
  Native cursor selection reaches the canvas host with changed-value caching.

Production code does not use original heap locations, object-layout offsets,
manual vtables or a JavaScript routing reference. Raw original memory access
is isolated to analysis probes.

## Verification

The [original observer](../../../tools/client/recovery/touch-routing-evidence.md)
preserves all 7,572 original function bodies, data, globals and table. Twenty-six
original cases include independent contacts, overlap, current geometry,
split-owner destruction, stale registrations, growth beyond inline capacity,
ordinary mouse input on a gesture target and blur.
The button/gesture differential passes 90 frames with zero mismatches
under native, ASan/UBSan and pinned Emscripten:
`reports/client/touch-routing-differential-{native,sanitized,sdk}-v4-20261230.json`.
It compares contact and gesture ID ordering, both owner identities, float32
current/previous position bits, newly-started flags, mouse edges/hover, target
counts and current/stale generation. Timestamps and focus are excluded.

WAT lines 745168-745177 confirm the frame-start history copy. The reverse hit
loop in decompilation lines 316026-316105 assigns the first click target even
when its gesture callback succeeds; the expanded original scenarios execute
that unchanged branch rather than assuming gesture-only targets.

Focused runner/original/differential tests pass 50/50. The retained v5
diagnostic/release owner, runner and packaging tests pass 104/104:
`reports/client/home-settings-touch-retained-semantic-20261230-v5.log`.
The preceding full semantic suite passes standalone 31/31, browser 205/205,
core 30/30, all Emscripten core programs, and 12 intentional legacy skips:
`reports/client/home-touch-routing-semantic-20261230-v3-final.log`.
The complete original-probe group passes 113/113:
`reports/client/home-touch-routing-original-probes-20261230-v3-final.log`.
The native ASan/UBSan HomeScene test, including blur with active contacts,
and the Changelog lifecycle/close-cursor test also pass.

Release v5 browser reports:

| Check | Viewports | Report Directory Under `reports/client/` |
| --- | --- | --- |
| Trusted Chromium touch | 3 | `home-touch-routing-release-touch-20261230-v3` |
| Ordinary mouse | 3 | `home-touch-routing-release-mouse-20261230-v3` |
| Settings and command 43 round trip | 4 | `home-touch-routing-settings-release-native-20261230-v3` |
| Account operations | 4 | `home-touch-routing-account-release-native-20261230-v3` |
| Changelog operations | 3 | `home-touch-routing-changelog-release-native-20261230-v3` |
| Changelog close cursor and operations | 3 | `home-touch-routing-changelog-release-native-20261230-v3-cursor` |
| Local Guest/resume, reconnect and rejection | 3 | `home-touch-routing-network-release-native-20261230-v3` |
| Settings gesture scroll | phone | `settings-touch-browser-20261230-v5` |

Touch checks use trusted CDP changed contacts, including cross/outside ends,
out/back movement, independent fingers and cancel-as-end. They check
nonblank canvas pixels, screenshots, no synthesized mouse input, prevention
of cancelable start/end events and only two client artifacts. Noncancelable
CDP cancel events are recorded but cannot be asserted default-prevented.
This is candidate browser execution, not an original browser differential.
Local network tests are interoperability checks, never restoration authority.

## Artifacts And Reproduction

| Configuration | Directory Under `build/client/` | Wasm SHA-256 | JS SHA-256 |
| --- | --- | --- | --- |
| Diagnostic | `home-settings-touch-diagnostic-20261230-v5` | `7d4a5af9fe2809d1928bd107292fb274662a14b1db1bd45e32ae3e299fbb55e2` | `b9c43ba47d36a7d37d6dbde69da2514f14c1303858d76d7c0385a18225c4164b` |
| Release | `home-settings-touch-release-20261230-v5` | `652d5c7848e66f1bf69bcb4f807aa28c5043c2061742ae49a056d64c9301cea2` | `64bf39f2b1194a493b487d3a2e83c77ae143d69d342b0020245a14cf416e8d11` |

v1/v2 builds predate the final blur/cursor correction. Browser client delivery
remains generated `client.mjs` and `client.wasm`; the preview HTML is a launcher.

```sh
node --test tests/client/home-runner.test.mjs tests/client/touch-routing-evidence.test.mjs tests/client/touch-routing-probe.test.mjs
node tools/client/recovery/build.mjs --runtime browser --config release --out build/client/home-touch-next
node tools/client/recovery/home-browser-check.mjs --candidate build/client/home-touch-next --touch --out reports/client/home-touch-next
node tools/client/recovery/home-server.mjs --candidate build/client/home-settings-touch-release-20261230-v5 --native build/world_host_dev --port 0
node tools/client/recovery/settings-touch-browser-check.mjs --candidate build/client/home-settings-touch-release-20261230-v5
```

Manual reproduction: hold Guest without releasing; end outside to cancel;
start again, move out then back and end inside to activate. After Guest
login, open Settings, Account and Changelog. Hover Changelog close and verify
the pointer cursor; close and reopen without resetting its scroll position.
Do not click Ready.

Screenshots include
`reports/client/home-touch-routing-preview-20261230-v3.png`,
`home-touch-routing-release-touch-20261230-v3/phone-touch-pressed.png`,
`home-touch-routing-changelog-release-native-20261230-v3/desktop-opened.png`
and the other report directories above.

## Remaining Work

Independent gesture ownership is implemented and included in the candidate
differential. Settings popup and scrolling now consume registry-owned gesture
contacts, but full focus and multi-controller semantics, text/hidden cursor
overrides, pointer lock, arbitrary path clipping and full original input
traversal remain open. Seven page owners
and complete original authorization also remain missing. None of these
bounded results permits switching the production frozen client.

## Scroll-Ownership Continuation

The subsequent `home-scroll-ownership` candidate corrects the Account root
and shared scroll consumers. Account has no original scroller; its invented
scroll state/body Canvas clip are removed and touch content is centered.
Settings and Changelog use only real registry-owned gesture IDs for content
drag, preserve mouse hover/click, and disable thumb interaction in touch
physics. Changelog now receives the shared input facts/reconciled control
mode independently of its device-sizing enum.

[Homepage Scroll Ownership](home-scroll-ownership-evidence.md) records the
decompilation/WAT anchors, candidate tests and unresolved focused-input/
wheel-owner gates. Final artifact hashes and passing browser reports are in
`RECOVERY.md`. Earlier v5 artifacts and reports above remain historical;
they do not include these corrections.
