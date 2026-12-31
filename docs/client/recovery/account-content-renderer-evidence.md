# Account Content Drawing

This is the high-level C++ recovery of the Account content renderer, not
acceptance of the complete Account page or its authorization controller.
The subsystem remains outside the browser target's explicit source list.

## Original Boundary

Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.

| Artifact | SHA-256 |
| --- | --- |
| `reference/52618cae/client.wasm` | `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42` |
| `reference/52618cae/client.js` | `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef` |

The navigation source is the existing WABT decompilation
`/private/tmp/florr-client-52618cae.dcmp`, particularly complete renderer
`f2230` at lines 359570-361697, centered text `f535` at 129830,
button `f470` at 118386 and Apple path `f2037` at 334037.
The WAT was used to confirm evaluation order. These are local artifact
observations and isolated original-function executions, not REA Evidence.
REA MCP tools were unavailable; no registration or toolchain was changed.

`tools/client/recovery/account-content-original.mjs` appends function
exports only. Code and data sections are verified unchanged. The complete
original content renderer executes, with its original child constructors,
target constructor, text assignment, document construction and line append.
It is not a rewritten instruction slice of the renderer.

The fixture supplies explicit retained provider dimensions, provider labels,
a literal explanatory document, profile facts, capability, independent
layout/visual progress, input flags, constraints and canvas contexts.
These are synthetic children, not the natural root constructor.
All original addresses are confined to analysis fixtures.

## Recovered Ownership

`client/ui/account_content_renderer.*` owns three provider controls and
their two label variants, the sign-out label/control, six existing
`AccountText` providers, the explanatory `TextDocument`, and the PIN target.
Provider dimensions are constructor-retained. The later shared button width
controls sign-out separately. Document line extents reuse an owned vector;
ordinary frames do not resize it.

The page owns the shared PIN reveal state, layout/update caches, scrolling,
root transforms, clipping and authorization effects. The renderer accepts
typed current-state and effect callbacks. It neither invents account state
nor derives it from the current server implementation.

Recovered ordering includes:

- Twenty-pixel inset, ordered cell traversal, per-cell alignment and culling.
- Independent Passkey layout and visual progress, including its two visual
  thresholds and centered scale.
- Provider registration/button, icon and label before the common release
  callback. Later children reread current state after earlier effects.
- Sign-out release before its registration and drawing. This is not a
  generic profile-clear operation.
- PIN text drawn with the previous reveal state, then refreshed/measured,
  profile presence captured, target registered and reveal state updated.
  Absence still registers the target. A culled cell leaves reveal untouched.
- Explicit target release from current and previous registry membership.

The original WAT groups matrix operations differently from the C-style
printer's apparent left-associative expressions. Translation and reverse
translation retain the grouped products before addition to the old origin.
The same issue affected shared `browser/login_icons.cpp` under sheared
Apple placement; its translation helper now preserves the WAT grouping.
The new login-icon core assertion checks exact, non-axis-aligned values.
No epsilon was added to the Account differential.

The original fixture invalidates provider text caches when changing labels.
Direct original string assignment alone does not do that. Its previous
stale-label mismatch was a fixture defect, not a candidate rendering defect.

## Verification

Final reports each contain **358 cases, zero mismatches**:

- `reports/client/account-content-renderer-differential-native-v2-20261230.json`
- `reports/client/account-content-renderer-differential-sdk-v2-20261230.json`
- `reports/client/account-content-renderer-differential-sanitized-v2-20261230.json`

The v1 reports predate the additional Passkey image-transfer comparison.
The final reports compare all six measured range scalars, normalized
button/text commands, vector path fills, final Passkey image transfers,
target registration count/order and PIN reveal state exactly.

Coverage includes ordinary/degenerate constraints, retained versus shared
button width, start/center/end alignment, scale/shear/reflection transforms,
independent Passkey transitions, all provider link/mode combinations,
generation/hover/press/touch feedback, empty/Unicode/long text, empty and
multiline explanation, clip origins, and a seven-frame PIN sequence.
Original and candidate resource caches persist across these cases.

`tests/client/account-content-renderer-core.test.cpp` separately verifies
effect order, mouse/touch and stale-generation gates, mutation of later
children by earlier callbacks, PIN previous-frame drawing and culling,
dimension ownership, measurement invalidation and idempotent target cleanup.
Native ASan/UBSan execution passes. Its pinned-SDK program is registered in
`test-semantic.mjs`; the original comparison has its own Node test.

Reproduce the bounded differential:

```sh
node tools/client/recovery/account-content-renderer-probe.mjs \
  /private/tmp/account-content-new-report.json --emscripten
```

The declared text-width oracle is half-font-size per Unicode code point,
not the browser's font. Final image-transfer comparison does not establish
all intermediate raster-cache allocation/release equivalence. Registered
rectangle geometry has independent candidate checks, not an original
rectangle differential here.

## Remaining Work

The full page/controller, natural pointer/touch/scroll lifecycle, real
browser pixels and complete authorization effects are not accepted.
No real credentials, provider navigation, Ready or gameplay were executed.
No production switch or additional drawing on the frozen client occurred.

The next authorization boundary remains original `f1539`: clear mode and
retained assertion, invoke `preventSilentAccess`, capture the current
owner's submitted flag, perform `f2349`, then `f1535`, then request refresh
unless the captured owner existed and was unsubmitted. The owner flag is
captured after the browser call and before cleanup.

`f2349` ensures stored identity initialization, destroys any stored bundle,
removes only the stored OAuth2-data key, then initializes/destroys the
profile. `f1535` clears transient choice flags and the pending four-string
OAuth2 bundle before calling the common identity reaction. The full
storage/profile ownership behind those operations is still unresolved.
Existing Passkey effects describe this boundary but do not complete it.
An Account callback must not bypass that work by clearing a profile alone.
