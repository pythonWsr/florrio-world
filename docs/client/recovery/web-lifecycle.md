# Web Component Lifecycle

This document records a bounded original-only investigation. It does not accept
the independent candidate or establish natural browser behavior.

## Reproduce

```sh
node --test tests/client/web-lifecycle-boundaries.test.mjs
node tools/client/recovery/web-lifecycle-boundaries-probe.mjs --out <new-directory>
```

The driver uses `loadOriginal()` with exports-only instrumentation. The original
packet decoder, component functions and entity draw bodies are unchanged.
It records the original Wasm and JavaScript identities, every unchanged section,
selected original function bodies, driver dependencies, environment, exact
packets, imports, commands and 32-byte component prefixes. It repeats seven
scenarios, 617 declared actions per run, in three separate sets of fresh Wasm
instances.

The fixture deliberately sets the clock to 1000 ms, viewport to
`[-10000,-10000,20000,20000]`, radius to 25.5, position to
`[-456.75,123.25]`, root context and parent alpha, style visibility, and animation
seeds. These are subsystem preconditions, not observed browser inputs.

## Measured Behavior

- Three simultaneously attached Web components keep separate progress and phase.
  Direct drawing changes only the selected component's animation in this corpus.
- The live array is dense. Removing its middle entry swaps the final component
  into the removed index and changes that component's 16-bit index at `+4`.
  Reattaching the same low slot at a new generation appends a component with
  fresh progress and phase zero. Its allocation address is reused in this
  bounded run; allocation reuse is not a general identity guarantee.
- Every sparse Web update value from 0 through 255 is stored verbatim at `+12`.
  Across all 256 updates, the observed prefix changes only at that byte;
  progress, phase, attachment tick, live membership and entity slot metadata
  remain unchanged.
- Absent packets preserve live Web state. Invalid low handles, absent chunks,
  unattached slots, wrong generations, previous generations and repeated
  deletion do not change the recorded state in the declared scenarios.
- Current-handle deletion detaches the component, clears style and transform,
  and stores the old handle's low 15 bits in its entity slot. Slot/chunk
  boundaries 511 and 512, highest-generation slot 1, and `0xffffffff` are
  included.
- Direct drawing resolves a low-slot entity pointer. An old-handle draw can
  render the current entity reusing that slot, while a delete with that old
  full handle is ignored. These are different entry-point contracts.
- Drawing a deleted entity emits the exact 15-byte wrapper
  `03000000000e000000000400000000`, opcodes `[3,14,4]`. It does not emit an
  empty command stream.
- None of the observed detach, reuse, sparse update or draw operations emits a
  cache release command. Global Web caches survive those operations within
  each instance.

Two explicitly unsupported negative scenarios send the fresh full-record fixture
to an already-live full handle. Both arriving flags trap in original f1568 at
Wasm offset `0x1451bf` with `memory access out of bounds`, identically in all
three repetitions. The failing packet first changes the existing Web value from
255 to 2, preserves the observed animation, emits no commands and invokes no
imports. The driver retains that partial state and stops the scenario. This
does not establish supported full-record update or ensure semantics.

## Static Cross-Checks

Source artifact: `reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
The WABT-decoded WAT used for the line ranges below has SHA-256
`0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.

| Original Site | Static Contract |
| --- | --- |
| f1542, WAT 523789..524313 | Full-handle Web lookup; fresh allocation and initialization; owner live count `+756`, live pointer array `+764`; component allocation stride 460 bytes. |
| f1568, WAT 578790..578834 | Calls f1542 and stores a decoded unsigned byte at component `+12`. |
| f2420, WAT 1151436..1151804 | Clears attachment, removes by swap, returns the component to the free list and erases its map entry. |
| f1568, WAT 543263..543295 | Delete requires handle at least 32768, allocated entity chunk, and `(storedHandle ^ incomingHandle) <= 32767`. |
| f1568, WAT 543856..543860 | Deleted entity stores the old handle masked by 32767. |

The 32-byte prefix is only an observation slice of the native 460-byte
allocation. Detached memory is not treated as a live component. The driver
enumerates the actual original live pool before reading component state.

## Evidence And Limits

The exploratory report is preserved at
`reports/local/client/web-lifecycle-boundaries-exploratory-20261227`.
Its unsupported full-record action was still inside the value-update scenario;
the final driver isolates it and lets every supported scenario finish.

The final report is recorded separately at
`reports/local/client/web-lifecycle-boundaries-original-final-20261227`.
Reports are `observed-not-accepted`, `comparisonEligible: false` and
`semanticAcceptance: false`. Tests independently rederive original identity,
verify command bytes and prefix fields, assert bounded lifecycle invariants,
and reject single-field mutations even after run hashes are recomputed.

Native global-cache destruction exists statically, but its invocation during
real lifecycle teardown is unobserved. Renderer replacement, resource loss,
natural browser entry, full allocation contents, allocation performance and
pixel equivalence remain open. These are ordinary Wasm/runtime observations,
not REA Evidence.
