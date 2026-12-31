# Gameplay Input Publication

## Scope And Identity

This recovers the non-cryptographic application-command writer, rotation
quantization and publication decision in original build `52618cae`.
It is independent of the current server implementation.

- Wasm SHA-256: `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`
- JS SHA-256: `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`
- Original function: `f2416`, `f_ync(a:int,b:float,c:int)` in wasm-decompile.
- Original body `[2506474,2514039)`, first instruction `2506483`.
- WABT pseudocode was followed first; the indexed original WAT/instruction
  ranges below confirm exact fields, comparisons, widths and order.

REA is unavailable in this session. These are local WABT, binary identity and
isolated WebAssembly execution observations, not REA Evidence records.

## Observed Semantics

The public application record is:

```text
u8 73
varuint32 buttons
f32-le angle
f32-le distance
u8 rotation_control
f32-le zoom
```

An ordinary record is 15 bytes including the opcode; the maximum is 19 bytes.
The writer stores the sampled float representations directly. It does not
normalize angles or distances.

Rotation is `trunc_u32(clamp(setting,0,1)*255.0f)`, with the original Wasm
NaN/conversion guard yielding zero. Negative values and negative infinity
yield zero; positive infinity yields 255.

The publication predicate uses numerical float comparisons, not representation
comparisons. Positive and negative zero are equal; a NaN is unequal to itself.

1. Forced publication or the pending latch publishes immediately.
2. Otherwise, an unchanged sample does not publish, even after 30 ms.
3. A changed sample publishes if no previous command was sent, or the elapsed
   time is strictly greater than 30 ms.
4. A completed publication saves the sample and time, sets `sent_once` and
   clears the pending latch.

The original clears the pending latch before allocating the writer, appends a
reliable ordered queue record, then saves state using another clock read. The
typed API separates `due()` and `record()` so callers can preserve state when
their bounded queue rejects a command. Such capacity rejection is a candidate
contract, not a claim of equivalence to original allocation failure.

The queue tail increments the reliable sequence once and uses the old sequence
for the appended record. This queue tail was statically inspected, not executed
by the slice differential.

## Exact Anchors

| Observation | Original Range |
| --- | --- |
| Rotation quantization | `[0x263fdb,0x264025)` |
| Publication predicate | `[0x265786,0x2657f3)` |
| Writer, including pending clear and allocation | `[0x2657f3,0x265b09)` |
| Opcode 73 immediate | `0x265839` |
| Reliable queue append begins | `0x265b09` |

The repository's server comments naming `f2355`/`f1976` as gameplay-input
writers do not identify this function in this exact original build. Here those
functions are container/layout work. They were not used as restoration
specification.

Ready remains separate: original `f1501` queues `[93,desired_checked]` and
sets its optimistic deadline; it does not enter the scene or send input.
The existing entry-boundary record describes that flow.

The ordinary world-frame path is `f5441: consume snapshots -> flush -> f2421
-> flush`; `f2421` invokes `f2416` at its start. The original blur callback
`f3975` invokes `f2416(...,0.0f,1)` only when the game-connection owner is
active. A future live adapter must retain those gates and ordering.

## Production API

- `input::GameplayInputSample` owns normalized, named application fields.
- `input::gameplay_rotation_control(setting)` quantizes the rotation setting.
- `input::GameplayInputPublication::due(sample,now,force)` decides whether a
  sample should be queued.
- `net::write_gameplay_input_command(writer,sample)` appends one whole
  bounded public application record. A too-small destination receives no
  partial record.
- After the existing reliable sink accepts the record, call
  `publication.record(sample,clock_now())`; keep the sample and latch on
  rejection. Sequence and transport ownership stay in the existing sink.

No production address, offset, original ABI, custom allocator, protection
implementation or host-memory bridge was introduced.

## Verification

`tools/client/recovery/gameplay-input-probe.mjs` appends three observers using
the original local declarations and unchanged instruction slices. It verifies
all 7572 original defined bodies and every unedited section by digest. Original
data and tables remain unchanged. Synthetic owner layouts occur only in this
offline evidence harness.

Each report contains 1603 cases: 94 writer records covering all varuint32
length boundaries and signed zero/infinities, 785 rotation values around
quantization thresholds and special floats, and 724 publication decisions
covering all latches, changed fields, exact 30 ms, adjacent timestamps and NaNs.
No host import was called.

- `reports/client/gameplay-input-differential-native-v2-20261230.json`: zero differences.
- `reports/client/gameplay-input-differential-sanitized-v2-20261230.json`: zero differences, ASan/UBSan.
- `reports/client/gameplay-input-differential-sdk-v2-20261230.json`: zero differences, pinned Emscripten `6.0.10-git`.
- `tests/client/gameplay-input-core.test.cpp`: native, ASan/UBSan and Emscripten-node assertions passed for publication commits, signed-zero equality, strict time threshold, bounded writes, sentinel preservation and writer capacities.

```sh
node --test tests/client/gameplay-input-probe.test.mjs
node tools/client/recovery/gameplay-input-probe.mjs /tmp/gameplay-native.json
node tools/client/recovery/gameplay-input-probe.mjs /tmp/gameplay-sanitized.json --sanitize
node tools/client/recovery/gameplay-input-probe.mjs /tmp/gameplay-sdk.json --sdk /opt/homebrew/bin/em++
```

## Remaining Boundaries

The normalized sample is an input boundary, not a restored complete controller.
Keyboard/mouse/touch arbitration, auto-toggle history, player/camera-derived
angle and distance, local movement prediction and map collision remain
unimplemented here. Their original sampling code was examined only to identify
the independent writer and policy boundary; none was replaced by a server
assumption.

The module is intentionally not connected to Ready, browser blur, the frame
owner or the build list in this change. Live wiring requires the complete
sampling gate and stable player/view facts first. No original authorization,
credential, integrity or cryptographic routine was inspected or executed by
this work. There is no browser, network-acceptance, full-homepage or gameplay
completion claim.
