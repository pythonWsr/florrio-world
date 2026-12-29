# Home Profile Header Evidence

This recovers the entry prefix and the fields before the inventory counters
of the frozen original client's `f2545`. It is not the complete profile
reader, native account-data object, account authorization, homepage startup
or a profile-readiness signal.

## Source Identity

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Original Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- WAT: `reference/52618cae/evidence/protocol/new.wat.gz`, compressed SHA-256
  `384ba67c413e319ccdf834f3692556850b6c13e768c2736f8788f60046f5d61c`.
- C-style navigation artifact: `/private/tmp/florr-client-52618cae.dcmp`,
  SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
  This is generated `wasm-decompile` output, not original C++.

The C-style artifact was read before WAT cross-checks. C-style line numbers
below are absolute and one-based; WAT line numbers are one-based within
`f2545`, counting its `(func` declaration as line 1. REA MCP tools were not
available. These are local static-artifact observations, not REA Evidence.
The installed REA doctor reported a stale Codex registration; no configuration
or analysis-engine installation was changed.

## Observed Entry Flow

`f2545` / `f_xsc` spans C-style lines 451431-453484:

1. If native account data already exists, it is destroyed and its presence
   flag is cleared before reading the new version (451444-451447; WAT 8-15).
2. It reads an unsigned varuint32, first advancing past a partially consumed
   bit byte when necessary (451450-451576; WAT 23-439).
3. A value other than `12` immediately returns (451578; WAT 440-443).
4. Version `12` requires at least one following byte, and scans the first
   string to a NUL within the reader's declared byte range. A missing byte or
   unterminated string returns without creating account data
   (451579-451588; WAT 444-479).
5. Only after the bounded NUL scan succeeds does it compute the length and
   copy the handle into owned native string storage
   (451589-451606; WAT 480-538). Empty strings are accepted, and no UTF-8
   validation appears in this prefix.
6. It then initializes the rest of the native object, sets its presence flag,
   and continues parsing the remaining profile fields. The presence store is
   WAT 1133-1135, before the subsequent fields are read. It is not a
   whole-packet validity or readiness check.

The native first-string storage is separate from the connection/account token.
Existing project protocol evidence identifies this field as the public account
handle. The recovery therefore names it `public_handle`, not a bearer token.

## Bounded Interface

`client/net/home_profile.*` exposes `read_home_profile_prefix(PacketReader&)`
returning an optional `HomeProfilePrefix`. The result owns the handle and
leaves all later bytes unread. Assigning this returned optional replaces or
clears a previously retained prefix; the function does not own or publish
native account-data state.

The following distinctions are intentional:

| Input | Prefix Result | Cursor | Reader Diagnostic |
| --- | --- | --- | --- |
| Empty | None | 0 | Failed read |
| `0b00` | None | 1 | No truncated read |
| `0c` | None | 1 | Missing handle |
| `0c61` | None | 2 | Unterminated handle |
| `0c00` | Present, empty handle | 2 | No prefix failure |
| `0c61626300` | Present, `abc` | 5 | No prefix failure |
| `0c61626300ff80` | Present, `abc` | 5 | Remainder untouched |

In particular, `0c00` is not rejected merely because the handle is empty.
Conversely, a successful prefix is not called `account_data` or
`profile_ready`: this module has not decoded the rest of `f2545`'s object.
The original's early presence store cannot be substituted for a recovered
complete profile.

`PacketReader::failed()` is a separate bounded-reader diagnostic; the
original four-word reader has no such stored failure field. Prefix acceptance
uses the recovered varuint value and successful NUL consumption. For example,
`8c0000` is a noncanonical but accepted encoding of version 12 plus an empty
handle. The fifth-byte overflow case `8c8080801000` also has low u32 value 12
and an empty terminated handle, but the existing reader marks its oversized
varuint diagnostic. The result and that diagnostic are intentionally not
collapsed into a new original-client validation rule.

## Header Fields And Boundary

`read_home_profile_header(PacketReader&)` returns an optional owned
`HomeProfileHeader`, preserving the same version and first-string acceptance
gate. After that gate, the native function does not reject later missing or
unterminated strings. Its observed order is:

| Order | Recovered Field | Native Operation | C-Style Lines |
| --- | --- | --- | --- |
| 1 | `public_handle` | Bounded successful NUL scan | 451579-451606 |
| 2 | `support_pin` | Bounded string, including unterminated remainder | 451804-451827 |
| 3 | `nickname` | Bounded string, including unterminated remainder | 451828-451850 |
| 4 | `ban_until` | Packed presence bit, optional unsigned varuint64 | 451851-451912 |
| 5 | `flag_after_ban` | One packed bit | 451914-451931 |
| 6 | `first_signed_counter` | `f1283` ZigZag signed i64 | 451932 |
| 7 | `experience` | `f1283`, immediately passed to `f2544` | 451933 |
| Boundary | First inventory counter | Start of 1190 unsigned varuint32 loop | 451934-452138 |

WAT lines 1136-1598 within `f2545` cross-check the second and third strings,
optional ban, following flag and both signed reads. In the locally generated
WAT, the function declaration is absolute line 1241240; the two calls to
`1283`, followed by `2544`, occur immediately before the inventory loop.
The signed helper is `f1283` / `f_jwa`, C-style lines 219114-219165.

When the ban is absent, its presence bit and `flag_after_ban` share the same
byte at bits zero and one. When it is present, its unsigned integer first
aligns to the next byte, and the following flag occupies bit zero of a new
byte. The first signed counter aligns past the partly consumed flag byte.
The header parser deliberately stops after the second signed read, with
the first inventory value untouched.

The second signed value is named `experience` because the original passes
it to the already recovered experience/level update `f2544`
(451317-451429), not merely because of the server writer's field name.
The first signed value is formatted as a signed decimal by `f2120`
(346258-346305). Its original UI label has not yet been proved, so the
typed header retains the neutral name `first_signed_counter` even though
the current server calls it `stars`.

The field names are also checked against native consumers. `f1453`
(239235-239305) passes the second string to the original
`UI/Login/SupportPIN` resource, whose native data string is at 416061.
`f2042` (334323-334385) displays the third string or the
`UI/Login/GuestName` fallback at 395394. `f2245`
(384890-384984) consumes the optional expiry with
`UI/Banned/Permanent` / `UI/Banned/TimeLeft` and subtracts world time
from it. The unsigned wire type is preserved separately from the
current server's signed storage policy.

Missing later fields retain native fallback behavior: strings own the
bounded remaining bytes, missing bits are false, absent integers are zero,
and truncated varints retain their available low groups. A present ban bit
with no following value therefore becomes a present optional containing
zero, not an absent optional. Reader diagnostics stay independent of the
optional result.

## Original Runtime Cross-Check

A bounded Node probe appended only an export for function 2545 using the
existing `addFunctionExports` helper. Its preservation check confirmed the
code and data sections were unchanged. All imports trapped except `a.Ka`,
whose original `client.js` line 241 body is `P.copyWithin(a,b,b+c)`; that
memory-copy import was bound to the same complete-memory operation.

The unmodified native function returned without unexpected imports or traps
for the first six inputs in the table. It also accepted `8c8080801000` with
cursor 6 and account-data presence 1. For `0c00`, its final cursor was 2,
bit cursor 0, account-data presence 1 and owned handle length 0. For the
trailing-data input `0c61626300ff80`, its final cursor was 7, whereas this
prefix module intentionally stops at 5. The difference is expected: the
original continues reading later fields with absent-value fallbacks, and
this module does not claim to recover those effects.

These are ordinary local runtime observations, not REA Evidence records or
an end-to-end browser/server comparison.

The repeatable `tools/client/recovery/home-profile-header-probe.mjs` now
extends that check to 33 cases. It appends only an export for `f2545`,
checks the original Wasm and JS identities, verifies all non-export
sections remain unchanged and traps every import except the same
source-bound `a.Ka` copy operation. The observed run made 56 `a.Ka` calls
and no other host calls.

The probe covers ban absence/presence, both packed-flag placements,
unsigned maximum expiry, both signed i64 extremes, strings of lengths
0/10/11/32/256, raw non-UTF8 bytes, every truncation of a multibyte header,
minimal installed data and both noncanonical and overflowing version
encodings. Complete fixtures put `0x12345` and `0x1abcde` at the first two
inventory positions; the original stores both there, corroborating the
header boundary without altering or early-returning from its reader.
The native final cursor is recorded separately from the intentionally
earlier typed header boundary.

Observed report:
`reports/client/home-profile-header-observation-20261228.json`.

```sh
node tools/client/recovery/home-profile-header-probe.mjs --out reports/client/home-profile-header-observation-20261228.json
node --test tests/client/home-profile-header-probe.test.mjs
```

## Tests And Limits

`tests/client/home-profile-core.test.cpp` covers all single-byte unsupported
versions, a multibyte unsupported version, each truncated prefix length,
`0c00`, a trailing unread remainder, owned byte-preserving strings, nonzero
reader cursors, all seven partial-byte alignments, optional replacement and
the distinction between version acceptance and reader diagnostics.
The header cases additionally cover 490 combinations of optional expiry,
flag placement and two signed i64 boundaries; each multibyte-header
truncation; owned second/third strings with and without terminators;
raw bytes; and an exact unread inventory sentinel. The focused native
test and original-only Node test both passed on December 28, 2026.

No replacement production host or server route is selected by this module.
The separate fixed-field API and its focused tests are documented in
`docs/client/recovery/home-profile-tail-evidence.md`; it does not change
this header boundary. Extension fields, native side effects and full-reader
end cursor still need recovery before promoting either bounded result to
a complete account-data model.
