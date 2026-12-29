# Sparse Settings And Profile Ownership

Accepted scope: server command 43 applies sparse current-setting values and
acknowledges their modifications; profile tag 15 remains a separate owned
snapshot. This extends `settings-snapshot-evidence.md`, not homepage or
authenticated-browser acceptance.

## Source Identity

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- C-style artifact: `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
- Installed `wasm-decompile --version`: `1.0.41`.

The function numbers and addresses below are offline analysis locators only.
The implementation uses named C++ values and bounded packet readers, not the
original object layout.

## Command 43

`f2418` / `f_aoc`, decompile lines 414489-416558, dispatches command 43 to
`B_cb`. It first consumes its length-prefixed payload. On a fresh-effects call,
it requires the current RemoteSettings owner to be initialized. If it is not,
it logs this diagnostic and ignores the payload:

```text
[PlayerInput] Received delta for RemoteSettings but don't have full settings yet!
```

The typed API rejects an uninitialized payload without reading it and returns
`applied == false`; its caller owns diagnostic routing and envelope consumption.
It does not initialize settings, account data, or profile readiness.

The payload uses accumulated unsigned 32-bit sparse deltas. Each encoded
varuint is XOR 1; decoded zero terminates the list. The accumulated field number
uses ordinary unsigned wrap. Field numbers 1-25 are the same named settings
fields as in the complete ordered snapshot.

- Boolean fields read a length-prefixed value, use the low bit of its first
  available byte, and become false when the bounded value is empty.
- Tracked achievement reads the same length-prefixed optional value as the
  complete snapshot.
- Loadouts use a length-prefixed nested sparse list with one-based loadout
  indices. A selected loadout reads twenty petal descriptors and then f32 zoom.
  Only selected loadouts are replaced; this is not the complete ordered field-2
  format. Descriptor and float normalization reuse `PacketReader`.
- Every recognized field clears its own modification flag, even if its
  decoded value is unchanged or truncated. Selected loadouts also clear their
  individual modification flags; receiving field 2 clears the loadout-group
  flag even when its nested payload is empty.
- Unknown outer field numbers and unknown nested loadout indices consume no
  generic length/value payload. The next available bytes are interpreted as
  another sparse delta. They must not be handled with a fabricated
  skip-length-value rule.

The unknown behavior follows the default `B_kx` branch and its loop tail at
416548-416550; the loadout-index bounds and nested loop are at 414866-414922.
The native parser continues after truncated values while bytes remain. Partial
application is retained rather than rolled back.

`SettingsProfileField` names the 25 wire fields.
`SettingsProfileUpdateResult.fields` identifies recognized field acknowledgments;
`loadouts` identifies selected one-based wire entries in zero-based C++ form.
UI consumers can therefore synchronize and clear only received modifications,
without anonymous object slots or reconstructing a native object.

## Profile Tag 15 Is Not Current Settings

The original stores two distinct settings values:

- Profile-owned snapshot begins at analysis locator `5661344`.
- Current RemoteSettings begins at `6244116`; its initialized flag is
  `6245084`.

`f2545`, the full profile decoder, decodes tag 15 through `f1281` and copies
967 bytes into the profile-owned snapshot, decompile 453351-453352.
The profile delta path in command 65 does the same at 419493-419496. Neither
operation installs current RemoteSettings or acknowledges its dirty flags.
After profile delta processing, the dispatcher calls `f2356` at 419547; this
is an account-persistence path, not a current-settings installation.

Bounded whole-artifact literal indexing found profile-snapshot constants only
in the full profile decoder's initialization/writes and the profile-delta copy.
The complete C-style artifact contains one direct assignment to the current
initialized flag, at command 90's first installation, line 424285.
This static observation does not establish arbitrary indirect-write
unreachability, but the original execution below corroborates the specific
profile-decoder boundary.

Therefore profile tag 15 may be retained as profile data, but must not be used
to initialize or overwrite the interactive settings owner. Command 90 is the
proven complete current-settings installation/reconciliation path:

- Not initialized: install the full decoded value and clear its decoded
  modification state.
- Initialized and equal: retain current bits and modifications; no reply.
- Initialized and different: retain current values and modifications and queue
  a full current command-90 reply.

The last two paths are established by the earlier complete-snapshot
differential tests. Command 43, in contrast, replaces received fields and clears
their modifications.

## Typed UI And Transport Handoff

`ui::receive_settings_snapshot` overlays the fifteen named UI toggles on the
owned complete snapshot before reconciliation. First installation retains
page, tab, alpha, sequence, and account readiness; a conflict retains the UI's
local values and modifications. The complete command-90 response uses its own
bounded writer, not the 64-byte checkbox-command queue.

`ui::receive_settings_update` applies only acknowledged toggle values and
clears only those toggles' modification flags. It leaves the frame's whole
dirty latch unchanged. The original frame writer `f2421` gates on that latch
at decompile line 426886, appends a sparse terminator unconditionally, and
clears the latch at 428648 before constructing command 43. Thus acknowledged
field flags must not be re-aggregated into the whole dirty latch: a pending
frame with no remaining field modifications still emits an empty delta.
This last writer boundary is statically recovered, not a complete-frame
runtime observation.

`SettingsCommand::envelope()` exposes a borrowed opcode/length/payload view
without its legacy queue sequence. The serialization boundary is recorded
while writing, with no packet re-parsing. `handoff_settings_commands` passes
these envelopes to a typed sink in FIFO order and removes a queue entry only
after the sink accepts and copies it. The reliable transport owns its own
request sequence. The old `bytes`, `length`, and `sequence` API remains
unchanged for existing consumers.

```sh
node --test tests/client/settings-sync.test.mjs
```

The native integration test covers all 32,767 nonempty subsets of the fifteen
checkboxes, reverse input order versus the original writer's ascending field
order, eleven one-to-five-byte sequence boundaries, rejected-head retry/FIFO,
hidden snapshot preservation, signed-zero conflict handling, partial
acknowledgments, the independent dirty latch, and the 1,338-byte maximum
command-90 envelope. These are typed-owner and handoff tests, not additional
original-Wasm differential cases or browser acceptance.

## Differential Verification

```sh
node --test tests/client/settings-update-probe.test.mjs
node --test tests/client/settings-snapshot-probe.test.mjs
node --test tests/client/settings-profile-probe.test.mjs
```

The focused sparse test passed on December 28, 2026. It compiles the typed
settings module and existing packet primitives with C++20,
`-Wall -Wextra -Werror`.

The original-Wasm observer appends exports for `f1281`, `f2418`, and `f2545`.
All code and data sections are unchanged. It supports only the observed
`a.Ka` memcpy boundary and `a.La` writev boundary; all other imports throw.
The latter import is identified by original JavaScript line 251, captures the
native rejection diagnostic, and acknowledges its exact byte count without
printing or accessing a host file.

- 2,227 command-43 cases compare every current value, all 25 field
  acknowledgments, and all twenty loadout acknowledgments with the original.
- Coverage includes every boolean, noncanonical low bits, empty and oversized
  values, every loadout position and record prefix, invalid descriptors,
  float edge patterns, tracked achievement, full payload prefixes,
  aligned/packed inputs, duplicate replacements, unknown fields/indices,
  unsigned accumulator wrap, partial varuint tags, and the initialization gate.
- Native outer dispatch cursor consumes exactly its framed command, and its
  bit cursor returns to zero. The local nested reader cursor is not exported
  by the native dispatcher and is not claimed as a differential observation.
- Six profile tag-15 cases cross initialized/uninitialized current state with
  empty, all-false, and complete incoming snapshots. The profile-owned decoded
  projection matches `f1281`, while all 969 bytes of current values, dirty flags
  and initialized state remain unchanged.
- Observed imports: 491 memcpy calls and six writev calls. These produce two
  rejection lines; no undeclared import ran.

Instrumented Wasm SHA-256:
`fa7d65d44571d5234917ca514cece2617c9f0fdba5766d0fd13654fe562556b9`.
Driver SHA-256:
`155eff2c6abdad7a1ce73834acdb28fe7b68414d2e8252023a56ef64bb6dd1a3`.
Canonical cases SHA-256:
`ccfe54ed52fbb2b13a5d8027e24a061e2c7f0b22aea2c1399f783bb008939c23`.
Sparse observation-array SHA-256:
`b3ee607ff9d26da3f97890fd1de385614729aae7f5c2b9253dc6f4ee8de9c7ec`.
Profile ownership observation-array SHA-256:
`39a01eecaaaffea5f9c7d2e2e342381b0bdc6b0c351efe02c52ce1981ba5a68d`.

Remaining boundaries: the profile-delta dispatcher's persistence callback,
replay-effects behavior, natural account initialization, UI synchronization,
browser storage and live server compatibility need separate acceptance.
