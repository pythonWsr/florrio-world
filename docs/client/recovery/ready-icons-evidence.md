# Ready Drawing Resources

## Identity And Scope

The original is `reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
Its paired JavaScript SHA-256 is
`bb8c221a1c41953eb40351d2a4ee8b8c5528d0b80a40852ef`.
The existing REA identity is
`ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.

This delivery recovers two constant vector resources and independently observes
the existing button primitive and biome palette. It does not establish complete
homepage rendering, animation, hit routing or server compatibility.

## Executed Resource Evidence

`tools/client/recovery/ready-icon-probe.mjs` appends function exports only.
Original code, data, imports and tables are hash-checked as unchanged. The probe
replays the packed point constants and move/line/close construction from the
original Ready constructor (`f2238`), then invokes the original rounded-stroke
routine (`f403`) with width `float(0.48)`, cap 1, join 1 and scale 1.

It executes the original materializer and fill primitive for both paths. No host
imports are invoked. A second construction through the original SVG parser
produces identical base and stroked command bits.

| Resource | Commands | Fill | Normalized SHA-256 |
|---|---:|---|---|
| `arrow` | 5 | nonzero | `5011e6440615be043bd632d061027ead04b3c02f79ae15367919be6ad8a0311d` |
| `arrow_outline` | 29 | nonzero | `1ce4281d5882480e813f73195337b166dbec69f718ecb0fa1aeb8a1944eb8b51` |

`client/ui/ready_icon_paths.{hpp,cpp}` contains only typed constant commands and
an enum-based accessor. Coordinates use exact hexadecimal float literals. The
outline is extracted once; the candidate does not reimplement path stroking or
emulate the original object layout. Its width differs from the guest-login
triangle outline, whose original stroke width is 1.

The native test emits both resources through `append_vector_icon_path` and
checks command counts and float32 geometry hashes. The extraction test compares
the complete generated source files to a fresh original observation.

## Button And Palette Observation

`tools/client/recovery/ready-button-probe.mjs` executes original palette
initialization (`f480`), then direct button drawing (`f470`) in thirteen fixtures:
idle, hover, active, mouse down/release, keyboard down, touch down/release,
stale-generation hover/active, unregistered hover/active, and null-control active.
Palette initialization uses only the existing `a.Ka` memory-copy import; button
drawing invokes no imports. The fixture supplies registration state, so these
checks do not claim to exercise input registration.

The fixture's keyboard-held and primary-release fields are separately verified
against the original input frame update (`f1925`) and Ready consumer (`f3674`).
An earlier observation labeled those two fields in reverse; the current probe
and regenerated report use the corrected mapping.

For a 180 by 50 Ready face at local origin, the original draws the outer rounded
rectangle `(-3,-3,186,56)` with radius 12 and the inner rectangle `(3,3,174,44)`
with radius 6. Base RGB is `(29,209,41)`. Outer RGB stays `(23,169,33)`.
Inner RGB is `(29,209,41)` when idle, `(51,213,62)` when hovered, and
`(26,188,36)` when active or held/released. Stale input generations do not apply
hover or press feedback; explicit active still applies. Null control does not
apply active feedback.

Reuse `ui::render_button` and its existing `ButtonControl`:

| Ready face field | Value |
|---|---|
| position | `(0,0)` |
| dimensions | measured toggle width and height |
| border width, radius | 6, 6 |
| color | `(29,209,41)` |
| interactive | true |
| active | the Ready model's pending/world checked state |

Original `f3674` statically establishes label font size `height * 0.55f`, label x
`float(double(height) * 0.22)`, and label y
`float(double(height * 0.5f) + double(float(double(font) * -1.4)) * 0.5)`.
The two icon paths are always filled, independent of checked state, in base-then-
outline order with nonzero fill, round join and RGB `(23,169,33)`. Their center is
`(width - height * 0.5f, height * 0.5f)` and scale is `height * 0.25f`.
Those composite-label and icon-transform claims are static evidence in this
resource probe. The independent composite drawing comparison and its exact
coverage are recorded in `home-ready-scene-differential-evidence.md`.

The biome options are distinct text-only buttons, not these two vector assets.
The original call uses border/radius 4, height 24 and font size 16. Palette values
below are executed original initialization results:

| Biome | RGB |
|---|---|
| Garden | `(30,167,97)` |
| Desert | `(236,220,184)` |
| Ocean | `(87,133,186)` |
| Jungle | `(58,160,73)` |
| Hel | `(143,56,56)` |
| disabled fallback | `(119,119,119)` |

## Reproduction

```sh
node tools/client/recovery/import-ready-icons.mjs --check
node --test tests/client/ready-icon-extraction.test.mjs tests/client/ready-icons.test.mjs tests/client/ready-button-probe.test.mjs
node tools/client/recovery/ready-icon-probe.mjs --out reports/client/ready-icon-observation-20261229.json
node tools/client/recovery/ready-button-probe.mjs --out reports/client/ready-button-observation-20261229.json
```

The reports preserve added exports, section identities, exact command bits,
palette values and import invocations. They contain no session credentials.
