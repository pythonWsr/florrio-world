# Home Profile Tail Ledger

This records the fixed-field recovery after `HomeProfileHeader` and the
sparse extension contract for original `f2545`. The typed reader now owns
the complete outer profile boundary. Extension 15 remains an explicitly
opaque owned settings wire payload; this is not a profile-readiness or
authorization claim.

Source identities and the distinction between C-style navigation output,
WAT and original runtime observations are in
`docs/client/recovery/home-profile-evidence.md`. All C-style ranges below
are absolute one-based lines in
`/private/tmp/florr-client-52618cae.dcmp`, SHA-256
`1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
The WAT function declaration is absolute line 1241240.

## Fixed Fields

Immediately after the two header signed i64 reads, `f2545` reads:

| Order | Wire Data | Original Destination | C-Style Lines |
| --- | --- | --- | --- |
| 1 | Exactly 1190 unsigned varuint32 counters | Contiguous inventory storage | 451934-452138 |
| 2 | Exactly 142 raw bytes | Progress bytes | 452139-452156 |
| 3 | Four packed bits | Four distinct boolean stores | 452157-452222 |
| 4 | One ZigZag signed i64 | Separate counter after experience | 452223 |
| 5 | One unsigned varuint32, consumed but not retained | No value store | 452224-452280 |
| Boundary | Sparse extension list | First accumulated field tag | 452473-452617 |

The inventory loop has two equivalent byte-alignment branches, each
bounded by the literal 1190. Missing values become zero. The progress
loop similarly stores zero for every missing byte. Each packed bit
defaults false if unavailable; the signed read aligns past the partially
consumed packed byte. The following discarded integer still consumes up
to five bytes using the same continuation-bit stopping behavior.

WAT absolute lines 1243229 and 1243476 contain the two inventory loop
bounds; 1243530 contains the 142-byte bound. Lines 1243535-1243749
cross-check all four bit stores followed by the signed helper call.

The current server calls the fourth packed bit `has_passkey`.
The other three flags, the meaning of each raw progress bit, the extra
inventory row and the later signed counter need native consumer proof.
They should remain neutral typed wire fields until then.

### Typed Fixed Boundary

`client/net/home_profile.*` now also exposes
`HomeProfileFixedFields/read_home_profile_fixed_fields(PacketReader&)`.
It composes the unchanged owned header with `std::array` storage for
1190 u32 counters, 142 raw progress bytes, four neutral flags and the
later signed i64. The following u32 is read and discarded. It stops
before the first extension tag, including when that tag is malformed.
The existing prefix and header APIs retain their earlier boundaries.

The reader returns a present result once the original version/first-handle
gate succeeds. Each later read continues despite `PacketReader::failed()`:
missing inventory and progress values become zero, missing flags become
false, and incomplete integers retain their available low groups. No
whole-profile validity or native presence flag is inferred from this
bounded result. All implementation storage is typed and owned; the
original memory locations exist only in the original-only probe.

`tools/client/recovery/home-profile-fixed-probe.mjs` appends only an
export for the unchanged `f2545`. It verifies original Wasm/JS identities
and preserved code/data sections, traps every import except the original
`a.Ka` complete-memory copy, and compares all 1190 counters and all
142 raw bytes before writing compact report digests. Its 70 cases cover
u32 widths, raw progress, all 16 packed flag combinations, signed i64
extremes, selected inventory/progress truncations, every signed/discarded
integer truncation, malformed fifth u32 bytes and invalid entry gates.
136 `a.Ka` calls and no other host imports were observed.

Complete inputs carry a recognized two-byte extension and terminator:
the original ends five bytes after the typed boundary. That confirms the
fixed parser leaves the extension tag unread without patching an early
return into the original. The report records original final cursors
separately:
`reports/client/home-profile-fixed-observation-20261228.json`.

`tests/client/home-profile-fixed-core.test.cpp` is independent of all
original artifacts. It additionally checks every partial encoding of
every inventory position, every progress-byte truncation, 560 packed
flag/signed/discarded combinations, immutable owned results, all seven
starting bit alignments, optional replacement and unread extension
sentinels. Focused native, ASan/UBSan and Emscripten/Wasm executions
passed on December 28, 2026.

```sh
c++ -std=c++20 -O1 -Wall -Wextra -Werror -Iclient tests/client/home-profile-fixed-core.test.cpp client/net/home_profile.cpp client/net/packet_reader.cpp -o /private/tmp/florr-home-profile-fixed-core-test
/private/tmp/florr-home-profile-fixed-core-test
env EM_FROZEN_CACHE=1 em++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-exceptions -fno-rtti -Iclient tests/client/home-profile-fixed-core.test.cpp client/net/home_profile.cpp client/net/packet_reader.cpp -sENVIRONMENT=node -sMODULARIZE=0 -sWASM_ASYNC_COMPILATION=0 -sEXIT_RUNTIME=1 -sFILESYSTEM=0 -o /private/tmp/florr-home-profile-fixed-core.cjs
node /private/tmp/florr-home-profile-fixed-core.cjs
node tools/client/recovery/home-profile-fixed-probe.mjs --out reports/client/home-profile-fixed-observation-20261228.json
node --test tests/client/home-profile-fixed-probe.test.mjs
```

## Sparse Extensions

The native parser starts an unsigned accumulated tag at zero. Each
unsigned varuint32 tag is converted to a delta by XOR with 1. A zero
delta ends the list; otherwise the delta is added to the accumulated
tag. The original then dispatches tags 1 through 16. This is structural
tag framing, not encryption.

Each recognized extension consumes a length-prefixed payload, either
inline or through its helper. The native reader clamps each declared
payload length to the remaining input. An unrecognized tag takes the
default branch without a generic payload skip, so it must not be
modeled as an arbitrary forward-compatible TLV reader.

| Tag | Observed Payload And Helper | C-Style Branch |
| --- | --- | --- |
| 1 | Length-bounded 14-byte bitset; short payload zero-filled, long payload fully consumed but only first 14 copied | 452618-452703 |
| 2 | Length-bounded subreader, `f2543` / `f_vsc`; 5528-byte gallery result | 452704-452781 |
| 3 | First bit of first payload byte, false for empty payload; full payload consumed | 452782-452860 |
| 4 | Entire length-bounded payload discarded | 452861-452932 |
| 5 | Length-bounded subreader, `f2542` / `f_usc`; discarded u32, retained u32 and four tagged two-byte values | 452933-453010 |
| 6 | First two bytes as little-endian fixed data, short payload zero-padded; excess consumed | 453011-453092 |
| 7 | `f2541` / `f_tsc`: length-bounded unsigned varuint32 | 453093-453095 |
| 8 | `f1282` / `f_iwa`: length-bounded optional normalized f64 | 453096-453098 |
| 9 | `f1282` / `f_iwa`: same optional normalized f64 | 453099-453101 |
| 10 | Length-bounded subreader, `f2540` / `f_ssc`: two-alternative shop union | 453102-453177 |
| 11 | `f1282` / `f_iwa`: optional normalized f64 | 453178-453180 |
| 12 | `f2541` / `f_tsc`: length-bounded unsigned varuint32 | 453181-453183 |
| 13 | `f1282` / `f_iwa`: optional normalized f64 | 453184-453186 |
| 14 | Length-bounded optional value, `f2539` / `f_rsc`: unsigned varuint64 plus unsigned varuint32 | 453187-453275 |
| 15 | Length-bounded subreader, `f1281` / `f_hwa`; decoded output is a 967-byte settings object, not a 967-byte wire record | 453276-453353 |
| 16 | Length-bounded optional normalized f64 followed by ZigZag signed i64 | 453354-453467 |

The dispatch branch locations are observed native structure. Names such
as talents, gallery, visited maps, selected map, Trader, Oracle, shop,
Bonus and Crystal energy in the current server writer are corroborating
project labels, not substitutes for native UI-consumer evidence.

### Helper Details

`f2543` / `f_vsc` (451129-451315) reads an inner length-bounded
85-byte mask, zero-padding a short mask. It then visits exactly 680 bits
in ascending order. Every set bit reads one **unsigned varuint64** count;
unset bits retain zero. The full output is 85 mask bytes, three alignment
bytes and 680 eight-byte counters. The current server sends 85 species
with eight rarity bits each but stores their counts as u32; a recovered
client model must preserve the native u64 wire width.

`f2542` / `f_usc` (450974-451128) discards one varuint32, reads a second
u32 into its output, then invokes `f1280` four times.
`f1280` / `f_gwa` (217851-217984) reads a union selector: zero clears
the value, one or two read a two-byte descriptor through `f856`, and
values above two leave the destination unchanged. Its output is two
descriptor bytes plus a one-byte discriminator, not a pair of i64s.
`f856` / `f_yfa` (166849-166982) reads a low-byte varuint type and,
when that byte is nonzero, a following rarity byte. Types outside 1-84
or rarities outside 0-9 become the zero pair. The selector remains one
or two even when its descriptor becomes zero. This is the existing
`PacketReader::read_mob_pair()` domain; its union's UI meaning still
requires consumer recovery. `f2542` clears all four discriminators
before those reads, so each repeated tag 5 rebuilds its descriptor
aggregate rather than retaining a previous tag's unknown-selector value.

`f2541` / `f_tsc` (450789-450973) consumes the full declared/clamped
payload and reads one bounded u32 from it. An empty payload returns zero;
extra payload bytes are ignored.

`f1282` / `f_iwa` (218944-219113) consumes the full declared/clamped
payload. Empty payload or a clear first presence bit clears the optional.
A set bit returns a present optional, even if fewer than nine payload
bytes exist; the value then falls back to zero. With nine or more bytes,
the following little-endian f64 is retained only when finite and its
absolute value is at least the smallest normal double (`2^-1022`).
NaN, both infinities, both zero signs and all subnormals become positive
zero. Negative normal finite values are retained.

This threshold requires the WAT cross-check: the C-style navigation
artifact renders its underflowed decimal literal as `0.0`. WAT absolute
lines 419220-419259 retain the exact `0x1p-1022` literal, and original
execution confirms the difference for negative zero and subnormals.

`f2540` / `f_ssc` (450632-450788) reads a union selector. Selector zero
clears the locked-shop alternative. Selector one calls `f1608`, which
visits exactly ten offer records (278945-279042), each with a descriptor
and a quantity byte derived from a varuint. Selectors above one do not
change the destination. The outer `f2545` already bounds the subreader.
The descriptor helper is `f479` / `f_lr` (118860-118993), with the
same type-then-rarity wire order but a 1-118 type domain, matching
`PacketReader::read_petal_pair()`. Quantity consumes the entire bounded
u32 encoding but stores only its low byte. Malformed fifth type bytes
are consumed and discarded before the rarity byte.

`f2539` / `f_rsc` (450527-450630) reads one unsigned varuint64 and one
unsigned varuint32. In tag 14, the packed optional presence bit has
already been consumed, so the helper first aligns to the next byte.
The two values are not ZigZag signed integers.

Tag 16 duplicates the same optional f64 normalization inline and reads a
ZigZag signed64 after it. A short present payload may therefore retain
a zero timestamp and decode the remaining available bytes as the
signed value rather than rejecting the extension.

## Typed Full Boundary

`HomeProfile/read_home_profile(PacketReader&)` composes the unchanged
`HomeProfileFixedFields` boundary with owned `HomeProfileExtensions`.
Gallery masks and counts are `std::array` values, descriptor alternatives
have a typed discriminator and `TypeRarity`, shop is an optional array
of ten typed offers, and optional pairs preserve their signed/unsigned
widths. The function does not publish native object presence, readiness,
or account authorization.

Every recognized outer payload is copied using its declared/clamped
length into an owned temporary, then parsed through `PacketReader`.
The outer cursor consumes all available payload bytes even if a helper
needs fewer bytes or its local reads fail. Declared lengths larger than
the available bytes set the outer reader diagnostic without rejecting
the installed profile. Local subreader failures are not promoted to
whole-profile rejection. This retains empty/short payload fallbacks,
`0c00` acceptance, and low groups from incomplete integers.

Repeated scalar, bitset, gallery and optional fields replace their
previous values. Repeated tag 5 rebuilds its aggregate. Shop selector
zero clears, one rebuilds all ten offers, and larger values retain the
previous shop. Tag 16 presence clear removes both values. The typed
tag 3 uses `optional<bool>` solely to distinguish absence of that tag
from a present false value; that additional wire-presence distinction
does not infer another original UI state.

Tag 15 is the deliberate remaining semantic boundary.
`HomeProfileSettingsPayload::bytes` owns its entire declared/clamped
wire payload, including empty and over-967-byte payloads, and a repeated
tag replaces the previous owned payload. It is not padded or truncated
to 967 bytes and is not reinterpreted as the original settings object.
`f1281` parses and normalizes a variable-length settings format before
the original copies its 967-byte result. A separate typed settings
parser can consume these preserved wire bytes without introducing
original object-layout offsets into this module.

### Verification

`tests/client/home-profile-tail-core.test.cpp` needs no frozen artifact.
It covers all tags in one owned profile, duplicate replacement for
every retained field, explicit shop union branches, descriptor domains,
u64 gallery extremes, short masks, unsigned tag 14, normalized f64s,
short-present tag 16 signed decoding, settings wire ownership,
oversized declared lengths, unknown tags, terminator boundaries,
starting bit alignment and the unchanged version/first-string gate.

`tools/client/recovery/home-profile-tail-probe.mjs` appends exports for
unchanged original `f2545` and `f1280` only. Its code and data section
digests remain unchanged. It asserts original output values before
compact projection digests and records all final cursors. Its 105
cases cover the typed fields except structured settings semantics,
duplicate rules, normalized f64s including the normal/subnormal
boundary, u64 gallery counts, unsigned tag 14, tag 16 signed extremes,
shop low-byte quantities, unknown-tag no-skip behavior and truncated
declared lengths. Only original `a.Ka` complete-memory copies are
allowed host imports; 209 such calls and no other host imports were
observed.

Focused native and ASan/UBSan executions, the previous prefix/header
and fixed-field suites, original differential assertions, and an
Emscripten/Wasm execution passed on December 28, 2026. The Wasm test
uses the existing browser target's 1 MiB stack and enables stack
overflow checks; the assertion suite intentionally holds several full
profiles simultaneously and exceeds Emscripten's default 64 KiB test
stack.

```sh
c++ -std=c++20 -O1 -Wall -Wextra -Werror -Iclient tests/client/home-profile-tail-core.test.cpp client/net/home_profile.cpp client/net/packet_reader.cpp -o /private/tmp/florr-home-profile-tail-core-test
/private/tmp/florr-home-profile-tail-core-test
c++ -std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -Iclient tests/client/home-profile-tail-core.test.cpp client/net/home_profile.cpp client/net/packet_reader.cpp -o /private/tmp/florr-home-profile-tail-sanitized-test
/private/tmp/florr-home-profile-tail-sanitized-test
env EM_FROZEN_CACHE=1 em++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-exceptions -fno-rtti -Iclient tests/client/home-profile-tail-core.test.cpp client/net/home_profile.cpp client/net/packet_reader.cpp -sENVIRONMENT=node -sMODULARIZE=0 -sWASM_ASYNC_COMPILATION=0 -sEXIT_RUNTIME=1 -sFILESYSTEM=0 -sSTACK_SIZE=1048576 -sSTACK_OVERFLOW_CHECK=2 -o /private/tmp/florr-home-profile-tail-core.cjs
node /private/tmp/florr-home-profile-tail-core.cjs
node tools/client/recovery/home-profile-tail-probe.mjs --out /private/tmp/florr-home-profile-tail-observation.json
node --test tests/client/home-profile-tail-probe.test.mjs
```

## Ownership And Remaining Work

The original zero/default-initializes a local extension aggregate before
reading the sparse list. After the list it copies 5633 bytes into the
first native extension region, resolves the shop union through an
indirect copy operation, copies another 1098-byte region and sets a
separate native field (453468-453481). This is more than a list of
independent scalar writes.

The existing typed header remains intentionally stopped before the first
inventory counter; the separate fixed-field API stops before the first
extension tag. Remaining recovery includes:

- Native consumer names for neutral flags, counters and extension 3/5/14.
- Structured settings semantics for extension 15, beyond its owned wire boundary.
- Broader malformed input and overflow combinations beyond the asserted cases.
- Separate evidence for readiness transitions and native homepage wiring.
