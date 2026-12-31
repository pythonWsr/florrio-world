# OAuth2 State Owner

This slice connects the title and Account provider actions to the existing
typed OAuth browser host. It does not claim complete original authorization
or acceptance of the state producer's complete original lifetime.

## Native Boundary

`client/core/oauth2_state.*` owns the 32-character state shape and an
application-owned `minstd_rand` state. The browser supplies one entropy word
through `setOAuth2StateHost`; it does not construct URLs or retain account
state. Each character is selected from the original base62 alphabet
`abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789`.

`HomeApplication::begin_oauth2_authorization` is shared by title and Account.
It performs the bounded high-level order:

1. Require the existing OAuth browser host and entropy host.
2. Generate the state once for the native owner.
3. Write `cp6_oauth2_state` through the shared `LocalStorage` owner.
4. Compose the configured Discord or Apple authorization URL.
5. Invoke the existing caught navigation effect.

Apple's alternate callback and scoped `response_mode=form_post` branch remain
owned by `core/oauth2_provider.*`.

## Lifecycle

The runner installs the entropy callback only when
`crypto.getRandomValues` is available. Disposal releases the callback and
resets the native generator. Sign-out continues through the existing
`PasskeyAuthorization::reset` effect order; it does not delete
`cp6_oauth2_state` or unrelated storage.

## Verification

The current diagnostic/release artifact identities are in `RECOVERY.md`.
Both retained artifacts pass the final 183-test browser semantic group.
The focused owner/runner/OAuth group passes 78/78, including:

- Release-only title/Account navigation, no press or cancelled-title effect.
- Storage-before-encoding-before-navigation, exact provider values and order.
- One retained generator shared by both surfaces, without a JavaScript cache.
- Linked Account providers and absent browser capabilities do not navigate.
- Browser navigation assignment failure is caught by the actual effects adapter;
  the title keeps drawing, accepts a second provider action and sends no identity.

The release natural-input report
`reports/client/home-title-provider-release-native-20261230-v5/report.json`
passes 12 cases: two providers, two surfaces and three viewports (desktop,
DPR2 and rotated phone). The checker observes the actual property-style
storage write through a test-only transparent proxy, captures the emitted
navigation, and fulfills it locally. The report redacts generated state values.
No provider receives a network request or credentials, and Ready is never clicked.
These use real DOM mouse input in the device viewport, not complete native-touch
authorization acceptance. Screenshots were inspected.

The v1 attempt was blocked by sandbox loopback permissions. The v2/v3
observers incorrectly watched `setItem` instead of the recovered property write;
the v4 phone Account cancellation dragged its scrolling wrapper, invalidating
the cached click position. Those reports are failed checker attempts, not
accepted regressions. The final checker tests cancellation on the title and
waits for stable Account motion before measuring its target.

## Original Entry Evidence

These are local WABT/decompilation observations, not REA Evidence records.
REA tools remain unavailable. Frozen source identities are recorded in
`title-scene-evidence.md` and `oauth2-browser-host-evidence.md`.

The original title renderer is `f3611` / `f_xhe`. Decompilation was read first:

| Entry | Decompiled Lines | Exact WAT Lines |
| --- | --- | --- |
| Title Discord | 524942-524952 | 1498880-1498937 |
| Title Apple | 525109-525119 | 1499789-1499840 |
| Account Discord | 360286-360297 | See existing Account evidence |
| Account Apple | 360587-360603 | See existing Account evidence |

Title and Account call the same ordinary Discord builder and Apple wrapper
with the false third argument, then invoke selector `4615462`. The Discord
title call is original instruction 3021; instructions 3032-3038 perform
navigation after selecting the owned URL string. Apple's WAT confirms the
same builder-then-navigation sequence. The existing provider differential
compares 28 cases, and the typed URI-host differential compares 59 cases;
both focused comparisons were rerun successfully after this wiring change.

This evidence establishes shared routing, not the unresolved authorization
builder's other string member, logging side effect, global entropy lifetime
or complete stored-account flow. The stored-account decoder, state producer
parity, command 92, Passkey completion and complete Account ownership remain open.
