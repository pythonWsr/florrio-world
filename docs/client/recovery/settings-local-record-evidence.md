# Complete Local Settings Record

## Scope And Identity

`client/ui/settings_local_record.{hpp,cpp}` supplies the complete typed
`SettingsLocalRecordCodec` dependency to `SettingsPreferencesOwner`.
`SettingsLocalRecordOwner` owns favorites for the full preferences lifetime;
quality/scale updates cannot replace the record with a scalar-only encoding.
The implementation uses ordinary strings, RAII, `PacketReader`/`PacketWriter`,
and a verified upstream hash-set implementation. Original indices and memory
locations occur only in the independent observer and this analysis.

Original build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
Wasm SHA-256:
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
JavaScript SHA-256:
`bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.

REA tools were unavailable. The evidence here is local WABT output, the supplied
`agent/client-analysis/{index,focus,flow}.py` tools, and unchanged-body Wasm
execution, not REA Evidence.

## Original Paths

- Startup `f588`, original body `[351033,353405)`, loads `florrio_settings`
  through storage read `f610`, then Base64 decode `f1083`.
- Save callback `f7051` clears dirty before serialization, emits the complete
  record, Base64-encodes with padding through `f992`, and calls storage write
  `f706`.
- Retained `wasm-decompile` text: startup lines 134482-134870, save
  703590-703783, Base64 decode 191394-191565, Base64 encode 182042-182105.
  Its SHA-256 is
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`;
  retained WAT SHA-256 is
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
- Focus/flow outputs were written separately under
  `build/client/settings-record-analysis-20261229/out`, without overwriting the
  supplied index. The focus module is disassembly-only and is never executed.

`index.py` enumerates 21 direct startup calls in
`f1073,f1085,f1582,f1925,f1969,f2409,f2416,f2421,f2747,f2756,f3537,f3969`.
Their lexical instruction slices test the same initialization guard before
calling `f588`. For example, `f1925` at `0x1a1043-0x1a105e` and `f1085` at
`0xc3090-0xc30ab` call only when guard bit 0 is clear, then set it.
The Settings construction/reaction callers use the same guard.

Thus normal startup is one initialization, not a storage reload every time the
Settings page opens. Construct the record owner before preferences, call
`load_local_record()` once, and keep both alive. Repeated loads after a storage
change are not an established original lifecycle. `reset_defaults()` starts a
fresh owner lifetime; it is not a recovered live-reload command. No new repeated
load behavior was added to `SettingsPreferencesOwner`.

## Record Semantics

The Base64 decoder accepts letters, digits, `+`, `/`, and URL-safe `-`, `_`.
It stops at the first other character, including whitespace, `=`, and NUL.
Two or three trailing sextets yield one or two bytes; a single sextet yields
none. Saving uses the standard alphabet with padding.

The decoded record is:

1. Unsigned varint quality, retaining the low byte and consuming up to five
   bytes even when high bits are discarded.
2. Little-endian float32 scale. On load, zero/subnormal and exponent-255 values
   normalize to positive zero; finite normal values retain their bits.
3. Unsigned varint declared favorites count.
4. That many zero-terminated byte strings, deduplicated as a set.

Missing, empty, or unavailable storage retains quality 2, scale 1, and the
default favorite `""`. Direct decoding of a present invalid Base64 string is
different: quality/scale become zero and favorites empty.
The default saved record is `AgAAgD8BAA==`; invalid decoded input saves as
`AAAAAAAA`.

Insufficient float bytes yield zero without advancing the reader. Truncated
cstrings retain the remaining bytes. Subsequent missing declared entries insert
the empty string, deduplicated; declared count is not the saved set size.
Extra bytes after the declared strings are ignored. Favorites remain arbitrary
byte strings, including non-UTF-8 input.

Save writes current scale bits without normalizing them. A subsequent startup
normalizes those bits again. Quality-only changes retain all loaded favorites.
Storage exceptions, positive cache ordering and dirty-before-save behavior stay
owned by `SettingsPreferenceStore`/`SettingsPreferencesOwner`.

## Container Reuse

Favorites iteration affects saved bytes. The original uses deterministic
Swiss-table-style iteration, wasm32 string hashing and an eight-byte group.
`parallel-hashmap` v2.0.0, commit
`2ec799017610ef831f4dc29c21fb3cce7e4a19b9`, matched this behavior under the
installed Emscripten 6.0.10-git SDK.

Six unchanged headers and the Apache-2.0 license are retained in
`client/third_party/parallel_hashmap/`; this dependency is private to the record
implementation. No original slots, control bytes, probe engine, or manual
standard-container implementation exists in the candidate. The owner avoids
copying the set across load/save, preserving its actual insertion history.

The initial library probe matched all 16 bounded favorites-order cases.
The complete SDK differential subsequently covers reserve/growth thresholds,
forward/reverse insertion, duplicate/empty values, short/long strings,
non-UTF-8 bytes, and declared counts larger than available strings.
This is behavioral reuse evidence, not a claim that the original used this
exact upstream version. Native 64-bit hashes may differ, so native tests compare
value/set semantics rather than saved iteration order.

## Validation

The independent observer adds only startup/save exports. All original function
bodies, data, and every non-export section retain their original hashes.
Each differential case compares initial state, saved state and Base64 output;
it then starts another original instance using the candidate output and checks
the values accepted by the original.

- Initial SDK report: 415 scenarios, zero differences,
  `reports/client/settings-local-record-candidate-sdk-2026-12-29/report.json`,
  SHA-256
  `15bc11b05684f778a52c79260e1ed91d8dce0d074645fbc25f4c76c74b7d10ed`.
- Expanded SDK report: 1204 scenarios, zero differences,
  `reports/client/settings-local-record-candidate-sdk-expanded-2026-12-29/report.json`,
  SHA-256
  `82233b65d4457b78f5175eb0cc6d75fd0baaaac61ba93851f0495d9d1511f815`.
- Final current-source SDK report: 1204 scenarios, zero differences,
  `reports/client/settings-local-record-candidate-sdk-final-2026-12-29/report.json`,
  SHA-256
  `677e4a0f55a5631d06f7acfa1697930bd4210dfe83c3a6746f09d9a314d0da11`.
- Final native value/set report: 1204 scenarios, zero differences,
  `reports/client/settings-local-record-candidate-native-final-2026-12-29/report.json`,
  SHA-256
  `408a6b0bd9d28eb8545d982bad9fadbae0a05907e0d7c74fe525cc84d0bbe33d`.
- Native ASAN/UBSAN core execution passes, including real preferences-owner
  coalesced quality saves with complete favorites, fresh absent/empty/unavailable
  storage, and an injected host-write exception after cache/dirty updates.
- SDK no-exception core execution passes. The exception-only branch remains a
  native declared fixture, not a browser exception execution claim.
- Focused record/preferences/storage/dropdown Node regression: 4/4 pass.

Coverage includes all 256 quality bytes; all float32 exponent/sign classes;
all inserted byte-valued JavaScript characters in Base64; varint overlong,
truncated and wrapped-count cases; declared favorites up to 65536; unique
favorites up to 4096; and individual strings up to 4096 bytes.

## Reproduction

From the repository root:

```sh
node --test tests/client/settings-local-record-probe.test.mjs tests/client/settings-preferences-probe.test.mjs tests/client/settings-storage-probe.test.mjs tests/client/settings-dropdown-probe.test.mjs

node tools/client/recovery/settings-local-record-probe.mjs --sdk /opt/homebrew/Cellar/emscripten/6.0.10_1/bin/em++ --output reports/client/settings-local-record-rerun/report.json

c++ -std=c++20 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Wall -Wextra -Werror -fno-fast-math -ffp-contract=off -Iclient tests/client/settings-local-record-core.test.cpp client/ui/settings_local_record.cpp client/ui/settings_preferences.cpp client/net/packet_reader.cpp client/net/packet_writer.cpp -o /private/tmp/settings-local-record-core
/private/tmp/settings-local-record-core
```

Report output uses exclusive creation; choose a new path for each rerun.
The SDK defaults to the existing project-local Emscripten cache with frozen
cache enabled. Browser builds need `ui/settings_local_record.cpp` in their
explicit source list and the already-used packet reader/writer; no analysis
artifacts or original module are runtime dependencies.

Static startup/save slices can be reproduced with:

```sh
python3 agent/client-analysis/index.py reference/52618cae/client.wasm fn 588 0 300
python3 agent/client-analysis/index.py reference/52618cae/client.wasm fn 7051 0 560
```

## Remaining Boundaries

Allocation exhaustion, oversized strings, counts larger than the tested
boundaries, and platform-specific failure signals are not equivalent-behavior
claims. The codec preserves the original count-driven work instead of silently
clamping corrupt data. The SDK uses verified library allocation behavior, but
the original allocator/toolchain version is not known.

Favorites mutation and normalized gameplay lookup are outside this codec
recovery. Repeated live storage reloads are not established. Browser storage
adaptation, rendered Settings integration and live service authorization need
their separate browser acceptance. No Ready action, gameplay entry, credentials
or cryptographic protections were exercised.
