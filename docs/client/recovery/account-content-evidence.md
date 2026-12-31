# Account Content Text And Measurement

This is bounded recovery of the original Account content providers and
measurement tree. It does not accept Account rendering, its shell,
authorization, natural input or complete homepage equivalence.

## Identity And Method

Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.

| Artifact | SHA-256 |
| --- | --- |
| Original Wasm | `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42` |
| Original JS | `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef` |

The supplied `wasm-decompile` output was used for navigation. Original
instructions were checked with `agent/client-analysis/index.py`; the probes
append exports only and hash every other original section unchanged. No
original instruction or data bytes are replaced. REA MCP tools remain
unavailable; these are local static observations and isolated executions,
not REA Evidence records.

Candidate modules use named fields, owned `std::string`, the existing
`LocalizationCatalog`, `MeasuredText`, `CheckboxTextMetrics` and ordinary
containers. Original locations below belong only to the analysis fixtures.
No heap layout or standard-library substitute was added to the client.

## Text Providers

| Function | Recovered meaning | Original key location |
| --- | --- | --- |
| `2042` | Profile nickname, GuestName when empty, empty without profile | `395394`: `UI/Login/GuestName` |
| `2041` | Account ID label with profile, otherwise empty | `417218`: `UI/Login/AccountID` |
| `2040` | Profile public handle, Connecting without profile | `392096`: `UI/Login/Connecting` |
| `1453` | Formatted or hidden support PIN, empty without profile or with empty PIN | `416061`: `UI/Login/SupportPIN`; `384278`: `UI/Login/SupportPINHidden` |
| `2039` | First support instruction with profile, otherwise empty | `422386`: `UI/Login/SupportPINInstructions1` |
| `2038` | Second support instruction with profile, otherwise empty | `421416`: `UI/Login/SupportPINInstructions2` |

These strings were read from the instantiated original data and asserted by
the probe. The earlier description of function `2041` as a signed-in label
was incorrect; it is an Account ID label.

All six functions set font size 16. Equal native byte strings preserve both
original text caches; changed bytes or font size invalidate them. Native
profile strings use their owned lengths, including embedded NUL and non-UTF-8
bytes. Revealed PIN formatting receives one native string argument, not a
C-string prefix. The text provider reads reveal state but does not reset it.
Lazy profile initialization is bypassed only as a declared fixture
precondition; this does not establish its real startup lifecycle.

`ui/account_text.*` refreshes each provider independently when requested.
It does not pre-refresh hidden branches, borrow profile strings across calls
or reset the separately owned reveal state. Its width cache preserves the
observed equality/font invalidation gates; no native rendered-document cache
is recreated.

The original/candidate comparisons cover 3,024 cases per runtime:
seven locales; absent, empty, ordinary, 10/11-byte, long, Unicode,
embedded-NUL and binary profiles; both reveal values; every provider;
empty/equal/different text and changed-font cache seeds.

- `reports/client/account-text-differential-native-v1-20261230.json`
- `reports/client/account-text-differential-sdk-v1-20261230.json`
- `reports/client/account-text-differential-sanitized-v1-20261230.json`

All three have zero mismatches. The SDK uses the pinned Emscripten toolchain.
The sanitized comparison uses native ASan/UBSan.

## Content Measurement

Original function `2043`, decompile beginning at line 334386, measures the
Account content before the outer page inset. Its fourteen cells are:

1. Passkey provider row.
2. Discord provider row.
3. Apple provider row.
4. 20px gap.
5. Linked-account explanatory text document.
6. 20px gap.
7. Sign-out operation group, 40px high.
8. 10px gap.
9. Display name.
10. Account ID label.
11. Account ID value.
12. Support PIN.
13. First support instruction.
14. Second support instruction.

The provider rows include 10px in each extent. Passkey's layout progress
is compared after promotion to double against `0.0001`; below it all
extents are zero. Otherwise minimum/preferred dimensions scale with progress,
while maximum dimensions depend on cached Passkey availability rather than
progress. A fading-out row can therefore retain a nonzero minimum with a
zero maximum.

Original instructions `35-97` confirm the promoted threshold and separate
availability gate. The explanatory document and operation label are built
from `UI/Login/LinkInfo` and `UI/Login/Logout` in function `3969`,
decompile lines 589981-590029. Their original key bytes are respectively
at 381671 and 369577. The complete constructor is not recovered by this slice.

Linked lines use the greatest positive width and accumulated height.
Each following cell receives the remaining minimum/maximum height, with
original float subtraction and nonnegative clamping. Sign-out uses the
shared provider-button width; a negative value selects the corresponding
available width. Text uses the existing outlined-text measurement, including
integer stroke quantization and double-to-float line-height calculation.
The shell's 20px outer inset is separate and is not added here.

`ui/account_content_layout.*` exposes these as typed input metrics and
fourteen named cells. It is a pure measurement boundary: animation updates,
child measurement caching and invocation lifetimes remain with their owners.
The independent probe executes the entire unchanged original measurement
function, with explicit cached provider/line/text measurements as inputs.

The original/candidate comparisons cover 832 cases per runtime and compare
all 146 float components per case, 121,472 component comparisons:
six root size values and four constraints plus six size values for every
cell. Cases exercise availability, both float neighbors of the progress
threshold, all transition ranges, fixed/negative button width, empty and
multiline explanations, small/negative constraints and fractional inputs.

- `reports/client/account-content-layout-differential-native-v1-20261230.json`
- `reports/client/account-content-layout-differential-sdk-v1-20261230.json`
- `reports/client/account-content-layout-differential-sanitized-v1-20261230.json`

All three have zero mismatches. Both independent core programs also pass
native ASan/UBSan and pinned SDK execution. Complete suite status is recorded
in `RECOVERY.md` after completion.

## Content Update And Measurement Owner

`AccountContentLayoutOwner` now recovers the bounded owner behavior of
original update function `2232` and outer measurement function `1215`.
The existing `RowTransition` supplies Passkey's independent layout/visual
values; this is not a replacement interpolation engine.

The constructor reads the typed frame clock. Each update first invalidates
both outer and content measurements, records cached PublicKeyCredential
availability, then reads the clock. Timestamp subtraction takes place in
double; `RowTransition` demotes elapsed time to float at its existing
boundary. The first update snaps both values. Subsequent updates preserve
the original two-stage transition rates and float storage. No profile or
PIN-reveal reset was added to this owner.

Each measurement retains its first result until the next update, including
when later calls change constraints or child metrics. Outer measurement
subtracts 40px from both constraint dimensions, invokes the same cached
content measurement, adds 40px to all returned sizes, and retains the
separate padded and adapted views. The final width operation is addition
of positive zero; height uses a positive comparison rather than NaN-preserving
clamping. Calling content before outer can therefore intentionally reuse a
measurement obtained with different constraints.

Original `f375`'s fixture frame-clock override requires both initialization
guards, not just the cached timestamp guard. The analysis fixture sets both
and rejects unexpected host calls. Original `f2232` also invalidates its
sign-out child cache after the transition; that separate child is not owned
or represented by this bounded layout class.

The unchanged-original comparison covers 6,075 operations in 21 scenarios
per runtime: first update, both availability directions, content-first and
outer-first calls, changed inputs while cached, repeated times, fractional
timestamps, nonfinite clocks and elapsed values. NaN payloads are canonicalized;
other observed float bits and cache states are compared exactly.

- `reports/client/account-layout-owner-differential-native-v1-20261230.json`
- `reports/client/account-layout-owner-differential-sdk-v1-20261230.json`
- `reports/client/account-layout-owner-differential-sanitized-v1-20261230.json`

All three have zero mismatches. The independent layout core program passes
native ASan/UBSan and pinned SDK execution, including an assertion that the
clock callback observes both caches already invalidated.

## Remaining Boundaries

These modules remain outside the browser source list and live application
until the Account owner can supply their original lifetimes. No partial
Account screen was added to the frozen client or the candidate.

Remaining work includes the enclosing page-2 shell, transitions, clipping,
provider/update gates, linked-account text generation, sign-out effects,
PIN action integration, teardown and full rendering. In particular,
function `2230` changes PIN reveal only inside its reached visible cell
branch, after rendering/registration; profile absence is not an unconditional
per-frame reset. This action has not been implemented by the text providers.
The bounded post-registration reveal state and provider predicates are now
recovered separately in [account-controls-evidence.md](account-controls-evidence.md).
The enclosing draw/registration order remains a caller contract, not an
accepted Account renderer.
The bounded header, panel measurement and root-motion recovery is recorded
separately in [account-panel-evidence.md](account-panel-evidence.md); it does
not accept complete shell placement, clipping or rendering.

No live credential, provider navigation, server command, Ready activation,
gameplay or integrity routine was exercised. Synthetic profile/PIN strings
are test inputs only. These tests do not accept original/candidate browser
pixels or complete authorization.

## Sign-Out Follow-Up Anchors

Static follow-up only, not an implemented sign-out owner or runtime
acceptance. Original function `1539`, instructions 0-73
(`0x12c11e..0x12c1f9`), confirms this order:

1. Clear the native status byte at 5650720 and destroy the optional value
   guarded by 5650716, including its owned containers and strings.
2. Invoke JS helper 4619823. The unchanged glue conditionally calls
   `navigator.credentials.preventSilentAccess()`, swallowing synchronous
   exceptions and Promise rejection.
3. If the native owner exists, capture its byte at member offset 24900
   before calling cleanup `2349` and then reset `1535`.
4. Only after both calls, set flag 5442248 unless the captured owner byte
   was zero. Without a native owner, both calls still occur and that flag
   is set.

Decompile follow-up `2349` destroys another optional value, invokes the
already-recovered shared storage erase `732` with the exact immutable key
`oauth2_data_DO_NOT_SHARE`, then performs guarded additional cleanup.
Reset `1535` invalidates flags and cached values before calling `839`,
which reevaluates homepage identity predicates.

The two optional owners, the captured byte, the final flag and additional
cleanup do not yet have complete typed ownership/consumer evidence. Do not
replace this sequence with a generic profile clear, immediate navigation,
callback-cache reset or a server-derived sign-out model.
