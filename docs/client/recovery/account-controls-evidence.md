# Account Provider Controls And PIN Reveal

Bounded recovery of provider presentation, common release predicates and
post-registration PIN state. This is not complete Account rendering,
authorization effects, natural input or browser acceptance.

## Source And Method

Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
Original Wasm SHA-256:
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
Original JS SHA-256:
`bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.

Local `wasm-decompile` output guided navigation; `index.py` decoded exact
instructions for confirmation. REA MCP remains unavailable, so these are
local static observations and isolated executions, not REA Evidence records.

The probe appends exact instruction slices from original renderer `2230`.
All original function bodies are hashed unchanged; sections other than
function, export and code sections are also hashed unchanged. Original
locals and function type are retained. Setup, result writes and branch
sentinels are explicitly fixture code. No complete renderer invocation is
claimed. Memory locations occur only in analysis tools, not candidate code.

| Slice | Original byte range, end exclusive |
| --- | --- |
| Passkey presentation | `0x1fba3f..0x1fbaba` |
| Discord presentation | `0x1fc5a4..0x1fc61f` |
| Apple presentation | `0x1fd0b7..0x1fd132` |
| Passkey common release gate | `0x1fc11c..0x1fc147` |
| Discord common release gate | `0x1fcc80..0x1fccab` |
| Apple common release gate | `0x1fd84c..0x1fd877` |
| PIN post-registration action | `0x1ff944..0x1ff986` |

## Recovered Semantics

`ui/account_controls.*` uses named provider/link fields, `PasskeyMode`,
`ButtonColor`, `ButtonControl` and `InputGeneration`.

All three row slices independently establish the same presentation rules:

1. A present profile with the selected provider linked uses `{119,119,119}`,
   disables interaction and selects the localized `UI/Login/Linked` label.
2. Otherwise Passkey in link mode uses the same disabled gray but retains
   its configured label.
3. Otherwise configured color, label and interaction remain enabled.

Stale link flags without a profile cannot produce Linked. Passkey link mode
does not disable Discord or Apple. Browser availability and Passkey row
animation remain independent owners. The gray bytes and translation key were
read from original data and asserted by the fixture.

Static follow-up of shared width helper `702` (dcmp 147625) confirms the
ordered keys `Linked`, `PlayAsGuest`, `SignInDiscord`, `SignInApple`,
`SignInPasskey`, `LinkPasskey`, all under `UI/Login/`. Their key bytes are at
400375, 369909, 398643, 396404, 364252 and 364275 respectively.
This agrees with the existing `TitleScene::button_width` label selection;
no width implementation was changed or newly accepted by this probe.

After the original button/icon/text draws, all three actions require the
normal interactive branch, matching input generation, and primary release
or one or more completed touches. Mouse plus multiple touches still means
one activation. Keyboard-down, pressed and active-touch state do not satisfy
this bounded release predicate.

`AccountSupportPinReveal` owns only the reveal bit. Its
`after_cell_registered` operation must be called only when the PIN cell was
reached, after drawing and target registration. Absent profile clears reveal
even for stale input. Present profile toggles once for a current-generation
primary/touch release, otherwise preserves it. Skipped/culled cells make no
call and preserve state, including across profile absence.
The passed profile-presence value is the snapshot resolved for that target's
registration, not a fresh read after registration.
The hidden initial state matches the original data byte at 4656689.
The complete page/application owner and reopening lifetime are still pending;
this value object does not choose a per-page reset policy.

Original renderer instructions 7924 and 8031 call text provider `1453`
before drawing and again before measurement/registration. The action at
8194-8221 is later. Consequently the release frame displays the previous
reveal value. The new API represents this as an explicit caller-order
contract; it does not yet implement the enclosing renderer or registration.
The core test checks that completing the action does not mutate already
prepared text and that the following provider refresh observes the new state.

## Verification

Each runtime comparison passes 5,320 observations, zero mismatches:

- `reports/client/account-controls-differential-native-v1-20261230.json`
- `reports/client/account-controls-differential-sdk-v1-20261230.json`
- `reports/client/account-controls-differential-sanitized-v1-20261230.json`

The provider matrix tests each slice with all three valid provider identities,
present/absent profile, all sixteen flag combinations, three modes and three
colors. Release tests include generation wrap/staleness, mouse/touch
combinations and ignored keyboard state. PIN cases cover both initial states,
reached/skipped cells, profile presence, release combinations and a retained
1,000-frame sequence. Initialized profile state, routed input, visibility
and configured provider data are declared fixture inputs.

The independent C++ core program checks text/action order, input-only
non-actions, touch coalescing, profile absence and skipped-state preservation.
It passes native ASan/UBSan and pinned Emscripten execution.
Full-suite status belongs in `RECOVERY.md`.

## Remaining Work

These controls remain outside the browser target. Their functions perform
no per-frame allocations. No parallel account authorization state machine,
manual heap layout or standard-library replacement was introduced.

The Passkey action still needs the existing `PasskeyAuthorization` owner
and its further owner/fresh-profile/pending-operation/mode conjunction.
Discord/Apple URL construction and navigation must execute only after drawing
and the common release predicate. Sign-out ownership and cleanup remain
unresolved as recorded in `account-content-evidence.md`.

No live credential, provider navigation, server command, Ready action,
cryptographic or integrity-protection internals were exercised.
