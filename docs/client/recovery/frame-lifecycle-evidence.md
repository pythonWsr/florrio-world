# Frame Lifecycle Recovery

This is a bounded semantic recovery of the frame timing and host scheduling
contract. It does not restore the complete application constructor, SDL setup,
input dispatcher or homepage renderer.

## Evidence

The target is archived build `52618caec8c835bda88ce34c17aa6214ef3f7f84`,
Wasm SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
The decoded WAT and export/table identities come from retained REA Evidence
`ev_65798094c525db419e5baa200b6996f2a0fa359bc6e36c6d745a3c7b1f4cab60`,
summarized in `static-evidence.json`. WAT is static evidence, not original
source or execution proof.

The independently parsed binary has these exact identities:

| Function | File Offset | Bytes | Body SHA-256 |
| --- | ---: | ---: | --- |
| `f3395`, export `ug` | 3298438 | 6711 | `5bd9bf181140892f69f6b3a0fa73e2dc78401fba0d3461ae38f629f8a6fdd173` |
| `f1925` | 1693916 | 22082 | `875f271c8bde420e6e54bc9dbe989f0764a9d9b23308ad2ea65d1dfaceb7ec0f` |

`f3395` calls the frame function `f1925` once, then passes function-table
slot 1369 and zero timing/simulated-loop arguments to imported `f329` (`a.ff`).
The element segment resolves slot 1369 to `f1925`. In the archived JS, `ff`
resolves the function pointer with `Y(a)` and invokes `Pc(a,b,c)`, the existing
Emscripten main-loop implementation. It is not a separate custom animation
scheduler. `f3395` subsequently calls the Emscripten unwind import.

At entry, `f1925` takes a `f375` clock sample and reads the previous frame-start
sample. After the initial surface work it subtracts the previous sample.
The nonnegative clamp is the WAT `f64.max` with zero, not a fixed-step or a
maximum-duration clamp. Before rendering, the elapsed value is demoted once
to `f32`; the application virtual renderer receives that rounded value
promoted to `f64`, while `f3969` receives the same `f32` value.

The relevant decoded-WAT line ranges in the retained local WAT are:

| Range | Observation |
| --- | --- |
| 1461496-1464226 | `f3395` main and initial-frame/main-loop scheduling tail |
| 742269-742286 | Frame entry sample and previous frame-start read |
| 742794-742797 | Sample subtraction |
| 743214-743217 | Nonnegative elapsed clamp |
| 744491-744632 | Native event polling and dispatch |
| 749070-749076 | Single `f32` render-time conversion |
| 749235-749262 | Application virtual render followed by `f3969` |
| 751805-751877 | Host command flush and final frame-start sample commit |

The frame performs surface/viewport work before event dispatch; application
and UI rendering precede the final host command flush. The previous clock
sample is committed only after that flush. It stores the entry sample, not
a newly sampled end time.

## Implementation

`core/frame_lifecycle.*` owns only the previous frame-start timestamp and the
launch/in-frame state. Its required callbacks expose four coarse ordering
boundaries: surface, input, render and flush. They deliberately do not replace
the unrecovered work inside those boundaries. `start` enforces the evidenced
initial-frame-before-scheduler order.

Missing-callback rejection, reentry rejection and duplicate-scheduling
rejection are explicit recovery-side guards, not inferred original-client
error behavior. A successful frame status means the supplied callbacks ran;
it cannot establish that those callbacks implement the complete original
homepage. The installer must bind the actual Emscripten main loop.

The focused tests are candidate-only. They cover the ordering/commit boundary,
negative and long durations, single-precision conversion, NaN propagation,
required callbacks and the explicit guards. No frozen module is executed and
no original-client equivalence or homepage completion is claimed.

Visibility/focus predicates and their effect on root selection are not named
or emulated here: their complete consumer meaning remains unresolved.
