# Ready Scene Differential

## Scope

Original build `52618caec8c835bda88ce34c17aa6214ef3f7f84`, Wasm SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
The original observer executes the Ready constructor slice, measurement
(`f2012`) and drawing (`f3674`); original function bodies are preserved.
Candidate drawing uses `client/browser/home_ready_scene.{hpp,cpp}`.
Original locations and fixture writes remain in offline observation tools.

`tests/client/home-ready-scene-probe-driver.cpp` invokes the semantic candidate
independently. Both sides receive a width metric of Unicode codepoint count
times font size times 0.5, fallback font bounds, identity parent transform and
minimum/maximum constraints of 640 by 608.

The twelve fixtures combine masks 0, 2 and 31, active/inactive Hel lock, and
named/limited-guest profiles. The server time is 100, lock deadlines are 100 or
101, selected biome is 1, and profile/owner presence is explicit.

## Compared Output

All twelve cases match exactly:

- Six float32 minimum/preferred/maximum size components.
- Ordered rounded-rectangle fills, including geometry, affine transform,
  radii, RGB color and alpha.
- Ordered text fill/stroke commands, including text, affine transform, local
  position, font size, alignment, RGB color, alpha and stroke width.

The final report is
`reports/client/home-ready-scene-differential-20261229-v3.json`.
Earlier reports retain the missing biome backdrop and then the incorrect use
of its trailing 20-pixel layout spacer as drawable height. The recovered
backdrop uses the padded grid's own dimensions, black fill, radius 5 and alpha
`float(60/255)`; the separate spacer is not painted.

Arrow path geometry is independently compared by `ready-icon-extraction` and
`ready-icons` tests. This normalized comparison does not establish browser
font pixels, clipping, animation timing, pointer/keyboard/touch activation,
service compatibility, or complete-homepage acceptance.

## Model Validation

`reports/client/home-ready-model-validation-20261229.json` retains 2,114
original Ready-toggle observations. The native ASan/UBSan build and the
Emscripten 6.0.10-git Node build both pass core assertions, all toggle cases,
and 1,024 biome gate cases without diagnostics. Queued bytes, optimistic
values/latches and double deadline bits agree. No original host imports run
during toggle observation.

The report contains exact compilation commands and source identities.
After building the two focused executables, retain a fresh report with:

```sh
node tools/client/recovery/home-ready-model-report.mjs --native /path/to/native-binary --emscripten /path/to/emscripten-script.js --out /path/to/new-report.json
```

Native sanitizer coverage is limited to this focused model test. The
Emscripten test runs under Node and does not claim browser or live-server
validation.

## Reproduction

```sh
node --test tests/client/home-ready-scene-probe.test.mjs tests/client/home-ready-probe.test.mjs tests/client/home-ready-layout-probe.test.mjs tests/client/home-ready-widget-probe.test.mjs tests/client/biome-choice-grid-probe.test.mjs tests/client/ready-icon-extraction.test.mjs tests/client/ready-icons.test.mjs tests/client/ready-button-probe.test.mjs
node tools/client/recovery/home-ready-scene-probe.mjs --out /path/to/new-scene-report.json
```
