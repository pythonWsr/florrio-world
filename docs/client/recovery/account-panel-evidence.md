# Account Header And Panel

This is bounded recovery of the header renderer, header/panel measurements,
layout ownership and root-motion expressions. It does not accept a complete Account page,
natural startup, authorization or original/candidate browser pixels.

## Identity And Method

Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.

| Artifact | SHA-256 |
| --- | --- |
| Original Wasm | `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42` |
| Original JS | `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef` |

The retained local WABT decompile was used for navigation and the supplied
`agent/client-analysis/index.py` for exact original instructions. REA MCP
tools remain unavailable; these are local static observations and isolated
executions, not REA Evidence records.

`client/ui/account_{header,panel,panel_layout}.*` uses domain structs and named fields.
These are deliberately outside the browser's explicit source list. Original addresses
and function numbers below occur only in analysis fixtures and this evidence.
No heap-layout model or handwritten standard-library implementation was
added to the candidate.

## Header Measurement

Original `723`, decompile line 150173, measures the shared title/close row.
Its caller `2231`, beginning at 361698, supplies a 10px inset on every edge.
The typed measurement retains the inner constraints, row, title, close and
padded sizes independently.

Close side is 25px for desktop and 50px for touch. The original predicate is:

`mobile || ((touch_observed || touch_devices > 0) && !desktop_controls)`.

The title's preferred width is the greater of its outlined text width and
the inner minimum width. The close child has 8px horizontal padding; its
minimum/maximum widths adapt to the corresponding inner width constraints.
The row measures the greatest positive child height, then the enclosing
20px padding is added.

The probe executes the entire unchanged original `723`. It tests all
sixteen combinations of mobile, observed touch, desktop controls and zero/two
registered devices. Text width/font/outline are declared cached inputs.
The enclosing 20px padding is derived from the inspected renderer inset,
not independently executed by this measurement probe.

## Desktop And Touch Wrappers

Original desktop `1214` and touch `1498`, decompile lines 207763 and
244566, subtract the constructor-captured header height from minimum and
maximum available heights. Padded Account content is then measured with
those remaining constraints.

Desktop retains all intrinsic child size values. Touch instead replaces
the child's minimum dimensions with the remaining minimum constraints,
raises preferred dimensions against those same minimum constraints, and
replaces maximum dimensions with the remaining maximum constraints.
In particular, touch minimum width does not come from raw content.
Original `1498` instructions 69-119 confirm these replacements.

Both wrappers combine the greater of child width and positive reserved
header width, and add reserved header height before child height.
The six result values, retained input/remaining constraints, fixed header
and adapted content are all compared.

The probe appends exports only for unchanged original functions `723`,
`1214` and `1498`, hashing every other section unchanged. Cached padded
content and captured header are explicit fixture inputs; this is not
constructor or cache-lifetime acceptance.

| Report Version | Cases | Mismatches | Meaning |
| --- | ---: | ---: | --- |
| native v1 | 3,744 | 1,368 | Failed exploration before title/touch-width fixes |
| native/SDK/sanitized v2 | 3,744 each | 544 each | Failed touch minimum/preferred-width adaptation |
| native/SDK/sanitized v3 | 6,336 each | 0 | Corrected measurements and expanded input-mode matrix |
| native/SDK/sanitized v4 | 6,336 each | 0 | Same geometry with final motion-enabled source hashes |

Accepted reports:

- `reports/client/account-panel-differential-native-v4-20261230.json`
- `reports/client/account-panel-differential-sdk-v4-20261230.json`
- `reports/client/account-panel-differential-sanitized-v4-20261230.json`

Failed reports are retained and are not acceptance evidence.

## Root Motion And Placement Scalars

Account root `3969`, decompile line 589064 onward, targets page 2 and stores
alpha as float. Its update promotes the previous alpha and elapsed float to
double, uses exact rate `-0x1.5ea0304af4705p-6`, calls `expm1`, computes the
bounded weight, and advances by one double `nextafter` only when a positive
weight would otherwise leave the double result unchanged. It then demotes
to float for storage. A double-persistent Settings animation is not an
interchangeable owner.

The original hides the subtree when promoted stored alpha is below
`0.00001`; interaction is disabled unless the page is 2 and alpha is at
least `0.9`. These use ordered comparisons: NaN is not rejected by either
alpha comparison.

Touch interpolates vertically from negated viewport height to zero.
Desktop interpolates horizontally from `-50px - measured minimum width`
to 10px, with fixed y=65px. Alpha is constrained for placement separately
from its stored animation state. The typed viewport constraints retain
full width and full touch height, or desktop height minus 65px.

`account-panel-motion-probe.mjs` appends three expression bodies copied
from original `3969`:

- Alpha `0x3d00a3..0x3d014e`, plus original visibility/input comparisons.
- Touch translation scalar `0x3d36e1..0x3d3726`.
- Desktop alpha load `0x3d430f..0x3d431a` and translation scalar
  `0x3d43c3..0x3d440b`.

It preserves and hashes every original function body and all unaffected
sections. This is explicitly a slice probe, not execution of the full
homepage root. The math still calls the unchanged original functions.
Page, alpha, elapsed time, measured width and viewport height are declared
inputs. Placement is compared before arbitrary affine composition;
viewport-constraint assertions are separate independent core tests.

Each runtime passes 1,688 cases with zero mismatches: nonfinite and
neighboring float values, negative/zero elapsed time, a 400-frame
open/close/reopen sequence and seven viewport shapes. NaN payloads are
canonicalized; other float bits and both gates are compared exactly.

- `reports/client/account-panel-motion-differential-native-v1-20261230.json`
- `reports/client/account-panel-motion-differential-sdk-v1-20261230.json`
- `reports/client/account-panel-motion-differential-sanitized-v1-20261230.json`

The updated independent panel core program passes native ASan/UBSan and
pinned SDK execution. Full-suite results and limitations are in `RECOVERY.md`.

## Constructor And Rendering Follow-Up

The following constructor/root facts are static observations:

- The Account title key is exactly `UI/Login/Title`, original bytes at
  396083, length 14.
- Original constructor helpers `834`, `890`, `889` and `888` construct the
  close target, its wrappers and the title/close row. The text factory is
  `402`. The final header renderer is `2231`, calling title `679` and close
  `759`.
- The root measures the initial header with both dimension constraints
  equal to 500px, then captures its minimum height once. The static guard
  and captured value are 4656688 and 4656684. The touch and desktop wrapper
  constructors both copy that captured height and set reserved width to zero.
  This first-created input-mode lifetime must not be replaced by per-frame
  height recomputation.
- Within a reached root subtree, the header measurement cache and chosen
  wrapper cache are invalidated before content update `2232`.
- Header close checks a current-generation primary/touch release only after
  drawing the close child. It changes page 2 to page 0, not another current
  page. The renderer includes its own transforms and title/close alignments;
  those are covered by the bounded candidate differential below.

`tools/client/recovery/account-header-original.mjs` now executes original
constructor helpers `402`, `834`, `890`, `889`, `888`, measurement `723`
and complete renderer `2231` with appended exports only. The retained
`reports/client/account-header-original-v1-20261230.json` contains 76
original observations: seven constraints at two affine transforms in both
layout modes, plus primary/touch releases in current/stale generations on
four current pages. Page outcomes are asserted against the recovered gate.
Original drawing includes outlined title text, red close feedback and
the two grey-X path fills. It restores the caller's affine transform.

This is a synthetic subsystem construction, not natural root startup or
candidate acceptance. The text width oracle is half-font-size per codepoint,
not a browser measurement. The helper reuses the existing isolated original
world fixture's runtime initialization; that initialization does not establish
an Account owner lifecycle. This first report is original-only and predates
the candidate comparison below.

## Candidate Header Renderer

`ui/account_header.*` owns the title text, optional measurement and cached
close-icon resource, borrowing the page's typed `ButtonControl`. It retains
the first measurement until explicit invalidation, including when render
constraints or input mode change. Rendering still uses current constraints
and input mode for the title's centering and close child's dimensions.
The original header itself performs no visibility cull against the caller's
clip; outer wrapper clipping remains a separate responsibility.

The close target registers before its red border/face are drawn. The grey X
is drawn next. Only then does a current-generation primary/touch release
change page 2 to page 0. The delivered release is not separately gated by
the registration focus flag; the parent controls delivery and registration.
The candidate preserves that distinction rather than adding a second
authorization/interaction gate.

`render/close_icon.*` now holds the previously verified immutable geometry
and lazy path lifetime shared with Settings. Its extraction preserves
Settings' existing draw order, color, geometry, transforms and release
behavior. The path is reused between frames and released idempotently.

`account-header-probe.mjs` executes the unchanged constructor helpers,
measurement and entire original header renderer. It compares six measured
dimensions, normalized text/button draw commands, both X fills with their
full path geometry, and the resulting page. The original caller affine
transform is also asserted unchanged.

Each runtime passes **708 cases, zero mismatches**: four titles (including
empty, long and CJK), desktop/touch, nine constraints, four affine matrices,
current/stale pointer and touch feedback, four page identities, clips that
exclude the header, and retained/invalidated measurement sequences.

- `reports/client/account-header-differential-native-v1-20261230.json`
- `reports/client/account-header-differential-sdk-v1-20261230.json`
- `reports/client/account-header-differential-sanitized-v1-20261230.json`

The independent header core program passes native ASan/UBSan and pinned
SDK execution, including natural mouse release under a sheared transform,
owned title text, measurement lifetime, parent interaction boundaries and
resource/registry cleanup. Settings' existing command differential passes
after extraction. Full original-probe regression passes 87/87:
`reports/client/home-account-header-original-probes-20261230-v1.log`.
Browser regressions for the shared Settings dependency are recorded in
`RECOVERY.md`, not treated as Account browser acceptance.

These remain synthetic subsystem inputs and a declared width oracle, not
browser font pixels or natural Account construction. Arbitrary affine,
nonfinite and caller palette/focus lifetimes outside the listed fixtures
are not accepted by this comparison. The original close path has a
static initialization guard; sharing that resource across real page owners
and its application-wide teardown are not accepted by these per-owner
resource checks.

Remaining work: complete page/input-controller ownership, root
transforms/clipping, content drawing,
provider/linkage gates, sign-out, support-PIN action order and teardown.
None of these measurements or scalar probes establish natural Account input,
live credentials, server authorization, Ready activation or gameplay.

## First Capture And Wrapper Layout Ownership

`ui/account_panel_layout.*` now owns the page-lifetime captured height,
the common `AccountContentLayoutOwner`, and two separately lazy wrapper
measurement caches. It borrows the existing header, not its close target
or drawing resources. Original observations establish this order:

1. Invalidate header measurement, measure with 500px minimum/maximum in
   both dimensions, and capture minimum height with reserved width zero.
2. Initialize the content owner after that capture.
3. Construct the selected desktop/touch wrapper on its first reached use.
   Both copy the same captured height, even if input mode has since changed.
4. On a reached update, invalidate header and selected wrapper, then update
   common content. The other wrapper's cache remains untouched.
5. Measurement calls the common outer content only when the selected
   wrapper is uncached. Repeated calls retain constraints and all size values.

The capture's measurement lifetime is independent from subsequent header
render measurements. A desktop-first lifetime captures approximately
53.6px with the fixed 24px outlined title; touch-first captures 70px. Later
title measurement can switch modes without changing either wrapper's
reserved height.

Static navigation used decompile lines 589191-589220, 590473-590501,
590525-590529, 590723-590751 and 590759-590763. Exact root instruction slices:

| Slice | Byte Range, End Exclusive |
| --- | --- |
| Guarded initial capture | `0x3d0600..0x3d077a` |
| Touch wrapper constructor | `0x3d34f1..0x3d3636` |
| Desktop wrapper constructor | `0x3d414e..0x3d4293` |
| Touch invalidation/content update | `0x3d3743..0x3d377c` |
| Desktop invalidation/content update | `0x3d42c5..0x3d42fe` |

`account-panel-layout-probe.mjs` appends those original slices, supplying
only their scratch frame. It preserves and verifies every original function
body and all sections unaffected by appended functions/exports. Original
header, both wrapper and content measurements, and content update execute
unchanged. The wrapper constructor slices also execute their real controller
constructors, but controller event behavior is not a compared claim.

Each final runtime report passes **4,344 operations in 12 scenarios, zero
mismatches**:

- `reports/client/account-panel-layout-differential-native-v2-20261230.json`
- `reports/client/account-panel-layout-differential-sdk-v2-20261230.json`
- `reports/client/account-panel-layout-differential-sanitized-v2-20261230.json`

The sequences cover desktop/touch first capture, preexisting header caches,
three cached title widths, repeated mode changes, both capability directions,
changed constraints and metrics while cached, repeated/fractional timestamps,
and synthetic inactive-wrapper queries. Comparisons include captured height,
wrapper construction/cache flags, common content cache/transition/time state,
all wrapper metrics, and retained/refreshed header sizes. The clock-order
assertion in the independent core program verifies capture before content
initialization; that constructor clock order is static/core evidence, not
an executed full original content constructor.

V1 reports also passed their bounded value comparisons but used a borrowed,
already-constructed content layout owner. V2 supersedes them with owned
content and an explicit construction-order check. Both independent native
ASan/UBSan and pinned SDK core executions pass.

Header width and child measurements, clock and input facts remain declared
fixture inputs. Inactive-wrapper measurement is a synthetic lifetime probe,
not a natural root route. Sign-out-child invalidation, input-controller
events, background/clip/affine composition, rendering and application-wide
resource teardown remain outside this comparison. The module stays outside
the browser source list; no partial Account page or production switch results
from this recovery.
