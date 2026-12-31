# Homepage Scroll Ownership

Date: 2026-12-30. These corrections use original static control flow and
candidate core/browser tests. They do not establish an original/candidate
whole-page pixel differential or complete homepage acceptance.

## Original Authority

Original `52618cae/client.wasm` SHA-256:
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
The local WABT decompilation and WAT identities are recorded in
[Account Page Evidence](account-page-original-evidence.md).
REA is unavailable; the observations below are not REA Evidence.

| Boundary | Decompilation Lines | Absolute WAT Lines | Observation |
| --- | --- | --- | --- |
| Account touch root | 590560-590721 | 1761167-1761357 | Panel/header, measurement, two-axis body centering, direct content rendering. |
| Account desktop root | 590765-590943 | 1762198-1762399 | Logical visibility test and direct body rendering below header. |
| Changelog scroller | 588058 | 1750595+ | Shared function 641, separate from later scrollbar function 639. |
| Changelog config | 586883-586891, 586983-586993 | Root construction | Width-fit, zoom disabled, padding values 8,0,8,-1,-1, scale cap 1. |
| Physics predicate | 142132-142152 | 157231-157279 | Mobile UA or available touch with desktop controls disabled. |
| Capture gate | Function 641 | 157280-157432 | Exactly one gesture pointer; preserve its actual signed-i64 ID while live. |
| Wheel | Function 641 | 158161-158231 | Desktop physics, wheel owner hit, and no current-generation held/touch/keyboard-down suppression. Focus identity alone is not keyboard down. |
| Thumb interaction | Function 639 | 155485-155535 | Disabled in touch physics; existing thumb capture is cleared. |
| Touch-list insertion | 316008-316024 | 745490-745569 | Real touch begin appends the gesture ID; ordinary mouse routing does not. |

The Account renderer/measurement direct-call closure
2230/1215/2043/1214/1498 contains no shared scroller 641/639/640/2223
and no body rectangle/Canvas clip 449/513. These bodies contain no indirect
call sites. This is a bounded static closure, not a claim about unrelated
Account startup or authorization paths.

## Corrections

`AccountPage` no longer invents wheel/drag scrolling, a touch ID zero,
a zero-valued animation clock, or a body Canvas/input clip. Touch body
content is centered by `(available - measured) / 2` on each axis; the
existing per-child logical visibility checks remain. Its compatibility
snapshot reports a constant zero scroll offset. Constructor and frame
receive the same shared global layout predicate as the original root
(decompilation 590463-590481), not a device-size approximation. Unused
mouse/keyboard/wheel parameters are removed from its frame interface.

`ChangelogPage` owns a gesture-capable target. Both layout classes register
it, and only the registry's real owned touches can enter content capture.
Moving outside preserves ownership; a second finger removes the sole-touch
capture; owner release detaches it without deleting a live contact.

The browser supplies the shared Settings input facts and reconciled mode:

```cpp
touchPhysics = mobileUA ||
    ((observedTouch || touchDeviceCount > 0) && !desktopControls);
```

Device sizing is independent. Mouse position, hover and click remain live
in either mode. Mouse dragging content no longer fabricates a gesture.
Wheel is restricted to the content hit region and desktop physics; thumbs
are not interactive in touch physics. The same unjustified mouse-drag
fallback and thumb-mode mismatch were removed from Settings, which uses
the same original scroller.

The existing numerical scroll/capture/thumb modules are reused. No
production heap offsets or replacement standard-library implementation
were introduced.

## Verification Boundary

Independent `account-page`, `changelog-page` and `inventory-owned-types`
core programs pass native ASan/UBSan and pinned Emscripten. Changelog tests
cover large positive/negative signed-i64 IDs, outside movement, two contacts,
release detachment, desktop real touch, ignored touch-mode wheel, accepted
desktop wheel and no mouse content drag. Account checks no gesture
registrations, ignored wheel/drag and complete target release.

The browser checker now uses trusted CDP touch on phone and touch-capable
desktop, checks contacts and outside movement, rejects mouse content drag,
checks nonblank pixels and records screenshots. It retains desktop wheel,
unread acknowledgement, close/reopen, resize, storage and two-artifact
assertions. Ready is never clicked. Final artifact/report results are
recorded in `RECOVERY.md`; the test implementation alone is not a pass.

The subsequent focus/dropdown batch replaces geometric wheel checks with the
registry's independent reverse-arbitrated wheel owner. Direct suppression is
current generation and `(primaryDown || activeTouches || keyboardDown)`;
merely owning focus does not suppress wheel. Non-text focus and the distinct
keyboard-down/pressed flags have 42 original scenarios / 159 frames with zero
mismatches on native, ASan/UBSan and the pinned SDK. Dropdown control behavior
has a separate 2,880-case whole-original differential on all three targets.
See [Focus And Dropdown Input](home-focus-dropdown-evidence.md).

Remaining gaps include mutating capability callbacks, complete text/input
traversal, arbitrary clip paths and original fixed-time visual comparison.
Seven page owners and complete original authorization remain unrecovered.
