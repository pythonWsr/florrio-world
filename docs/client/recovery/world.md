# World Subsystem Probes

The player-byte and Web probes execute the frozen original's actual
constructor, world decoder and entity renderer. They are internal function
experiments, not natural browser entry or complete-client acceptance.

## Provenance

`tools/client/recovery/world-probe.mjs` verifies the original Wasm and JS
SHA-256 identities before instantiation. Only six diagnostic function exports
are appended in memory. Every other section, including code and data, must
retain its exact bytes. Reports include original body offsets and hashes,
all unchanged-section hashes, instrumented hash, driver/dependency hashes,
Node/V8/OS identity and every mock-import call.

The external test host declares memory copying, entropy input, language and
specific inert resource selectors. Every other import fails immediately.
These mocks establish the stated subsystem preconditions only; they are not
proof of original browser scheduling or complete host semantics.

The generated packet bytes come from observed original routes, not production
server writers or protocol registries. `runtime-layout.mjs` is a separately
hashed diagnostic locator, not a source of expected decoded values. No
original code or memory is used as candidate implementation.

## Player Sparse Byte

Original functions `f1514`, `f1568` and `f650` construct the world, consume
the queued full/sparse records and install the player component.

The probe creates two independent entity handles, installs byte `173`, then
updates the other entity to verify absence retains the first value. It
subsequently tries every value `0..255`. In each input record, sparse field
6 has `(value + 37) & 255`, field 7 has `value`, and field 8 has
`0x123400 | value`. A following entity record receives `value ^ 255`.

There are 258 observations. The actual player byte at offset 16 must match
verbatim, both adjacent values and the following record must match, and the
entire 408-byte player component must remain unchanged outside offsets
15, 16 and 20..23. Packet bytes and changed offsets are retained.

This proves a write route and limited preservation/alignment properties.
[The subsequent static trace](player-byte-consumers.md) locates the full-state
write and seven `f2242 -> f870` consumers. Values 9 and 10 select distinct
half-circle angles; other values select a full circle in those paths.
These facts do not name the byte's business purpose or prove every consumer.
The independent reader/decoder now has 524 field comparisons and 363 reader
cases per configuration, plus 1,048 explicit decoder-to-renderer bridges.
Seven bounded native frame routes cover all byte values, adjacent records,
guard cases, deletion and reuse, yielding 1,901 frame comparisons per
configuration. The standalone rendering corpus has another 3,182 comparisons.
See [the consumer record](player-byte-consumers.md) and
[native frame contract](player-frame.md) for the exact supported boundaries.
These are not natural browser frames. Complete alias/reader closure,
self/other/followed views, later interactions and full lifecycle remain open.

## Web Arrival

The original decoder receives Web sparse field 60 with native values `0`,
`1` and `3`. The full-header arrival bit is independently checked after
decoding. Style fields 27 and 28 establish the rendering variant. The probe
explicitly seeds the internal style-visible byte and native clock override;
those preconditions have not been produced by a natural browser entry.

The original `f1558` renderer runs 120 frames for every combination of
arrival flag, Web value and schedule:

| Schedule | Elapsed Milliseconds |
| --- | --- |
| Fixed | 16 each frame |
| 30 / 60 / 120 Hz | `1000 / frequency` |
| Nonuniform | Repeated `0, 1, 7, 33, 120, 16, 1000, 16` |
| Pause/Resume | `16, 16, 0, 10000`, then 116 frames of 16 |

The 36 scenarios contain 4,320 frames. Each frame records the unrounded f32
progress bits, command length, raw command bytes and SHA-256. Original traces
are checked in three independent processes. The non-arriving visible group
snaps to 1; the arriving 16 ms group starts with
`0.2899415194988251`, `0.4958169460296631`,
`0.6420005559921265`, `0.7457994818687439`,
`0.8195027709007263`. These numbers are observations, not a lookup table in
the implementation.

`client/world/web_arrival.cpp` restores only the progression primitive. It
uses the recovered f64 exponential constant, explicit clamp/NaN argument
order, the nextafter guard and f32 rounding on each step. Diagnostic and
release builds independently advance their own progress from zero using the
elapsed-time input; all 4,320 resulting bit patterns match the original.
A shifted-clock negative control must diverge.

The recovered Web renderer now independently produces the bounded native
command stream. `tools/client/recovery/web-render-probe.mjs` receives only
the versioned external fixture in `web-render-inputs.mjs`; it does not read
original observations. `web-render-compare.mjs` compares 4,320 command frames
and feeds the original, unchanged JS command interpreter in separate runs.
Both diagnostic and release candidates match all command bytes, root/offscreen
surface dimensions, lifecycle records and RGBA hashes for 17,080 surface
observations. The comparison has no mismatches, missing frames or unexpected
frames.

The separate `web-state-*.mjs` corpus extends the experiment to 59 explicit
prior-state scenarios and 1,235 frames: progress/phase bits, hidden style,
parent alpha, radius, root translation and per-frame Web-byte changes. Each
observation and comparison must bind the actual candidate directory, its
manifest/Wasm, current source inputs and current probe dependencies. A
relabeled or obsolete report cannot supply that binding.

This remains a bounded Web variant experiment. Internal progress, style,
context and clock preconditions are not a natural world/browser entry.
[The original lifecycle probe](web-lifecycle.md) observes deletion, stale
generation, reinstall and cache reuse across eight scenarios, but no candidate
entity lifecycle is accepted by it. Other entity variants, native cache
destruction and the complete environment matrix remain obligations. Matching
these command/pixel subsystems cannot pass P3 or authorize replacement.

## Commands And Local Evidence

```sh
npm run client:probe-world -- --case player-sparse-byte --out reports/local/client/new-player-run
node tools/client/recovery/web-render-probe.mjs \
  --candidate build/client/cpp-diagnostic --out reports/local/client/new-web-candidate
node tools/client/recovery/web-render-compare.mjs \
  --original reports/local/client/new-web-original/observations.json \
  --candidate reports/local/client/new-web-candidate/observations.json \
  --candidate-artifacts build/client/cpp-diagnostic \
  --out reports/local/client/new-web-comparison --pixels
node tools/client/recovery/web-state-original.mjs \
  --out reports/local/client/new-web-state-original
node tools/client/recovery/web-state-candidate.mjs \
  --candidate build/client/cpp-diagnostic --out reports/local/client/new-web-state-candidate
node tools/client/recovery/web-state-compare.mjs \
  --original reports/local/client/new-web-state-original/observations.json \
  --candidate reports/local/client/new-web-state-candidate/observations.json \
  --candidate-artifacts build/client/cpp-diagnostic \
  --out reports/local/client/new-web-state-comparison --pixels
node --test tests/client/world-probe.test.mjs tests/client/web-arrival.test.mjs
```

Both probe commands emit `observed-not-accepted` and explicit gaps. They
reject unknown cases and existing output directories. Local observations for
this iteration are in `reports/local/client/player-sparse-byte-20261227` and
`reports/local/client/web-arrival-20261227`; rerun using new paths after a
driver, dependency, environment or original identity change.
