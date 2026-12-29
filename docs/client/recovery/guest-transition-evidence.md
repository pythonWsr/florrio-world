# Guest Selection Transition

This document records the bounded transition from the title-page Guest action
to the native identity operation. It deliberately stops before successful
profile parsing and before entering the playable world.

## Source Identity

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Frozen Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Frozen JavaScript SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Decompiled navigation artifact:
  `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.

The original function numbers and data locations below are analysis locators
only. They are not candidate runtime dependencies.

## Immediate Guest Action

The title-page button handler is `f3611` / `f_xhe`, dcmp lines
524360 onward. After the button hit test and row drawing, the Guest branch
reaches the following ordered boundary (524547-524563):

1. It checks that the current owner is the expected current owner and that
   the owner's local selection precondition allows the action.
2. It initializes the shared account-data subsystem lazily if needed.
3. If account data is absent, or one of the pending/profile-related choice
   flags requires refresh, it calls `f1539` / `f_fgb`.
4. It sets the low Guest selection bit.
5. It calls `f839` / `f_hfa`, which refreshes the current owner's identity
   selection and scene-side state.

The Guest selection bit is therefore an immediate native intent. It does not
mean that a profile was received, parsed, or accepted.

The typed candidate boundary is:

```cpp
net::IdentityInputs inputs;
inputs.guest_selected = true;
const net::IdentitySubmission intent = operation.submit(inputs);
```

For a fresh operation, `intent.primary` is
`net::IdentityAction::initialize`, and the one-shot operation latch is set.
The reliable queue remains the caller's responsibility; the recovered
application command is the single byte written by
`write_initialize_command`. `IdentityOperation::submit` does not infer HTTP
authorization, profile readiness, or a socket phase.

## What `f1539` Clears

`f1539` / `f_fgb`, dcmp lines 249077 onward, first clears the passkey/login
selection mode. If the auxiliary pending OAuth2 bundle exists, it destroys
its owned values and clears its presence latch. It then calls the original
selection refresh (`f_bgb` / `f1535`) and marks the refresh boundary.

This reset is conditional in `f3611`: the Guest action invokes it when account
data or the observed choice/profile flags require it. It is not evidence that
HTTP verification succeeded or that a complete profile is now available.

## Stage Selector And Scene Gates

`f665` / `f_py`, dcmp lines 144226-144276, is the native stage selector used by
the title/account parent. Its bounded early results are:

| Condition | Selector result |
| --- | ---: |
| No stored OAuth2 data, pending OAuth2 login, Passkey login mode, or Guest selection | `-1` |
| Any one of those selections is present, but no current entry or no internal session pointer | `1` |
| A current entry exists and its internal session pointer is non-null | `2` |
| Later profile/account checks | `3`, `4`, `5`, or `6` according to their own latches and timing |

The selector's result `1` is the first post-selection transition. It must not
be renamed `profile_ready`. The later branches require the original current
entry, account-data/profile flags, and additional latches; they are not
produced by setting `guest_selected`.

`f839` / `f_hfa`, dcmp lines 165292 onward, refreshes the current owner's
selection and sets a scene-side flag only after resolving the current entry
and scene references. `f891` / `f_hha` and `f664` / `f_oy` then apply their
separate scene/category gates. The recovered typed predicates and their exact
ordering are in [home-authorization-gates-evidence.md](home-authorization-gates-evidence.md).

## Safe Integration Matrix

| Field/effect | Guest click can set immediately? | Evidence boundary |
| --- | --- | --- |
| `guest_selected` intent | Yes | `f3611` writes it before `f839` |
| Native `initialize` action | Yes, through a fresh `IdentityOperation` | `f2347` eligibility and primary routing |
| `IdentityOperation` submission latch | Yes | `f2347` sets it before routing |
| `login_choices` refresh request | Conditional | `f1539` / `f839` path |
| Current scene/entry available | No | Owner/session construction and later callbacks |
| Profile/account data present | No | Native profile reader and account-data lifecycle |
| `profile_ready` | No | Not established by Guest click or HTTP 204 |
| Ready/playable-world UI | No | Requires later server/profile and scene evidence |

The project HTTP adapter may authorize a bearer or permit an anonymous guest
session, but it must not silently set `guest_selected`, Passkey mode,
`profile_ready`, or the original owner's generation. Those are distinct
state machines.

## Mobile Runtime Observation

The original browser probe now accepts the explicit `phone` device fixture:
390×844 CSS pixels, DPR3, iPhone Mobile UA, touch enabled. With the original
host's established `data-fake-landscape` CSS, the native canvas is
`2532×1170` and the title/login stack is rotated as a complete landscape
surface. The original GuestInfo lines are fully visible; no text wrapping or
horizontal clipping is introduced by the client.

Observed report and screenshot:

- `reports/client/original-phone-20261228-rotated/report.json`
- `reports/client/original-phone-20261228-rotated/page.png`

The host CSS is the existing rule from `web/index.html` and archived
`reference/*/index.remote.html`:

```css
#canvas[data-fake-landscape="true"],
#textInputContainer[data-fake-landscape="true"] {
  width: 100dvh;
  height: 100dvw;
  transform: translate(100dvw, 0) rotate(90deg);
  transform-origin: left top;
}
```

The candidate must reproduce this host surface behavior. A portrait canvas
with the unrotated logical width is not evidence for a GuestInfo wrapping fix.

## Post-Selection Browser Boundary

An original-client desktop probe with the natural Guest pointer sequence
(`reports/client/original-desktop-login-guest-20261228`) records the first
visible post-selection state without entering the playable world:

- The Guest, Passkey, Discord, Apple, and GuestInfo labels disappear during
  the transition.
- `florr.io` remains centered and `Connecting...` appears beneath it. The
  connecting text is present from the captured frame 15 onward in this
  controlled-failure run.
- Four top-left toolbar controls are visible by frame 15. At frame 30 the
  Settings tooltip is visible; the recorded Settings click opens the original
  Settings panel at frame 40, and Escape closes it by frame 80.
- Discovery retries remain native network behavior. In this run the
  controlled-failure requests occur at frames 0, 8, 25, 54, and 97; no
  WebSocket is opened and no profile or playable-world state is inferred.

The frame-80 screenshot is a stable reference for the post-selection title
surface:

- `reports/client/original-desktop-login-guest-20261228/frame-80.png`
- `reports/client/original-desktop-login-guest-20261228/report.json`

This observation is a rendering/state boundary only. It does not authorize
the candidate to claim successful account authorization, profile readiness,
or a Ready/playable state.
