# Home Discovery Terminal Ownership

This slice continues the recovery of the frozen `52618cae` discovery path. It
does not claim complete endpoint parsing, natural homepage equivalence, or
authorization equivalence.

## Verified

- `tools/client/recovery/home-discovery-terminal-probe.mjs` executes unchanged
  original message/close/completion functions with appended exports only.
- 39 scenarios cover the tenth accepted response, duplicate response counts,
  first/last winners, one-to-127 probe pools, and every-close sequences.
- The original callback selects the endpoint row by region, reports completion
  once, and then releases all remaining probe owners. Closing one probe leaves
  the other probes active; the final close transitions to completion without a
  selected server.
- Candidate native selection and close-state behavior match all 39 scenarios in
  native, pinned Emscripten and ASan/UBSan runs:
  `reports/client/home-discovery-terminal-differential-native-v2-20261230.json`,
  `reports/client/home-discovery-terminal-differential-sdk-v2-20261230.json`,
  `reports/client/home-discovery-terminal-differential-sanitized-v2-20261230.json`.
- `home-discovery-runtime.test.mjs` now checks that a close event releases its
  socket immediately and that later messages from that socket cannot affect the
  native owner.

## Deliberately Not Claimed

The original uses a descending-count pool ordering before terminal cleanup.
The pinned SDK `std::sort` tie ordering differs for equal counts. That was
recorded as a rejected library-selection experiment (`orderingMismatches` in
the reports), not copied into production. The candidate still needs a focused
recovery of the original pool comparator and terminal callback ownership before
its successful-terminal close order can be accepted.

Catalog object iteration order, complete request callback ownership, browser
URL adaptation, and full homepage/network acceptance remain separate work.
