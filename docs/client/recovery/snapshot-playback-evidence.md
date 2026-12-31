# Snapshot Playback Schedule

`browser::advance_snapshot_playback` restores the pure scheduling decision
at the beginning of original `f1568`. It does not parse packets, operate a
socket or implement the transport codec.

## Source And Scope

- Authority: `reference/52618cae/client.wasm`.
- Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JS SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Decompile `f1568`: 254632-254665, 273723-273763.
- WAT: 541761 onward.
- Unchanged copied scheduling prefix: `0x136aa5..0x136b57`.

These are local static/execution observations, not new REA Evidence records.
Numeric original locators occur only in the evidence harness.

The line references below use the existing WABT 1.0.41 artifacts:

- Decompile SHA-256:
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- WAT SHA-256:
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.

## Recovered Decision

The native world owns an active flag and applied timestamp independently of
the queue. The caller captures `frame_now` once before consumption; each
decision receives the number of snapshots still queued, including the next.

1. An empty queue does nothing.
2. With one/two queued snapshots and active playback, wait when
   `frame_now - applied_ms < 0x1.8f9999999999ap+5` (49.95ms).
3. Active playback normally increments `applied_ms` by exactly 50ms.
4. If `queued * 50 + applied_ms < frame_now`, catch up directly to frame time.
5. If the increment would exceed frame time, clamp to frame time.
6. First playback marks active and uses frame time.

The original comparisons and arithmetic order are retained, including
unsigned queued-count conversion, negative/nonfinite input behavior and
signed-zero bits. The helper returns an optional timestamp: an empty result
means do not remove the next snapshot.

After a successful decision the original mutates playback time **before**
reading tick, acknowledgment or entity data. Therefore old/equal ticks and
malformed payloads do not roll that decision back. The original decoder freezes
its clock to the selected time throughout one snapshot, pops that snapshot,
restores the prior clock, and repeats using the remaining queue count and the
same captured frame time.

## Original Call Sites

Snapshot playback is not restricted to the animation frame. Original `f5145`
(`f_xog`, decompile 645937 onward) calls `f1568` twice on its snapshot-arrival
path:

| Boundary | Decompile | WAT Line | Original Byte PC |
| --- | --- | --- | --- |
| Consume existing queue before dispatching the new nonempty message | 645944-645951 | 1966314 | `0x4509d6` |
| Commit the appended snapshot count | 646231-646234 | 1967168 | `0x451094` |
| Immediately attempt consumption after that append | 646235 | 1967170 | `0x45109a` |

The first call precedes the message-type and epoch branches. Consequently,
pending old-epoch snapshots can be consumed before a newer epoch clears the
remaining queue and replaces the registry. The second call is an immediate
scheduling attempt, not an unconditional decode: the same 49.95ms/backlog
predicate can still retain the new snapshot. The ordinary `f5441` frame also
calls `f1568` before its first transport flush (WAT 2065675).

These caller facts are static decompile/WAT observations. The scheduling
differential below executes only the copied `f1568` prefix; it does not execute
whole `f5145`, either network callback, the epoch branch, or the complete frame.
A candidate queue owner must preserve both ingress consumption points as well
as frame consumption before claiming complete original timing equivalence.

## Snapshot Header Mutation

After a scheduling decision, `f1568` reads the queued snapshot header and
updates transport-facing state before deciding whether its entity data is new.

| Boundary | Decompile | WAT Line | Original Byte PC |
| --- | --- | --- | --- |
| Assign current tick from this consumed snapshot | 254726 | 542074 | `0x136d11` |
| Assign unsigned maximum of previous maximum and received tick | 254727 | 542082 | `0x136d21` |
| Assign request acknowledgment directly from the second header value | 254778 | 542266 | `0x136e6f` |
| Compare pending request ID greater than acknowledgment during upper-bound search | 254787 | 542298 | `0x136eb1` |
| Commit remaining request count after erasing the acknowledged prefix | 254852 | 542501 | `0x137036` |
| Gate entity mutation on received tick greater than the previous maximum | 254999 | 542952 | `0x13736f` |

The acknowledgment assignment is not a monotonic maximum. An older/equal tick
still changes current tick and acknowledgment and removes queued requests whose
IDs are less than or equal to that acknowledgment. A later lower acknowledgment
does not recreate requests already erased. These mutations occur at queued
snapshot consumption, not network arrival; delaying entity playback must also
delay this acknowledgment mutation.

The original header reader has permissive truncated-input fallback. Rejecting
malformed input before mutation is a separate conservative candidate policy,
not established original equivalence. The scheduling decision itself has
already happened before the original reads those bytes.

## Physical Receipt Timing

The opcode-2 world receipt is constructed in `f1583` (`f_xhb`), not in the
snapshot decoder or outgoing request flusher. At its receipt-enabled boundary,
an opcode-1 frame produces opcode 2 followed by the received epoch and first
payload varuint (the received tick). The sender does not substitute the maximum
or applied tick. Its send callback precedes the registered frame consumer.

| Boundary | WAT Line | Original Byte PC |
| --- | --- | --- |
| Pass opcode 2 to packet-builder callback | 611015 | `0x15858f` |
| Invoke that packet-builder callback | 611019 | `0x158599` |
| Invoke world-receipt send callback | 611231 | `0x15873a` |
| Pass opcode 4 to reliable-receipt packet builder | 611582 | `0x1589af` |
| Invoke that packet-builder callback | 611586 | `0x1589b9` |
| Invoke reliable-receipt send callback | 611798 | `0x158b5a` |
| Invoke the shared registered frame consumer | 611827 | `0x158b99` |

The opcode-5 reliable branch similarly echoes its received epoch and next
varuint in opcode 4, but only when that second value is nonzero. Its meaning
beyond this receipt boundary is not inferred here.

Receipt construction is gated by a context boolean, tested at WAT
610664-610668. The `f4030` wrapper sets it true before calling `f1583`
(decompile 630657-630667; flag store `0x4367a9`, call `0x4367c3`).
The `f2277` route sets it false (decompile 389489-389493). Therefore this is
not a claim that every raw incoming frame produces a receipt.

For a receipt-enabled frame delivered to `f5145`, the observed order is:
physical receipt send, registered consumer entry, consumption of the existing
snapshot queue, logical message/epoch dispatch, snapshot append, then another
scheduling attempt. Consequently, a received snapshot can be receipted before
logical stale-epoch rejection, or while its body remains queued for playback.
The candidate's first consumption hook belongs after successful physical
decoding and receipt handling, not before entering physical receive.

This audit traces ordinary parsing, callbacks and queue mutation only. It does
not validate codec/protection internals, complete upstream callback installation,
live WebSocket timing, or malformed-frame behavior.

## Lifetime

The native session constructor initializes playback inactive (decompile
665619). Emptying the queue does not reset it. The higher-epoch branch of
`f5145`, decompile 646141-646155, clears pending queue entries and replaces the
world registry but does not reset playback active/time, main transition
progress or root scene latches. A newly constructed logical session resets
playback; registry-only epoch replacement must retain it.

This is a bounded statement about that observed branch, not complete session
destruction/reconnection acceptance.

## Differential

`tools/client/recovery/snapshot-playback-probe.mjs` appends a wrapper around
the unchanged scheduling prefix. The wrapper supplies original local
`frame_now` from a declared fixture value and records a successful decision
outside the copied range. Its original block/loop/branch nesting is preserved.
All 7,572 original function bodies and all unmodified sections are hash-checked.
No original host import is called.

Each toolchain passes **3,850 observations, zero mismatches**:

- `reports/client/snapshot-playback-native-v2-20261230.json`.
- `reports/client/snapshot-playback-sanitized-v2-20261230.json`.
- `reports/client/snapshot-playback-sdk-v2-20261230.json`.

The cases include unsigned count boundaries, exact threshold neighbors,
catch-up and future-time clamps, empty/inactive queues, nonfinite timestamps,
randomized finite states and sequential backlog consumption. NaN payloads only
are normalized; all other state/result bits compare exactly.

Reproduce:

```sh
node --test tests/client/snapshot-playback-probe.test.mjs
node tools/client/recovery/snapshot-playback-probe.mjs /tmp/playback-native.json
node tools/client/recovery/snapshot-playback-probe.mjs /tmp/playback-sanitized.json --sanitize
node tools/client/recovery/snapshot-playback-probe.mjs /tmp/playback-sdk.json --sdk /opt/homebrew/bin/em++
```

Browser queue ownership, live network timing and malformed-packet policy are
tested separately. No server authorization, Ready action or gameplay visual
acceptance is established by this pure scheduling differential.
