# parallel-hashmap

Six headers are copied unchanged from `greg7mdp/parallel-hashmap`, tag `v2.0.0`,
commit `2ec799017610ef831f4dc29c21fb3cce7e4a19b9`. The Apache-2.0 license and
the headers' original notices are retained.

Only `ui/settings_local_record.cpp` consumes this dependency. The wasm32
Emscripten build's string hash, portable group, reserve/deduplication and
iteration behavior were compared with unchanged original local-record
startup/save bodies. Native 64-bit builds do not promise the same iteration
order; see `docs/client/recovery/settings-local-record-evidence.md`.
