# Canonical Profile Cache Payload

This recovers only the canonical build/profile payload emitted by the
original cache writer, through the sparse-list terminator. It does not
recover the separate integrity trailer, encode a complete storage value,
restore cached accounts, or establish browser persistence/homepage acceptance.
No incomplete payload is written to `cached_account_data`.

## Identity And Boundary

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Original Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Original JS: `reference/52618cae/client.js`, SHA-256
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- C-style navigation artifact: `/private/tmp/florr-client-52618cae.dcmp`,
  SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.

The C-style artifact was read before the original instruction/WAT checks.
The cache writer is `f2356` / `f_qlc`, C-style lines 397693-399435 and
WAT beginning at 1055443. These are local artifact and execution
observations, not new REA Evidence records. No REA engine was started.

The writer begins with the 40-byte build string and NUL, then version 12,
the current three owned account strings, optional unsigned ban expiry and
following packed flag, two signed counters, 1190 inventory u32 values,
142 progress bytes, four packed flags, a signed counter, and a discarded
field canonicalized to zero. WAT 1055510-1055580 confirms the separate
version byte at the end of the build prefix.

The sparse extension sequence is fixed. It is not a copy of the received
command-72 blob:

| Canonical Tag | Serialization |
| --- | --- |
| 1 | Exactly 14 retained bitset bytes |
| 2 | Inner 85-byte mask, followed by u64 counts only for its set bits |
| 5 | Constant version 1, u32 counter, four selected descriptor alternatives |
| 6 | Exactly two little-endian bytes |
| 7 | Unsigned u32 |
| 8, 9 | Presence byte, then f64 only when present |
| 10 | Shop alternative; ten descriptor/quantity records when present |
| 11 | Optional f64 |
| 12 | Unsigned u32 |
| 13 | Optional f64 |
| 16 | Presence byte, then f64 and ZigZag i64 only when present |

Tags 3, 4, 14 and 15 are omitted. Gallery counts whose mask bit is clear,
and descriptor data whose alternative is empty, are not serialized.
Length prefixes and sparse deltas are regenerated canonically.

After the terminator, the original calls a separate provider and appends
two unsigned values before passing the whole buffer through its text
encoding/storage path. WAT 1061070 onward confirms this ordering.
That provider is outside this recovery. Its output is neither recreated
nor bypassed. The probe only parses past the two values to assert where
the already-emitted canonical body ends; it does not inspect their
algorithm or verify them.

## High-Level Module

`client/net/home_profile_snapshot.*` exposes:

```cpp
std::optional<std::size_t> home_profile_cache_payload_capacity(
    const HomeProfile&) noexcept;
bool write_home_profile_cache_payload(PacketWriter&, const HomeProfile&) noexcept;
```

The input is the owned, normalized value returned by `read_home_profile`.
The capacity function returns a conservative bound with checked string-size
addition. The writer uses caller-owned bounded output, typed fields,
`std::array`, `std::optional` and `std::bit_cast` for defined wire floating
bits. Integer helpers are bounded packet serialization, not memory-layout
emulation or replacements for the C++ standard library. It appends through
the sparse terminator and does not implement Base64 or storage effects.

No original address, object offset, slot, indirect table, heap access or
object-memory cast exists in this module. The independent analysis probe
keeps its explicit original fixtures separate from the replacement.

## Differential Verification

`tools/client/recovery/home-profile-snapshot-probe.mjs` appends one export
for unchanged `f2418`. The existing export transform asserts that all
non-export sections, including code/data, are preserved. The original
dispatcher parses each supplied profile and invokes its own cache writer.
Only the source-checked whole-memory copy import and the two original
storage bridge operations are allowed; every other import traps. Storage
is intercepted locally and never touches real browser storage.

The candidate driver independently parses the same profile with
`read_home_profile` and serializes the typed result. All 150 cases compare
the full canonical payload byte-for-byte, including:

- Minimal `0c00` fallback and complete default profiles.
- Owned/raw strings, unsigned ban values, packed flag positions and all
  16 combinations of the four fixed flags.
- u32 inventory widths, raw progress bytes, u64 gallery extremes and both
  signed i64 extremes.
- All recognized tags, explicit empty payloads and repeated replacements.
- Shop alternatives, descriptor selectors and quantities narrowed by the
  original reader.
- Floating normal/subnormal boundaries, both zero signs, infinities and NaN.
- Selected truncations after the first successfully terminated handle.

The observed original uses 1612 whole-memory-copy imports, one storage
accessibility check and 88 external writes. Equal canonical results
legitimately suppress writes through the original process-local cache.
The minimum original snapshot is 1544 bytes; its canonical payload is
1524 bytes. The difference is the separate trailer and is not silently
included in the recovered API.

The artifact-independent core suite tests canonical round-trip/idempotence,
field omission, unmasked count omission, owned strings, packed fields,
maximum-domain capacity, every insufficient output capacity, output guards,
prefix preservation, nonzero initial output size and a previously failed
writer. Native, ASan/UBSan and Emscripten/Node executions passed on
December 29, 2026. The Wasm test uses the project's 1 MiB stack and overflow
checking, not the toolchain's default small test stack.

```sh
c++ -std=c++20 -O1 -Wall -Wextra -Werror -Iclient tests/client/home-profile-snapshot-core.test.cpp client/net/home_profile_snapshot.cpp client/net/home_profile.cpp client/net/packet_reader.cpp client/net/packet_writer.cpp -o /private/tmp/florr-home-profile-snapshot-core-test
/private/tmp/florr-home-profile-snapshot-core-test
c++ -std=c++20 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -Iclient tests/client/home-profile-snapshot-core.test.cpp client/net/home_profile_snapshot.cpp client/net/home_profile.cpp client/net/packet_reader.cpp client/net/packet_writer.cpp -o /private/tmp/florr-home-profile-snapshot-sanitized-test
/private/tmp/florr-home-profile-snapshot-sanitized-test
env EM_FROZEN_CACHE=1 EM_CACHE="$PWD/build/client/emscripten-cache" em++ -std=c++20 -O2 -Wall -Wextra -Werror -fno-exceptions -fno-rtti -Iclient tests/client/home-profile-snapshot-core.test.cpp client/net/home_profile_snapshot.cpp client/net/home_profile.cpp client/net/packet_reader.cpp client/net/packet_writer.cpp -sENVIRONMENT=node -sMODULARIZE=0 -sWASM_ASYNC_COMPILATION=0 -sEXIT_RUNTIME=1 -sFILESYSTEM=0 -sSTACK_SIZE=1048576 -sSTACK_OVERFLOW_CHECK=2 -o /private/tmp/florr-home-profile-snapshot-core.cjs
node /private/tmp/florr-home-profile-snapshot-core.cjs
node --test tests/client/home-profile-snapshot-probe.test.mjs
node tools/client/recovery/home-profile-snapshot-probe.mjs --out reports/client/home-profile-snapshot-observation-20261229.json
```

The source module and independent core test require no reference artifact,
analysis directory, original runtime, server or historical goals.
Production/homepage wiring is deliberately unchanged. Successful full
cache persistence remains pending its separate established integrity/text
boundary and a real browser acceptance check.
