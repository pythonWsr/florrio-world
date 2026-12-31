# Homepage Focus And Dropdown Input

This is a bounded local WABT/static audit of focus routing, dropdown activation
and deferred popup input clipping. It is not complete homepage, text-input,
browser or authorization acceptance. No current server implementation is an
authority for these findings.

## Original Authority

Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.

| Artifact | SHA-256 |
| --- | --- |
| `reference/52618cae/client.wasm` | `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42` |
| `reference/52618cae/client.js` | `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef` |
| `/private/tmp/florr-client-52618cae.dcmp` | `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e` |
| `/private/tmp/florr-client-52618cae.wat` | `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5` |

The function numbers, byte addresses, table slots and original field offsets
below are analysis coordinates only. They must not become production object
layouts. The evidence is ordinary local WABT output and the original-only
`agent/client-analysis/out/index.sqlite`, not REA Evidence.

## Focus Is Not Keyboard Down

The original has a global focus owner separate from each target's keyboard-down
and keyboard-pressed flags. Acquiring focus does not set either keyboard flag.
The field historically called `focused` by the touch fixture is the
keyboard-down flag, not the global focus identity.

| Original Boundary | Exact Anchor | Observed Static Contract |
| --- | --- | --- |
| Touch begin focus | f1925 instructions 3490-3567, `0x19f839..0x19f8f0`; decompilation 316075-316125 | The selected click owner may acquire focus. A different eligible owner is checked a second time before replacing the previous owner. Ineligible or absent click ownership clears previous focus. A second eligibility check that becomes false retains old focus. |
| Escape | f1925 4298-4323, `0x19fef2..0x19ff3a` | Release text focus if applicable, clear old keyboard-down, then clear global focus. This runs before desktop primary-press focus routing. |
| Desktop focus | f1925 4360-4467, `0x19ff96..0x1a009d` | Only the desktop route with a primary-pressed edge changes focus. The route requires the cached selector to be false and `(!touchDevice && touchCount <= 0) || desktopOverride`. Otherwise existing focus is retained before generation validation. |
| Keyboard activation | f1925 4463-4506, `0x1a008f..0x1a0104` | A focused current-generation target receives keyboard-down and keyboard-pressed together on an activation pressed edge. If all activation keys are no longer held, keyboard-down alone is cleared. |
| Stale target cleanup | f1925 4953-4963, `0x1a04e8..0x1a0509` | The shared focus cleanup clears old keyboard-down and global focus, including the stale-generation branch. |

The activation keys are SDL scancodes 40, 158 and 88: Return, Return2 and
keypad Enter. The pressed array starts at 5774512 and the held array at
5774000. Escape is scancode 41. These numeric coordinates are probe-only.

An Escape edge and desktop primary press in the same frame can therefore
clear old focus and acquire a new target later in that frame. A touch-physics
mouse path alone does not acquire focus.

Replacing a target performs the old text-release action when its text query
requires it, clears the old keyboard-down flag, and assigns the new global
owner. It does not synthesize a keyboard press for the new owner. Ordinary
focus routing does not invoke the dropdown departure callback.

## Closed Dropdown Enter Ordering

The popup renderer alone is insufficient to recover Enter behavior. The
closed-control renderer f2019 performs Enter commit and focus advance.
This qualifies the popup-only keyboard statements in
[Settings Dropdown Evidence](settings-dropdown-evidence.md): f3686 changes
remembered hover with Up/Down, while f2019 can separately commit that hover.

For analysis, f2019 receives the main control, which is eight bytes after its
wrapper. Its recognized focus family is the main control, popup scroller and
two scroller thumbs. It tests the main control's keyboard-pressed flag even
when a descendant is the current focus owner.

The exact order is:

1. Register the main control. If the options are empty and main is focused,
   clear it and invoke its departure callback.
2. If initialized remembered hover is out of range, clamp it to the final
   option.
3. If global focus belongs to the four-owner family and the main control has a
   keyboard-pressed edge, commit initialized hover to selected, then seek the
   next eligible focus target.
4. Apply Escape cleanup through f1445.
5. If the expanded latch was already set, a current-generation main
   primary-pressed edge, newly-started owned click contact, or main
   keyboard-pressed edge calls f1445. If the latch was not set, set it and do
   not take this close-on-activation branch on the same invocation.
6. If live focus is outside the family, reset hover initialization. The row
   renderer f2020 queues the popup only while live focus is still in the
   family.

| Operation | f2019 Instruction / Byte Anchor |
| --- | --- |
| Four-owner focus membership | 174-195, `0x1bc62f..0x1bc659` |
| Main keyboard-pressed gate | 198-200, `0x1bc65e..0x1bc663` |
| Hover commit | 205-206, `0x1bc66d..0x1bc671` |
| Next-focus scans | 208-335, `0x1bc676..0x1bc77b` |
| Candidate recheck and replacement | 342-374, `0x1bc789..0x1bc7dd` |
| Escape cleanup | 376-380, `0x1bc7e1..0x1bc7ed` |
| Expanded activation close | 383-482, `0x1bc7f3..0x1bc8c0` |
| First expansion latch | 487, `0x1bc8ca` |
| Hover initialization reset | 518, `0x1bc90a` |

The next-focus scan uses the previous registry order, not only the immediately
adjacent registration. The first pass skips entries until the current owner,
then tests subsequent targets' eligibility. Ineligible targets do not stop
the scan. A second pass wraps to the beginning and stops when it reaches the
current owner again. The first eligible candidate is checked a second time
before replacement. If the owner is absent from that registry, neither pass
starts testing candidates. Repeated current-owner identities can end the
search early. Eligibility callbacks are followed by re-reading global focus.

f1445 tests the four identities sequentially and re-reads global focus after
each departure callback. It clears only a matching related owner. Therefore
an Enter advance to an external eligible target survives subsequent dropdown
cleanup; Enter must not unconditionally clear global focus. A descendant's
keyboard-pressed edge alone does not commit because f2019 reads the main
control's flag.

The expanded byte is a latch, not the live popup visibility predicate. After
an Enter advance outside the family it may remain set until the next draw,
although hover initialization is already reset and no popup is queued. The
high-level model must preserve the close-on-next-activation distinction rather
than infer keyboard-down from focus or latch state.

f1445 evidence: decompilation 238712-238750; WAT 485880-486040.

## Newly Activated Pointer List

f837 produces new activation identities, not a held-contact list. A
current-generation target with primary-pressed prepends the mouse sentinel
`-1`. It then follows the target's click-contact ordering and appends only
contacts still retained globally whose newly-started flag is true. The
generation condition gates the mouse sentinel, not the later contact loop.

| Boundary | Exact Anchor |
| --- | --- |
| f837 generation and mouse edge | Instructions 7-24, `0x0912a9..0x0912d2` |
| Retained contact / newly-started check | f837 72-94, `0x091338..0x091361` |
| Append qualifying contact | f837 156-168, `0x0913e0..0x0913f6` |
| Popup consumes activation list | f3686 1339, `0x34cc2c`; first element 1409-1421, `0x34ccd2..0x34cced` |
| Mouse still-held check | f3686 1423-1426, `0x34ccf0..0x34ccf9` |
| Retained touch lookup | f3686 1439-1478, `0x34cd1c..0x34cd6d` |
| Row hit, related focus cleanup, selected store | f3686 1489-1496, `0x34cd86..0x34cd95` |

The popup only examines the first activation-list identity. A mouse sentinel
also requires the primary button to remain held. A touch identity must still
exist in retained contacts. An inside row hit immediately calls f1445 and
updates selected; it does not wait for release. Hover and remembered keyboard
row only affect highlighting when no qualifying selection occurs.

The popup scroller f641 independently retains one drag identity. It validates
that the mouse is still held or the touch still retained, and can keep
dragging without a new activation edge. It does not call f837 or repopulate
the new-activation list. Relevant drag block: instructions 430-756,
`0x064c3a..0x064f1b`.

## Deferred Popup Clip Ownership

The three Settings wrappers share a popup queue. Construction assigns that
queue to each wrapper. f2020 stores the transformed anchor and appends the
wrapper only if its focus family still owns focus.

The queue's actual dispatcher is in f3969, after the Settings page renderer
f2186 returns. Wrapper vtable 4552652 has slot 2 equal to table index 16881,
which resolves to f3686. The dispatcher detaches and clears the current queue
before drawing, drains every detached entry in order, frees that batch, then
repeats if drawing appended more entries.

| Layer | Exact Original Evidence | Input Clip |
| --- | --- | --- |
| Settings outer scope | f3969 74128-74140, `0x3c8f6c..0x3c8f8d`, calls f680 with `!active || opacity < 0.9` | Save incoming optional clip; gate input while inactive or fading. |
| Settings page draw | f3969 74471-74477, `0x3c9328..0x3c9338`; f2186 restores through f530 at instruction 535, `0x1e9c83` | Page-specific input scopes are restored before popup dispatch. |
| Deferred dispatcher | f3969 74529-74640, `0x3c93cc..0x3c94ca`; indirect calls at `0x3c9421`, `0x3c946e`, `0x3c9482`, `0x3c9496`, `0x3c94aa` | The Settings outer incoming/gated clip, not the page-scroller content clip. |
| Popup scroller update / registration | f3686 f641 call at `0x34c70e`; f641 calls f426 at `0x06486d` | Registers before the popup-specific clip is installed, using the incoming outer clip. |
| Popup content clip | f3686 f640 call at `0x34cb18` | Install popup viewport intersected with incoming optional clip. |
| Popup rows and thumbs | f3686 row-hit calls `0x34ccbf`, `0x34cd86`; f639 at `0x34d0f6` | Row point checks and thumb registrations run while popup clip is active. |
| Popup restoration | f3686 f530 at `0x34d0ff` | Restore incoming optional clip. |
| Outer restoration | f3969 74646-74647, `0x3c94d8..0x3c94da` | Restore the scope preceding Settings and its popup queue. |

f680 is an input-suppression scope, not an implicit screen rectangle. With a
false gate argument it leaves the carried clip unchanged. With a true
argument it installs an empty path by constructing empty point, verb and
index containers and calling f530. The original carried clip begins absent.
Normal unclipped popup registration can therefore use no optional clip; an
invented full-screen rectangle is not equivalent at the boundary. Existing
outer suppression/incoming clip semantics must still be retained.

Within f3686 the popup viewport comes from the scroller's stored viewport
geometry, converted into a path by f519. f640 intersects that path with an
existing carried clip, or installs it when no clip exists. f426 intersects
each registered target with the carried clip, while f2018's point hit also
checks it. f639 registers the two thumbs under this active popup clip and
does not replace it.

Consequently, passing the Settings page's content clip to popup scroller
registration, popup row hits, or popup thumbs is incorrect. The popup scroller
gets the outer incoming clip; row hits and thumbs get the popup viewport
intersection with that same incoming clip.

Supporting decompilation: f426 104166-104380; f530 127280-127349; f639
141465-141907; f640 141909-142010; f680 145048-145230; f2020
331450-331540; f3686 533519-534118; dispatcher 586402-586476.

## Original Observer Boundary

For the existing unchanged f1925 touch observer ending at `0x19fcea`, the
complete balanced focus continuation is `[0x19fef0,0x1a05c4)`, instructions
4297 through 5043 inclusive. It begins with a block at depth 1 and ends
after its matching cleanup blocks at depth 1, immediately before instruction
5044. It includes Escape, selector caching, desktop focus, generation and
keyboard activation, and the complete text-cleanup branches.

The current non-text fixture can exercise the focus path with text-focus
cache zero, an explicit cached desktop/touch selector, no touch-device
override unless declared, and explicit held/pressed keys each frame.
f465 mode 0 enables the target eligibility flag; mode 1 disables it. The
fixture's non-text query avoids invoking unaccepted text-host infrastructure.
This describes an available observer boundary, not a new runtime result.

Reproduce a source slice from `agent/client-analysis`:

```sh
python3 index.py ../../reference/52618cae/client.wasm fn 1925 4297 747
python3 index.py ../../reference/52618cae/client.wasm fn 2019 174 214
python3 index.py ../../reference/52618cae/client.wasm fn 3969 74471 177
```

## Scope And Remaining Verification

The static focus order, Enter scan, new-activation boundary and clip ownership
are resolved for these original bodies. This audit did not run new tests,
change production code, execute full startup, accept text editing, or claim
browser equivalence. Original-body execution and candidate differential
coverage for these newly added focus/clip cases must be recorded separately.
Arbitrary path clipping remains broader than this rectangular popup boundary.

Related input and scroll recovery:
[Homepage Pointer And Touch Input](home-input-evidence.md) and
[Homepage Scroll Ownership](home-scroll-ownership-evidence.md).

## Subsequent Candidate Verification

The static audit above and the runtime comparisons below are separate evidence
types. The candidate uses named C++ fields, typed capabilities, container-owned
contacts and independent focus/wheel identities, not the original heap layout.

| Boundary | Native | ASan/UBSan | Pinned SDK |
| --- | --- | --- | --- |
| Original touch, wheel and non-text focus observer | 42 scenarios / 159 frames, 0 mismatches | Same | Same |
| Whole original closed-control consumer | 2,880 cases, 0 mismatches | Same | Same |

Reports:

- `reports/client/focus-wheel-routing-{native,sanitized,sdk}-20261230-v1.json`
- `reports/client/settings-dropdown-control-{native,sanitized,sdk}-20261230-v1.json`

The consumer corpus spans all three dropdowns, six focus identities, hover
initialization, expanded latch, mouse/keyboard/new-click activation, current
and stale generations, empty/single/next/wrapped/duplicate registration orders.
It supplies already-routed flags and contacts to isolate the consumer.
Dynamic eligibility callbacks that mutate focus remain unaccepted.

Exact diagnostic/release browser artifacts:
`build/client/home-focus-dropdown-{diagnostic,release}-20261230-v1`.
The retained suite passes 214/214, with no skips. Release offline/trusted touch
passes three viewports; natural Settings and Changelog checks each pass four
environments. Desktop Settings exercises repeated control press and
ArrowDown/Enter commit; phone uses held trusted touch for controls and rows.
These checks assert nonblank pixels and inspect screenshots, not original
whole-page pixel equality. Ready is never clicked.

The accepted report paths, artifact hashes, startup command and remaining
homepage/authorization gaps are recorded in [Client Recovery](../../../RECOVERY.md).
