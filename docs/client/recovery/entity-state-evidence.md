# Typed Entity Packet Recovery

This recovery uses the retained static extraction under
`reference/52618cae/evidence/entity/`. No frozen module is executed or compared
by the active candidate tests.

## Recovered Fields

The shared sparse consumer is `WorldState::apply_sparse`. It reads one
accumulated delta stream and delegates payloads to named component decoders:

| Fields | Semantic State | Static Evidence |
| --- | --- | --- |
| 1, 2, 3 | Health, shield, health flags | `projection-fields.json`; `f1568.wat:27991-28131` |
| 6, 7, 8 | Player gaze, byte, flags | `player-recharge-audit.json`; `f1568.wat:28744-29231` |
| 11 | Mana | `mana-audit.json`; `projection-fields.json` |
| 21, 23, 24 | Slot counter, health, index | `player-recharge-audit.json`; `f1568.wat:30683-31076`, `31405-31498` |
| 29, 30, 32 | Position X/Y, angle | `axis-audit.json`; `f1568.wat:32292-32455`, `32725-32805` |
| 60 | Web flags | `web-animation-audit.json`; `f1568.wat:37030-37076` |

The store owns component values and checks the complete generation-bearing
entity handle before consuming input. A reused slot starts with fresh
components and removes its prior references and Web pool membership. The
mixed consumer attaches only components named by recognized fields.

Transform coordinates use the existing finite-float primitive. Angle is a
little-endian `uint16_t` scaled by `2*pi/65535`. Changed values queue the
existing typed interpolation state and invalidate its resolved pose; repeated
values do neither. Web updates retain animation state and share the existing
update epoch and dense pool. No additional renderer is introduced.

## Sparse Tag Semantics

`PacketReader::read_sparse_delta` centralizes the protocol tag rule:

- The encoded tag is XORed with one.
- A zero delta terminates the stream.
- A missing first byte acts as encoded one, without inventing another field.
- A present but truncated varuint retains its partial value.
- Fifth-byte overflow retains the Wasm-width truncated value.
- Cumulative field arithmetic wraps in `uint32_t`.

The evidence is `f1568.wat:27488-27521`, `27845-27864` and `27983-27989`.
Reader failure is a candidate diagnostic, not an instruction to roll back
prior updates or suppress subsequent wire operations. In particular, a short
fixed-width read leaves the payload cursor unchanged, and later tag reads may
still consume those bytes. The X/Y handlers establish this behavior at
`f1568.wat:32318-32372` and `32400-32454`.

The recovery-side unknown-field boundary stops before the unrecognized
payload and reports its field number and cursor. It is not a claim that the
original reader stops there: the complete native dispatcher has additional
handlers which are still being restored.

## Verification And Boundaries

`world-sparse-core.test.cpp` covers mixed components, unchanged transform
updates, implicit and explicit terminators, truncated payloads/tags, overflow,
bit alignment, unknown payload boundaries, stale handles, slot reuse and Web
epoch preservation. The semantic-runtime test exercises the public mixed
update ABI in both diagnostic and release candidates. Each component decoder
also has focused Emscripten tests.

The world envelope, component installation/removal stream, remaining sparse
fields, complete full-record decoding and natural frame entry are not
implemented by this mixed-field API. The explicit `world_entity_install`
operation remains a candidate integration boundary, not a restored full
network lifecycle.
