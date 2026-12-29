# Startup Clock

## Boundary

This evidence observes the original Emscripten global constructor, export `Of`
(function 1633), through the unchanged `reference/52618cae/client.js` glue.
`Module.noInitialRun = true` lets the glue execute its normal initialization and
constructor without executing `main`, scheduling homepage frames, accessing
account state, or running music.

This is local original-artifact runtime evidence, not an REA Evidence record.
The REA MCP tools were unavailable. The supplied `agent/client-analysis/index.py`,
`trace.py` and `flow.py` establish the static instruction and control boundaries.

`tools/client/recovery/startup-clock-probe.mjs` adds only the function export
`observe_clock_now` for the existing function 375. It changes no import, original
function body or data byte. Its analysis-only host reads clock/random fields but
never writes them. The original JS file is served byte-for-byte.

Identities:

- Original Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Original JS SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Export-only Wasm SHA-256:
  `4396ec16cfe57e85872febdeacc05b04c33395e0997b204b72651f76d8481509`.
- Ordered 7,572 original-body hash-list SHA-256:
  `62c6e924a57bbefe38813b6c9aed9fbc8b11383742b67035b3564600bdee23ef`.
- Original and instrumented code-section SHA-256:
  `d0af9d36a8e40af4cb72decdc86518d8b65ff97c06a67136e487e31d3e27544d`.
- Original and instrumented data-section SHA-256:
  `644fa95254a5c00dd616433a2ec2bd17c6fd3298b8eaa391d794a49bf6c0f1e4`.

Every non-export section and every original function body is checked separately.

## Original Clock Source

The original JS dispatch expressions are:

```js
4614215: () => "undefined" != typeof performance && performance.now
4614279: () => performance.now()
4614309: () => Date.now()
```

Both Wasm imports `a.a` and `a.c` use `Sc`, which directly returns the expression
result:

```js
function Sc(a, b, c) {
  b = Rc(b, c);
  return Tc[a].apply(null, b);
}
```

The supplied index identifies import 0 (`a.a`) as
`(i32,i32,i32)->i32`. Its function-object result is therefore converted to i32,
not tested for JavaScript truthiness. In the observed Chromium 159 browser,
both native `performance.now` and the probe wrapper convert to zero. The raw
original glue consequently records an unavailable preferred source and chooses
`Date.now()`. There are no `performance.now()` calls in either passing report.
The probe does not modify the import or supply a truthiness-correcting adapter.

## Static Order

The supplied tools establish these separate values:

| Site | Original instruction | Meaning |
| --- | --- | --- |
| `f375` j45, `0x00e85d` | First host sample, then store to `4648920` | Shared initial clock origin |
| `f375` j96, `0x00e8eb` | Separate host sample unless render cache is active | Returned/current clock value |
| `f1633` j2333, `0x168dbd` | First constructor call to `f375`, return stored to `5440160` | Constructor-owned returned value, not shared origin |
| `f1633` j7033, `0x16bf4a` | Later constructor call to `f375`, return stored to `5716216` | Constructor initialization of previous-frame time |
| `f3395` j613, `0x325a14` | A later startup call to `f375`, again stored to `5716216` | Main/startup refresh of previous-frame time |
| `f1925` j5, `0x19d8ef` | Frame-entry call to `f375` | Current frame-entry time |
| `f1925` j6307, `0x1a100a` | Separate call to `f375` | Render sample, installed in the scoped cache |

`flow.py` places the first constructor call directly in the function body,
outside a conditional. The later constructor call is in the constructor's
initialization region. Its store target is the same previous-frame field that
`main` later refreshes. The `noInitialRun` observation does not execute that
later `main` refresh.

Function 2238 loads the shared initial origin for its elapsed-time arithmetic.
The constructor-owned returned value and previous-frame time must not substitute
for that origin. Frame delta uses the frame-entry/previous pair; render
animations share the separately sampled scoped render clock.

## Runtime Observation

Passing reports:

- `reports/client/startup-clock-original-glue-20261229-v4.json`.
- `reports/client/startup-clock-native-glue-20261229-v3.json`.

The controlled host returns `1000.125 + 17.25 * precedingCallCount` from both
clock APIs. Emscripten filesystem initialization makes 18 `Date.now()` calls
before the constructor's first clock sample. These glue calls are retained with
their stacks rather than discarded or mistaken for Wasm samples.

| Global host ordinal | Caller | Returned milliseconds | Observed destination |
| --- | --- | --- | --- |
| 19 | First `Of -> f375`, first host sample | 1310.625 | Shared initial origin |
| 20 | Same first `Of -> f375`, second host sample | 1327.875 | Constructor-owned returned value |
| 21 | Later `Of -> f375` | 1345.125 | Constructor previous-frame time |
| 22 | Explicit exported clock observer after runtime initialization | 1362.375 | Returned only; all three stored values remain unchanged |

Stacks identify the two original `Of` call sites and all three `f375` samples.
The reported instrumented instruction offsets differ from the original offsets
because the export section grew; the function bodies did not change.

The native-pass-through run uses saved native clock methods and substitutes no
time values. It observes the same source selection, stacks and three-sample
order. Its constructor samples happened within one millisecond and all returned
`1798491807105`; equality of their values does not merge their calls.

Both runs retain identical `Math.random`, `crypto.getRandomValues` and original
`a.Ga` function identities. The shared petal engine's state, initialized flag
and random-device flag are zero before and after construction and after the
explicit clock call. No random source, imported function, seed or random state
was patched. This probe does not wrap entropy calls or establish the absence
of random consumption elsewhere.

## Verification

`node --test tests/client/startup-clock-probe.test.mjs` passes all four tests:

- Export-only transformation, every original body, raw dispatch expression and
  original glue constructor registration.
- Controlled original-glue report, precise sample destinations and driver/host
  hashes.
- Native-pass-through original-glue report with the same bounded assertions.
- Rejection of conflated origin/returned/previous samples, changed random state
  and changed source-coercion facts.

Reproduction:

```sh
node tools/client/recovery/startup-clock-probe.mjs --out /private/tmp/clock-controlled-new.json
# Open the emitted unique loopback URL in the browser; the server exits after one report.
node tools/client/recovery/startup-clock-probe.mjs --native --out /private/tmp/clock-native-new.json
node --test tests/client/startup-clock-probe.test.mjs
```

Static reproduction, from `agent/client-analysis`:

```sh
python3 trace.py ../../reference/52618cae/client.wasm
python3 flow.py ../../reference/52618cae/client.wasm 375 45
python3 flow.py ../../reference/52618cae/client.wasm 1633 2333
python3 flow.py ../../reference/52618cae/client.wasm 1633 7033
python3 flow.py ../../reference/52618cae/client.wasm 3395 613
```

`trace.py` reports 442 dispatch sites, 406 single-key and 36 conditional,
covering 140 keys. Its output is static dispatch coverage, not runtime coverage.

The first retained clock report is a failed probe assertion: it incorrectly
treated filesystem glue calls as constructor `f375` calls. It is preserved;
the passing probes filter by observed Wasm stack and still retain every call.
Earlier passing report versions remain retained as intermediate observations.

## Integration Limit

The current semantic runtime integration is limited to the first `f375`
two-sample initialization, the distinct origin, raw capability conversion and
scoped render cache. This observation does not claim that it reproduces all of
`Of`, its later previous-frame initialization, or the complete main/startup
sample sequence. The addresses and function numbers above are analysis facts,
not runtime implementation contracts.

Whole-home shared-engine ordering, browser-pixel equivalence, natural full-page
startup delays, account authorization and complete homepage acceptance remain
outside this probe. The constructor host is a unique loopback origin with native
Emscripten filesystem/cache initialization; it neither reads production-origin
storage nor performs server login.
