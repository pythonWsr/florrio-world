# Login Icons

## Source Identity

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Frozen Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Frozen JavaScript SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Decompiled navigation text:
  `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.

These are local artifact observations. Function numbers and data locations
below are analysis locators, not runtime dependencies or reconstructed object
layouts.

## Geometry And Drawing

The login caller is `f3611` / `f_xhe`, decompiled line 524360 onward.
`TitleScene` supplies the centered icon frame before these resource-local
transforms. All recovered paths use nonzero fill.

| Resource | Original chain | Commands | Local transform |
| --- | --- | ---: | --- |
| Guest fill | Triangle created by `f2238`, lines 364146-364251 | 5 | Scale `0.4f` |
| Guest outline | Same triangle through `f403` with round 1-unit stroke | 29 | Scale `0.4f` |
| Passkey | `f1452`, line 239185; 550-byte SVG path at data location 421799 | 47 | Scale `1.0f / 512.0f`, translate `(-256,-256)` |
| Discord | Constructed path in `f1578`, lines 274199-275425 | 44 | Scale `0x1.cd8568p-7f`, translate `(-35.5,-27.5)` |
| Apple | `f2037`, line 334037; 303-byte SVG path at data location 316762 | 16 | Login scale `0.5f`, then resource scale `0.002f`, translate `(-421,-500)` |

The original Guest vertices are `(1,0)`,
`(-0.5000000596046448,0.8660253882408142)`, and
`(-0.49999991059303284,-0.866025447845459)`. The candidate retains the original
float path results, including the rounded stroke geometry. Both Guest paths
are filled with `(23,169,33)` in the login caller. Although the caller first
sets white, it changes to green before either fill. The retained original
homepage frame confirms that order; a white triangle was not substituted.
Discord and Apple use white. Passkey uses the existing resource renderer and
its independently recovered white offscreen cache.

| Resource | Normalized path SHA-256 |
| --- | --- |
| Guest fill | `5011e6440615be043bd632d061027ead04b3c02f79ae15367919be6ad8a0311d` |
| Guest outline | `2ce6ab7e8d95821f78ce17ca133648c400deac2c542f8615859a697db14622a5` |
| Passkey | `f72e62c836079defcd785dc383a09dd840930d15931f6add24ce08ca688f86d5` |
| Discord | `905c160bee4f885178f64bae9ec971e39949efeb9def3bc16224fe1c3166830f` |
| Apple | `b1cdd984fa8d3e9dc5d4882ba4aa8db6ece408e921b79399c7c34d630df32bab` |

The SVG source SHA-256 values are
`45af555e28ab8b5e0eb16f938747a4ff9dea719fcee811bd6d59297ee086cb7b`
for Passkey and
`af1c9772cd3e9613572bbadfb503fb0b8452065966d6c0aaa0f0dd52710ab0a7`
for Apple.

## Typed Candidate

`client/ui/login_icon_paths.*` contains generated, typed path commands.
`client/browser/login_icons.*` owns retained host path handles and Passkey
cache lifetime. It exposes `draw_icon`, `release`, `invalidate_surface`, and
`reset`; it does not read the original Wasm or browser storage. `reset` must
be paired with a cleared `CanvasCommands` resource pool and cleared host
resources, while `release` emits explicit destruction commands.

Guest, Discord, and Apple paths are materialized once per renderer lifetime.
Passkey uses `VectorIconRenderer`, preserving its size-sensitive raster cache
rather than drawing a fabricated replacement. Canvas state is saved/restored
around the resource-specific drawing.

## Reproduction And Verification

```sh
node tools/client/recovery/login-icon-probe.mjs --out reports/client/login-icons-original.json
node tools/client/recovery/import-login-icons.mjs
node --test tests/client/login-icon-extraction.test.mjs
```

The original-only probe adds exports without changing original code or data
sections. It invokes the original path parser, round-stroke builder, and the
three resource renderers with an identity drawing context. It checks that
Passkey/Apple parsed SVG output equals their actual resource-renderer path
output. Its scope is icon geometry and identity-context drawing, not browser
homepage acceptance.

`tests/client/login-icons-core.test.cpp` checks all 141 commands through their
FNV-1a-64 fingerprints, transforms, Guest fill order/color, Passkey 2-by-2
identity-frame cache/reuse, path reuse, release, and reset. Native compilation
and execution pass with C++20 and warnings-as-errors. AddressSanitizer and
UndefinedBehaviorSanitizer compilation and execution also pass with
`-fsanitize=address,undefined -fno-omit-frame-pointer`.

End-to-end screenshot parity, authorization, and post-selection state remain
separate integration checks. These tests do not claim complete homepage
recovery.
