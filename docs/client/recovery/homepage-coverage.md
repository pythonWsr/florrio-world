# Homepage Coverage

Current session/transport candidate is undergoing concentrated verification;
see repository-root `RECOVERY.md` for exact retained artifact status.
Date: 2026-12-31. This inventory describes the explicit browser target, not all
legacy standalone source files or an assertion of original equivalence.

## Pages

| Page | ID | Current Browser Boundary | Still Required |
| --- | --- | --- | --- |
| Settings | 1 | Four tabs, checkboxes, dropdowns, Credits, scrolling, local persistence and Realm reconnect preparation have bounded original probes and natural browser checks. | Complete original visual/input/focus/lifetime acceptance. |
| Account | 2 | `AccountPage` calls `AccountContentRenderer`; header, providers, PIN state, sign-out and typed Discord/Apple navigation are wired. Original root evidence removes the invented scroller/body Canvas clip, restores touch-body centering and shares the global layout predicate. | Complete Passkey action ownership, startup/account lifecycle and original authorization equivalence. Natural Guest has no PIN, so natural PIN reveal is unverified. |
| Changelog | 3 | Parser, panel motion, wrapped content, real gesture-owned touch scrolling, independent wheel owner, keyboard edge/held suppression, close/reopen, unread acknowledgement and shared source ownership are wired. Physics consumes shared input facts/mode, independently of device sizing. | Complete original page/input/pixel equivalence and full controller traversal. |
| Inventory | 4 | Toolbar selection plus isolated owned/used counts, localized type order, search, persistent content stores, cell-scale prefix, type/rarity layouts, shared card lifetime/dirty state/motion, title and quantity drawing, compact formatting, rarity palette, badge renderer and twelve-category background/frame/cache owner have original comparisons. No page owner consumes them yet. | Integrated card/cell renderer, global shared-surface eviction, live petal renderer/configuration, remaining invalidation callers, tooltip drawing, group-backdrop rendering, full page owner, input/equip/drag operations and lifecycle. |
| Craft | 5 | Toolbar metadata, icon and page selection only. | Full page owner, rendering, operations and lifecycle. |
| Gallery | 6 | Toolbar metadata, icon and page selection only. | Full page owner, rendering, operations and lifecycle. |
| Talent | 7 | Toolbar metadata, icon and page selection only. | Full page owner, rendering, operations and lifecycle. |
| Shop | 8 | Toolbar metadata, icon and page selection only. | Full page owner, rendering, operations and lifecycle. |
| Guild | 9 | Toolbar metadata, icon and page selection only. | Full page owner, rendering, operations and lifecycle. |
| Achievements | 10 | Toolbar metadata, icon and page selection only. | Full page owner, rendering, operations and lifecycle. |

Toolbar entries and parsed profile data do not establish working pages.
Older evidence paragraphs describing Account's renderer as unwired refer to
earlier artifacts; the current browser source list and `AccountPage` supersede
that integration status, not the older subsystem evidence itself.

## Shared Owners

| Area | Implemented Boundary | Missing Acceptance |
| --- | --- | --- |
| Startup/title | Single Emscripten owner, embedded font/icons, title/login choices, natural Guest, nickname and bounded Passkey prompt. | Whole original homepage startup/order and all failure branches. |
| Background | Original extracted grass assets and scrolling motion; six floating circle paths (types 1, 2, 5, 7, 10, 12) are wired after grass and before title, using logical viewport coordinates, profile inventory and the shared clock origin. Both browser artifacts pass original-command/RNG owner comparisons. | Other eligible petal constructors/renderers, secondary biome background and full-scene/shared-RNG ordering. Unsupported eligible inventory explicitly stops the petal frame without mutation, not fallback or filtered probabilities. |
| Toolbar | Layout, categories, selection, shortcuts, tooltips, icon drawing, QQ eligibility and Changelog emphasis. | Complete page-specific title/count/visibility/pulse providers and original traversal. |
| Input | Typed signed-i64 contacts independently retain click and gesture owners. Wheel and non-text focus are independent identities, with keyboard held/edge state. Settings/Changelog consume routed scroll facts; dropdowns own control/scroller/two-thumb focus, Enter commit/advance, first-new-click row selection and deferred-popup clips. Device registration, observed touch, physics mode and sizing are distinct. Blur retains touches/queued edges; native pointer/default cursor reaches the canvas. | Mutating eligibility callbacks, shared text focus/IME, arbitrary path clipping, text/hidden cursor overrides, pointer lock and full multi-controller acceptance. Bounded probes/browser checks are not complete homepage input equivalence. |
| Storage | Shared native availability/positive cache for Settings, OAuth and Changelog, with typed browser effects. | Remaining original consumers and browser failure modes. |
| Networking | Discovery and terminal probes, Hello/profile/snapshot readers and native Guest/resume interoperability. World view references retain pending complete identities across missing/deleted targets. Command 92 writer, command 28 owner/parser and stored-account startup owner have isolated original comparisons. | Trusted stored-record verification capability and browser integration, command 92 browser ownership, required persistence/resource capabilities and complete original authorization sequencing. |
| Session/world | Queued playback, frozen per-snapshot decode clock, scene transitions/latches and view-wire camera animations have typed owners connected to the browser. Current tick/ack apply on consumption; physical receipts precede logical consumption. | Complete map/resource ownership, final camera, world commands, transform binding, gameplay controls, entity/layer drawing and live Stage 2 acceptance. |
| Provider navigation | Shared title/Account Discord/Apple URL/state operation, tested without provider access. | Full original authorization equivalence and complete Passkey/account integration. |
| Packaging | Browser CMake explicitly selects high-level sources; generated `client.mjs` embeds browser hosts/font/icons, with `client.wasm` as the only second client artifact. | Production switch must wait for complete homepage/authorization acceptance. |

The preview's explicit project authorization adapter remains distinct from
the original authorization flow. Server behavior is never a restoration
specification. The active user goal includes stages 1A, 1B and 2, including
Ready/live gameplay entry. Neither gameplay nor the complete homepage has
passed. Production still selects the frozen client.

## Next Recovery Work

Continue from original decompilation/WAT and existing `agent/` guidance:
complete remaining text/input boundaries and the integrated Inventory card,
then recover the seven missing page owners and their homepage operations. Retain
the separate authorization gaps above; do not call local interoperability
original-flow equivalence. No existing bounded report closes these gaps.

Touch evidence and explicit limits:
[`touch-routing-evidence.md`](../../../tools/client/recovery/touch-routing-evidence.md).
Scroll and Account-root corrections:
[Homepage Scroll Ownership](home-scroll-ownership-evidence.md).
Non-text focus, Enter and deferred-popup ownership:
[Focus And Dropdown Input](home-focus-dropdown-evidence.md).
Inventory foundation and its explicit non-page boundary:
[Owned-Type Iterator](inventory-owned-types-evidence.md),
[Inventory Foundation](inventory-foundation-evidence.md),
[Inventory Layout](inventory-layout-evidence.md),
[Shared Petal Card](petal-card-evidence.md) and
[Quantity Drawing](petal-card-quantity-renderer-evidence.md),
[Grouped Quantity Formatting](grouped-quantity-evidence.md),
[Badge Text Preparation](petal-card-badge-evidence.md),
[Badge Drawing](petal-card-badge-renderer-evidence.md),
[Card Background And Cache](petal-card-background-evidence.md),
[Centered And Rotated Text](rotated-text-evidence.md),
[Measured Text Drawing](measured-text-draw-evidence.md),
[Text Normalization](text-normalization-evidence.md) and
[Floating Petals](home-floating-petals-evidence.md).

### Original Root Seeds

The following are static navigation seeds inside original function 3969, not
recovered page implementations. Line numbers refer to the local WABT
decompilation `/private/tmp/florr-client-52618cae.dcmp` of the frozen
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`
artifact. Regenerate the decompilation before relying on these temporary paths.

| Page | Root Seed | Bounded Observation |
| --- | --- | --- |
| Inventory | 590973 | Selected page 4 feeds additional gates before the panel transition; do not copy a generic Settings gate. |
| Craft | 592577 | Selected page 5 feeds motion, with owner/controller preparation before drawing. |
| Gallery | 593841 | Selected page 6 feeds motion and the small-alpha visibility branch. |
| Talent | 595888 | Selected page 7 feeds motion and its separate lazy content owner. |
| Shop | 599782 | The preceding expression resolves page 8 and passes its selected state into the shop owner call at 608071. |
| Guild | 608073 | Selected page 9 feeds motion and an input-suppression owner. |
| Achievements | 613444 | Selected page 10 feeds motion and another independently initialized owner. |

These roots provide the next entry points for constructor, rendering,
operation and indirect-call tracing. They do not establish child lifetimes,
all branch boundaries or WAT-confirmed semantic equivalence.
