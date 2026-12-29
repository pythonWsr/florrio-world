# Home Ready Model Evidence

This is the typed state and request model, not acceptance of the Ready
composite's rendering or entry into gameplay.

## Identity And Scope

- Original build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Original Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Candidate: `client/ui/home_ready.{hpp,cpp}`.
- Original Ready request: `f1501`; Ready/biome consumers: `f3674`.
- Original biome predicates: `f2007`, `f2009`.

Original function numbers and layouts are analysis locators, not candidate
runtime representation. See `home-ready-widget-evidence.md` for the complete
child tree and `home-readiness-evidence.md` for title-stage selection.

## Verified Behavior

`HomeReadyModel` retains two independently owned optimistic requests:

- Ready requests use reliable command 93 and one boolean byte. A request
  matching the effective value queues nothing. An active pending value wins
  while monotonic time is strictly before its 1000-millisecond deadline.
  At expiration its latch is cleared, then the first view's flag mask 2 is
  read. Without an active session owner a changed request cannot enqueue.
- Biome requests use reliable command 75 and a bounded unsigned varint.
  They require fresh profile, installed account data and the server time
  component, followed by the original biome predicate. The pending choice
  wins strictly before its 2000-millisecond deadline. After expiration
  fallback selection is read without clearing that independent latch.

The model takes a lazy clock callback so branches that do not consult time
do not sample it. Failed bounded enqueue attempts do not install optimistic
state. Those explicit sink-failure cases are candidate resource behavior;
the original queue allocates and does not expose this sink API.

The biome facts are derived from the existing profile fields. The optional
Hel deadline is compared against wire-delivered Unix seconds, never browser
wall time. An active session owner and a time component are separate facts:
the original time-presence predicate is the selected world's component-25
lifetime, confirmed by construction and destruction evidence.

## Differential Verification

`tests/client/home-ready-probe.test.mjs` runs typed native observations
against the unchanged original functions. Original code/data sections are
unchanged; only observation exports are appended.

- All 256 low-byte biome masks and absent/before/equal/after lock cases.
- 2,114 Ready request scenarios, including absent owner/view, both checked
  values, repeated requests, exact deadline neighbors, signed zero, NaN and
  infinities.
- Identical queued bytes, pending latch/value, and double deadline bits.
- Zero original host imports during the Ready-request observations.

The companion core test checks typed profile projection, separate optimistic
windows, server selection fallback and failed-sink behavior.

```sh
node --test tests/client/home-ready-probe.test.mjs
```

The original probe establishes bounded request and predicate equivalence.
Natural pointer/focus behavior, the complete renderer, real-server Ready
activation and full-homepage image/timing comparison remain separate checks.
