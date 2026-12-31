# Changelog Read State

Date: 2026-12-30. This is local WABT/static analysis and unchanged-original
function execution, not REA Evidence or complete original-page acceptance.

## Artifact And Scope

Original: `reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
The probe adds exports only; code and data sections retain their hashes.
Original memory locations are confined to analysis tooling, never candidate
runtime code.

| Original Function | Observation |
| --- | --- |
| 7450, `f_ozj` | Read the shared `changelog` storage record and compare its locale and newest-entry revision. |
| 2445, `f_bpc` | Store the current record once per runtime, setting the acknowledgement latch after the storage operation. |
| 2446, `f_cpc` | Compute and cache the newest parsed entry's display revision. |
| 1624, `f_mjb` | Previously recovered byte-preserving changelog parser. |
| 1259, `f_lva` | Selected locale owner, not a build identifier. |
| 3969 | Advance Changelog motion, acknowledge if page 3 is selected, then test visibility. |

Static anchors in `/private/tmp/florr-client-52618cae.dcmp`:
437429-437758, 741619-741709 and 586510-586545. WAT confirmation:
function 2445 starts at line 1192200, 2446 at 1192619, and 7450 at
2284524 in `/private/tmp/florr-client-52618cae.wat`.
These temporary decompilations can be regenerated from the original artifact.

## Recovered Semantics

The padded Base64 record encodes `locale + NUL + revision + NUL`.
Decoding accepts URL-safe alphabet digits and stops at the first invalid
character or padding. Only two bounded C-string fields are consumed; trailing
bytes do not affect the comparison.

A present record from another locale does not request attention. A same-locale
record requests attention only when its revision differs. Missing storage
initializes the record once and returns false. Opening Changelog acknowledges
it even when the panel's animation has not crossed the visible threshold.
Closing, reopening or removing storage later does not reset that runtime's
acknowledgement latch.

The revision uses only the newest parsed entry:

1. Hash its date with the pinned wasm32 libc++ string hash.
2. Append its unsigned decimal hash followed by a newline.
3. Append each body line's unsigned decimal hash followed by a newline.
4. Hash that combined text and format the result as unsigned decimal.

The original format strings were executed and asserted as `%zu\n` and `%zu`.
The earlier untested assumption of `%u` and `%08x` was incorrect and was fixed
before runtime integration. The embedded `en_US` revision is `634718120`.
The candidate calls actual `std::hash<std::string_view>` and `std::to_string`;
it introduces no handwritten Murmur implementation. This module is wasm32-only
because native 64-bit library hashing is not the required contract.

## Candidate Ownership

- `core/changelog_read_state.*` owns immutable locale/revision strings and the
  acknowledgement latch while borrowing the shared `LocalStorage`.
- `core/base64_record.hpp` extracts the existing verified Settings codec;
  Settings and Changelog now use the same implementation.
- `browser/changelog_revision.*` uses the pinned toolchain's standard library.
- `core/changelog_source.*` owns the first-use source decision. It copies
  `florrio_custom_changelog` before removing that key, parses the owned text
  once, and otherwise borrows the selected embedded locale resource. The page
  and read-state revision callback bind to this same parsed document.
- `HomeApplication` lazily creates the read-state owner on the first actual
  toolbar predicate or open-page acknowledgement, never from a snapshot.
- `ChangelogPage` invokes a typed callback after advancing motion and before
  its visibility early return. The owner is reset before shared storage is
  disposed.

The revision is parsed/hashed once per application lifetime. Storage reads
retain the previously recovered positive-cache semantics. The same
`LocalStorage` is shared with Settings and OAuth; no second JS state machine
or storage cache was added.

## Verification

Native and pinned Emscripten differentials each pass 40 scenarios, with eight
operations per scenario and zero mismatches. SDK cases additionally compare
the actual libc++ fingerprint. Coverage includes seven embedded languages,
twenty date/body lengths, Unicode, an empty-heading entry, absent/empty/current/
old/other-locale records, partial terminators, trailing bytes, invalid prefixes,
unpadded and URL-safe input, and unavailable storage.

The parser/fingerprint preparation runs in a separate original instance from
the read-state sequence. This prevents parser storage reads from warming the
capability/cache under test. Sequence fixtures seed only the observed immutable
locale/revision caches.

Reports:

- `reports/client/changelog-read-state-differential-native-v1-20261230.json`
- `reports/client/changelog-read-state-differential-sdk-v1-20261230.json`
- `reports/client/home-changelog-read-focused-probes-20261230-v1.log`
- `reports/client/home-changelog-read-focused-semantic-20261230-v2.log`
- `reports/client/home-changelog-read-retained-browser-semantic-20261230-v1.log`
- `reports/client/home-changelog-read-semantic-20261230-v1.log`
- `reports/client/home-changelog-read-original-probes-20261230-v1.log`
- `reports/client/home-changelog-read-release-native-20261230-v3/report.json`
- `reports/client/changelog-source-differential-native-v1-20261230.json`
- `reports/client/changelog-source-differential-sdk-v1-20261230.json`
- `reports/client/home-changelog-source-release-browser-20261230-v1/report.json`

The focused Settings local-record/storage probes pass after codec extraction.
The read-state core test passes native ASan/UBSan, including host-write
exception ordering and shared cache behavior. The retained diagnostic/release
owner/build/runner suite passes 90/90.
The complete retained-artifact browser group passes 191/191. The full semantic
run exits 0, including 155 Emscripten core programs, 31 standalone/191 browser/
30 core Node tests and 12 explicitly isolated legacy ABI skips. The complete
original-function probe group passes 94/94, exit 0.

The natural-input release check passes desktop, DPR2 and rotated phone.
Each captures 66 rendered button transform samples, verifies animated scale
and rotation, press-only behavior, one exact storage write on release/open,
scroll/close/reopen/resize, then reloads and confirms no attention or rewrite.
Each stores `en_US + NUL + 634718120 + NUL`. No external requests, page errors,
Ready action or separate runtime scripts are observed.

The source-lifetime differential passes 216 native and 216 SDK scenarios with
zero mismatches. It covers absent, empty, Unicode, NUL-prefixed and comment-only
overrides; startup versus lazy initialization; one-shot storage removal;
positive-cache retention; later external replacement; and empty parsed
documents. The SDK path computes the actual wasm32 libc++ revision for each
document.

## Remaining Boundaries

Allocation failure, malformed UTF-8, full touch/focus routing and whole
original-page pixel equivalence remain unaccepted. The synthetic
unavailable-storage and exception
tests are not real-browser quota/privacy-mode acceptance. The preview server
is an interoperability target only; it supplies none of these recovery rules.
