# Account Page And Original Startup Evidence

This record concerns the frozen original client's Account page and ordinary
credential/bootstrap sequencing. It is not a page implementation, browser
differential, successful authorization claim, or proof that the homepage is
complete. Original function numbers and memory locations below are evidence
anchors only; they must not become a candidate object layout.

## Source Identity And Scope

Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.

| Artifact | SHA-256 |
| --- | --- |
| `reference/52618cae/client.wasm` | `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42` |
| `reference/52618cae/client.js` | `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef` |
| `/private/tmp/florr-client-52618cae.dcmp` | `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e` |
| `/private/tmp/florr-client-52618cae.wat` | `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5` |

The last two files were generated locally by `wasm-decompile` and `wasm2wat`.
The retained equivalent WAT is
`reference/52618cae/evidence/protocol/new.wat.gz`. REA MCP tools were
unavailable; this document contains local static observations, not new REA
Evidence records or observations of execution. Decompile line numbers are
absolute and one-based. Unless explicitly called absolute, WAT line numbers
are local to the named function, counting its `(func` declaration as line 1.

No cryptographic algorithm or integrity-protection internals were analyzed.
The result of `f2495` remains an opaque dependency.

## Three Independent Credential Boundaries

| Value | Original role and anchor |
| --- | --- |
| `oauth2_token_DO_NOT_SHARE` | Legacy storage key deleted by `f786` before reading stored OAuth data; string at 416692. |
| `oauth2_data_DO_NOT_SHARE` | Optional stored application-account data read by `f786`; string at 416718. |
| `cp6_oauth2_state` | OAuth redirect/callback state stored by `f1082` and read by `f2250`; string at 394333. |
| URL `state`, `code`, `oauth2` | Callback query values; only `state` and `code` are returned by individual JS selectors. Successful consumption removes all three query names. |
| `cp6_player_id` | A separate physical-hello identity field read by the fresh-hello branch of `f4027`, dcmp 630384. It is not the stored OAuth account data. |

The project HTTP `/world/accounts/policy` and `/world/accounts/verify` gate is
a separate project-owned adapter. It is not present in the original slices
below and must not be renamed into the original startup flow. See
[account-authorization-evidence.md](account-authorization-evidence.md).
Likewise, HTTP acceptance does not imply native profile readiness.

## Stored OAuth Data

`f786` / `f_gda`, dcmp 159185-159612, is the lazy stored-data initializer.
It clears data presence, deletes the legacy key, and reads the optional
`oauth2_data_DO_NOT_SHARE` value. An absent value leaves data absent.

For a present value, `f1083` / `f_roa` decodes it before the following bounded
read sequence. These are byte strings; their individual domain meanings are
not established by this slice.

| Read order | Value | Truncation behavior |
| ---: | --- | --- |
| 1 | First NUL-terminated byte string | Stop at NUL or decoded end; clamp cursor to end. |
| 2 | Second byte string | Same. |
| 3 | Third byte string | Same. |
| 4 | Fourth byte string | Same. |
| 5 | Little-endian double | Read and advance eight bytes only when all eight remain; otherwise use positive zero without advancing. |
| 6 | Fifth byte string | Same string behavior. |
| 7 | Little-endian unsigned 32-bit field | Read only when four bytes remain; otherwise use zero. |

Missing strings therefore become empty rather than causing a blanket
truncated-input rejection. This function has no decoded-input exhaustion
requirement after the final field. The decoder's complete malformed-input
contract is not recovered by this record.

The double normalization must follow WAT `f786` lines 789-824, specifically
line 820's `0x1p-1022` (`DBL_MIN`). Finite normal positive and negative values
are retained. Subnormals, either signed zero, NaN, and infinities normalize
to positive zero. The decompiler displays this threshold as `0.0`, which is
not an accurate implementation constant.

`f2496` / `f_arc` constructs the shared account value with argument order
first string, second string, third string, double, fourth string, fifth
string. The initializer then marks that shared value present.

The final field is compared with the opaque `f2495` result:

- A mismatch destroys and clears the shared value, but does not delete the
  stored OAuth value.
- A match whose first string is exactly the seven-byte `passkey` literal
  destroys and clears the shared value and deletes the stored OAuth value.
- A matching non-`passkey` value remains present.

The exact comparison and cleanup are WAT `f786` lines 1311-1378. Restoring the
opaque result's producer is outside this pass; accepting all values or
deleting all mismatches would not preserve this observed boundary.

### Storage Host Effects

`f610` / `f_mw` begins at dcmp 135993. It consults the native cache before
using the cached localStorage-unavailable predicate. Original JS selectors:

| Selector | Browser effect |
| ---: | --- |
| 4632807 | Attempt to access `window.localStorage`; return unavailable when access throws. |
| 4625006 | Read `window.localStorage[key] || null`; an empty stored string is absent at this boundary. |
| 4624894 | Assign `window.localStorage[key] = value`. Native `f706` updates its cache before this effect. |
| 4624956 | Delete `window.localStorage[key]`; native caller `f732`. |

These effects do not justify replacing the native cache with an independent
JavaScript account-state model.

The ordinary native storage owner is now recovered in
`core/local_storage.*` and used by the browser's Settings lifetime.
[local-storage-evidence.md](local-storage-evidence.md) records the shared
capability/cache, mutation-before-effect ordering, native/SDK unchanged-original
comparisons and remaining startup-integration boundary. OAuth startup is not
yet connected to that owner.

## OAuth Callback Validation

`f2250` / `f_ohc`, dcmp 385213-385325, owns a provider-local lazily initialized
optional callback code. Once initialized, it returns a copy of that optional
without re-reading storage or URL state.

On the first read, it obtains stored `cp6_oauth2_state` and the current URL's
`state` and `code`, then requires all of the following:

1. Stored state is present.
2. URL `state` is non-null.
3. URL state has exactly the stored state's byte length and content.
4. Every configured callback-URL query value is contained in the current
   URL's values for that same key.
5. URL `code` is non-null.

An empty, present `code` is accepted by this function; there is no nonempty
length gate. A failed validation is cached as absent. The two temporary URL
strings are freed after the attempt. WAT `f2250` lines 14-93 establish the
reads and gates, 187-240 establish cleanup/cache initialization, and 269-304
return the copied optional.

JS selectors 4625461 and 4625543 use
`new URL(window.location).searchParams.get("state")` and `.get("code")`.
Selector 4625624 iterates the configured URL's `searchParams` and checks each
value with the current URL's `getAll(key).indexOf(value)`. This selector's
observed operation is query containment; no origin/path comparison occurs
inside this selector. This is a functional description, not a security
assessment.

### Provider Data And Redirect Construction

`f1633`, dcmp 286006-286016, initializes provider objects through `f1273` /
`f_zva` (dcmp 217239-217334), which also resets the callback cache.

| Provider | Authorization endpoint | Configured callback | Scope |
| --- | --- | --- | --- |
| `discord` | `https://discord.com/api/oauth2/authorize` | `https://florr.io/?oauth2=discord` | `identify email` |
| `appleid` | `https://appleid.apple.com/auth/authorize` | `https://florr.io/?oauth2=appleid` | `email` |

Apple also receives an alternate callback
`https://oauth2.florr.io/callback?oauth2=appleid`. The URL builder and startup
pending bundle select this alternate when nonempty, otherwise the default
callback. Callback validation itself continues to test the default callback's
query parameters. These are distinct operations; the pending redirect must
not be reused as the validation input.
The static token-endpoint strings are respectively
`https://discord.com/api/oauth2/token` and
`https://appleid.apple.com/auth/token`; their presence does not establish a
browser-side token request.

`f1082` / `f_qoa`, dcmp 191259-191408, stores a newly constructed
32-character state under `cp6_oauth2_state` and assembles the authorization
URL in this order:

`?response_type=code`, `&client_id=`, `&redirect_uri=`, `&scope=`, `&state=`.

The four values pass through original helper `f1254`. Its JS selector is
`4614152`, `Aa(encodeURIComponent(y(value)))`: it reuses the browser's
`encodeURIComponent`, not URLSearchParams serialization. Native UTF-8/C-string
conversion and the state producer are separate dependencies. The bounded
typed browser bridge is now compared using the original helpers; see
[oauth2-browser-host-evidence.md](oauth2-browser-host-evidence.md).
The state producer is not implemented by that bridge.

Apple's `f1576` / `f_qhb`, dcmp 274084-274113, calls the ordinary builder and
appends `&response_mode=form_post` exactly when the native scope string is
nonempty. This gate tests native byte length before C-string truncation.
An embedded-NUL scope with nonzero byte length still takes this branch.
The empty-scope branch directly delegates to the ordinary builder.

The selected-callback expression is WAT `f1082` instructions 313-358.
`f1576` instructions 5-30 establish the scope gate and builder call, and
78-80 append the literal. No state algorithm or protection internals are
needed to recover these ordinary provider-routing decisions.

## Startup Consumption And Ownership

The startup entry `f3395` / exported `ug` begins at dcmp 514179. The bounded
callback-consumption sequence is dcmp 514817-514893:

1. Query Discord's provider cache first with `f2250` (WAT 1971-1975).
2. If it returns a code, release its cached heap-backed code as needed and
   mark the provider cache uninitialized.
3. Run JS selector 4625892 before constructing pending login credentials
   (WAT 1980-2004). It deletes URL `state`, `code`, and `oauth2`, then calls
   `history.replaceState({}, document.title, url)`. A caught exception is
   logged and does not prevent later bundle construction.
4. Construct the pending login bundle through `f2249` using `discord`, the
   copied code, and the selected redirect URI; then skip Apple
   (WAT 2006-2088).
5. Only when Discord has no result, attempt Apple and perform the equivalent
   cleanup/bundle sequence using `appleid` (WAT 2090-2206).
6. Later, call `f839` to submit identity choices (dcmp 514988; WAT 2566).

`f2249` / `f_nhc`, dcmp 385192-385211, destroys any prior pending four-string
bundle, clears its strings, marks it present, and copies provider, code,
redirect URI, and an empty fourth string. It is not a transient pointer into
the query parser. Stored OAuth data and pending login are independent
optionals.

The later `f2347` identity operation selects Passkey first, otherwise stored
OAuth application command `92`, otherwise native initialization command
`27`. Only after a non-Passkey primary action can pending login produce
command `24`, and only with an active owner. Its latch belongs to the native
owner, not each physical socket. Exact ordering and retry ownership are in
[identity-operation-evidence.md](identity-operation-evidence.md).

## Account Page Mapping

Account is descriptor **slot 4, page 2, group 0, category 2**. Slot and page
must not be conflated: page 4 is Inventory. The original `f1633` descriptor
assignments are at absolute WAT 643464-643478. Its provider function-table
entries are icon `7662@128`, color `7652@129`, title `7641@130`; title resolves
`UI/Login/Title`. See
[home-toolbar-evidence.md](home-toolbar-evidence.md) and
[home-toolbar-provider-map.md](home-toolbar-provider-map.md).

| Original function | Bounded role and anchor |
| --- | --- |
| `f2230` / `f_ugc` | Account content renderer, dcmp 359570-361697. It has Passkey, Discord, Apple, and support-PIN-related content; not yet a recovered page. |
| `f2043` / `f_pzb` | Account content measurement tree, starting dcmp 334386. Its typed measurement and bounded update/outer cache owner are recovered; full page/child lifetimes remain unresolved. |
| `f702` / `f_aaa` | Shared maximum provider-button width from six login-label localization keys, starting dcmp 147625. |
| `f2040` / `f_mzb` | Profile account text or `UI/Login/Connecting`, font 16, dcmp 334203-334263. |
| `f2041` / `f_nzb` | Profile-present Account ID label (`UI/Login/AccountID`), otherwise empty, font 16, dcmp 334264-334322. |
| `f2042` / `f_ozb` | Profile display name or `UI/Login/GuestName`; absent profile produces empty text, font 16, dcmp 334323-334385. |
| `f2038`, `f2039` | Profile-gated support-PIN instruction labels, font 16, dcmp 334085-334202. |

`f3969` calls `f2230` through two shared shell/layout paths at dcmp 590706
and 590924. The enclosing full page-transition gate still needs a dedicated
trace; the later `ea == 4` block near dcmp 591000 is not Account evidence.

The six text providers and the complete fourteen-cell content measurement
tree are now recovered as bounded high-level modules. Exact original key
bytes correct the earlier "signed-in label" interpretation of `f2041`.
See [account-content-evidence.md](account-content-evidence.md) for the
unchanged-original native/SDK comparisons and remaining page integration
boundaries. No Account renderer or natural page lifecycle is accepted.

The content-update/outer-measurement owner is now compared against unchanged
original `2232` and `1215`; see the content evidence above. Header `723`,
desktop/touch wrapper measurements `1214`/`1498` and root `3969`'s alpha/gate/
placement expressions are recovered separately in
[account-panel-evidence.md](account-panel-evidence.md). The latter explicitly
distinguishes whole unchanged-function probes from appended instruction slices.
The first-captured header height, capture-before-content construction and
independently lazy wrapper layout caches are now compared against appended
original root slices, as recorded in that panel evidence. Complete page and
input-controller ownership, affine/clipping and content rendering remain open.

The Discord action calls `f1082(provider, false)` and then browser navigation
selector 4615462 at dcmp 360286-360297. Apple's corresponding action calls
`f_qhb` and the same selector at 360589-360601. That selector assigns
`window.location` inside a try/catch. The Passkey action near 359980-360000
has profile, availability, pending-request, and selected-mode gates. Their
complete conjunction, provider-linkage disable states, action lifetimes, and
Apple route selection are not recovered here and must not be collapsed into
a single authorization boolean.

The three provider presentation predicates, their common current-generation
release gates and the post-registration PIN reveal state now have separate
bounded instruction-slice comparisons in
[account-controls-evidence.md](account-controls-evidence.md). These do not
accept the complete provider action owner, rendering or browser navigation.

## Typed Browser Boundary For The Next Slice

The observed host contract can be represented with typed effects while the
native side owns presence, caching, gates, pending bundle, and sequencing:

| Effect | Required result semantics |
| --- | --- |
| Read local storage | Optional byte string; the original empty stored value maps to absent. |
| Write/delete local storage | Original key/value operation; retain native cache ordering and separately recover failure behavior. |
| Read current URL query value | Optional string; preserve the distinction between absent and present-but-empty. |
| Test configured callback query | Boolean with the exact containment operation described above. |
| Remove OAuth callback query | Remove all `state`, `code`, `oauth2` values and replace history; log caught failure without blocking pending-bundle construction. |
| Navigate to authorization URL | Assign `window.location`; catch/log browser assignment failure as the original selector does. |

These are an implementation boundary proposal derived from the listed host
effects, not new candidate exports or a claim that they are already wired.
URL validation and consumption must precede identity submission in the native
model; browser code must not own a parallel account phase machine.

## Recovered Callback Model

`client/core/oauth2_callback.*` now owns the provider-local lazy optional
code cache and `OAuth2StartupCallbacks`' copied pending four-string bundle.
It preserves storage/state/code read order, short-circuit containment,
present-empty code, cached failure, independent returned copies, Discord-first
selection, selected-cache invalidation and cleanup before bundle replacement.
No URL parsing, storage ownership or additional account phase machine is
invented inside this model.

The host supplies the resolved native storage optional and URL values with
their original C-string boundary semantics. This does not replace the native
storage cache; that owner's complete integration is still pending. Provider
configuration now carries both callbacks: validation uses the default while
the pending bundle copies the selected redirect, including Apple's alternate.
The cleanup callback must retain the original catch/log boundary: a browser
history failure is not a failed login-code validation.

`tools/client/recovery/oauth2-callback-probe.mjs` adds exports only for the
unchanged original provider constructor, string assignment and callback
reader. All original code/data sections are hashed unchanged. The first
hundred cases cover absent,
empty, equal/mismatching state, both containment outcomes, absent/empty code,
short/long storage, UTF-8 and NUL-prefix values, plus repeated cached reads.
The expanded comparison adds six Apple cases with an alternate callback
installed in the original provider. The original still passes its default
callback to the containment selector. Every result and host-call sequence
matches:

- `reports/client/oauth2-callback-differential-native-v2-20261230.json`:
  106 cases, zero mismatches.
- `reports/client/oauth2-callback-differential-sdk-v2-20261230.json`:
  106 cases, zero mismatches.

The native ASan/UBSan and pinned SDK core programs also pass the startup
priority, cleanup order, replacement ownership and reset checks.
`tests/client/oauth2-callback-probe.test.mjs` belongs to the original-probe
group; `oauth2-callback-core.test.cpp` belongs to the independent core group.

This new module is **not yet wired into the browser target**, and no live
credential, candidate state producer, integrity routine, provider navigation,
live command-24 submission or Account page was exercised. The candidate preview's
authorization metadata remains `project-preview-adapter`.

## Recovered Provider And Browser Effects

`client/core/oauth2_provider.*` owns named immutable Discord/Apple
configuration, callback selection, component-encoding order and URL
composition. The encoder is an injected typed browser boundary; no custom
URI codec or state generator was added.

`tools/client/recovery/oauth2-provider-probe.mjs` adds exports only for the
unchanged provider constructor, string assignment, ordinary builder and Apple
builder. It executes those original bodies with synthetic provider values.
Original state is captured only as opaque input to candidate composition;
its producer is neither analyzed nor recreated. Fourteen variations per
builder cover default data, alternate selection, empty/long/UTF-8/NUL fields,
native scope gates, existing endpoint queries, encode order and result bytes.
Original code and data remain unchanged.

- `reports/client/oauth2-provider-differential-native-v1-20261230.json`:
  28 cases, zero mismatches; provider data exact.
- `reports/client/oauth2-provider-differential-sdk-v1-20261230.json`:
  28 cases, zero mismatches; provider data exact.

`client/host/oauth2_browser_effects.mjs` is stateless: query reads,
query-value containment, cleanup/history replacement, component encoding and
caught/logged navigation assignment. Native code remains responsible for
storage, state, caches and pending credentials.

`tools/client/recovery/oauth2-browser-effects-probe.mjs` extracts the six exact
selector expressions with Acorn and executes them in isolated realms.
Forty synthetic-window cases match the adapter, including absent/present-empty
queries, duplicates, NUL, Unicode, URI errors, cleanup ordering, history failure
and navigation failure:
`reports/client/oauth2-browser-effects-differential-v1-20261230.json`.
Identity substitutes for the JS/native string conversions are an explicit
limit; no actual provider or browser navigation occurs.

Native ASan/UBSan and pinned SDK core programs pass provider data, callback
selection, encode order, scope gates, ownership and the
default-validation/alternate-submission distinction. These modules and the
adapter remain outside the browser target until the complete native startup
owner is recovered. They do not enable partial real authorization or change
the preview's authorization metadata.

The command-24 writer and unchanged-original queue/latch comparison are
recorded in [identity-operation-evidence.md](identity-operation-evidence.md).
They use synthetic pending credentials, not a live callback or provider.

## Unresolved And Unverified

- Account content drawing, scrolling, integration of button/provider linkage gates,
  hit-testing, conditional sections, profile fields, and support-PIN actions.
  Text providers, content/panel measurements, header drawing, bounded root
  motion and captured layout lifetimes have separate subsystem acceptance;
  they do not yet establish a complete page.
- Complete page-2 root gating and lifecycle, including mobile/desktop shell
  selection and teardown.
- Complete stored-data decoder behavior and opaque `f2495` producer.
- Native UTF-8/URI-encoding behavior outside the typed host's bounded
  comparison, the state producer, and the distinct string member cleared
  during authorization-URL construction. That member is not the optional
  callback code cache; the complete action owner remains unresolved.
- Passkey success, profile decoding, reliable credential writers, and active
  owner integration described by the separate identity record.
- Additional startup cleanup after `f839`; this slice does not establish the
  complete startup lifecycle.
- Original/candidate fixed-time browser differential and real server
  authorization/profile acceptance. Unchanged isolated original functions
  were executed, but no natural original startup, Account page implementation
  or production credential was exercised in this pass.
