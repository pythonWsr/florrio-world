# Settings Toolbar Icon Recovery

## Scope And Identity

This record covers only the original Settings toolbar icon provider. It
recovers the provider's typed path, transform, color modulation, animation
state, and CanvasCommands emission. It does not select a production client,
change the ABI, add a display surface, or claim frozen/candidate visual
differential validation.

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JavaScript: `reference/52618cae/client.js`, SHA-256
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Decompiled source: `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
- Provider: `f7679` / `f_jik`, table 0 slot 125.
- Decompiled function range: lines `758686-760217`.
- WAT function range: lines `2341786-2346470`.
- Lazy path-construction range: decompile lines `758753-760189`.
- Final materialize/fill sequence: decompile line `760207` onward.

Function and table identity were independently verified from the original
element section. The implementation uses no original linear-memory addresses.

## Original Provider Semantics

The provider receives a drawing context and the icon parameter block. It uses
only the parameter block's delta time (`+0`), size (`+8`), and hover flag
(`+28`) for the Settings-specific animation. It keeps a double rotation angle
in provider state:

- When hovered, `angle += delta_ms / 1000`.
- Otherwise it eases toward zero with
  `0x1.b6b7d3a7ff01ep-7` through the original exponential interpolation and
  `nextafter` fallback.
- Local scale is `float(double(size) * 2.55 / 60)`.
- The linear affine matrix is post-multiplied by the rotation. The resulting
  local translation is moved by `(-8,-8)` in the rotated local basis.

The fill color starts white. The original `f374` color helper applies the
context's grayscale and tint state. `ToolbarIconColorState` preserves those
typed inputs; the implementation uses the same luminance coefficients and
float tint blend as the recovered player-byte color helper. A full white icon
therefore becomes `(254,254,254)` under the original grayscale truncation,
not an assumed `(255,255,255)`.

## Exact Path

The lazy geometry consists of 56 path commands:

- 2 move commands,
- 24 line commands,
- 28 cubic commands,
- 2 close commands.

The first contour is the gear outline and the second is the circular center
opening. The typed path is emitted with existing `CanvasCommands` move, line,
bezier, and close operations and filled using `FillRule::even_odd`.

The FNV-1a-64 digest of the original verb bytes (`0,1,4,5`) and little-endian
f32 operands is `92ada45ae6c97ee8`. This is a compact integrity check for the
recovered constants; it is not an image hash.

## Candidate Module

`client/ui/home_toolbar_icons.hpp/.cpp` provides:

- `settings_icon_path()` for the exact typed path;
- `toolbar_icon_white_color()` for the recovered white/grayscale/tint result;
- `ToolbarIconContext` for local, parent, and cached matrices, composition and
  dirty flags, color modulation, and fill-state side effects;
- `SettingsIconState` for the double rotation and lazy path ownership;
- `render_settings_toolbar_icon()` for CanvasCommands emission;
- `release_settings_toolbar_icon()` for returning the live host path ID.

The path is allocated once per `SettingsIconState` through the existing
CanvasCommands path allocator and reused on later frames, matching the
original lazy host-path cache boundary. Ordinary destruction uses
`release_settings_toolbar_icon()`; callers use `SettingsIconState::reset()`
only when the owning CanvasCommands/path registry is also reset.

The draw function emits fill color, path creation and geometry (when needed),
a changed transform, and an even-odd fill. The original provider does not
begin the context path before or after this fill. Matrix caching compares f32
bit patterns, including signed zero. When composition is enabled, the parent
matrix is multiplied by the centered local matrix in the original arithmetic
order. After drawing, the local matrix retains the provider's scaling and
rotation but not the temporary `(-8,-8)` translation, and is marked dirty.
The cached matrix remains the centered/composed matrix most recently emitted
to the host. The parent matrix is not mutated.

## Verification

`tests/client/home-toolbar-icons-core.test.cpp` verifies:

- path command count, contour boundaries, finite coordinates, and the
  original f32 geometry digest;
- white, grayscale, full-strength tint, and byte-wrapping tint behavior;
- the complete first-frame command sequence, exact path operands, even-odd
  fill, and absence of context begin-path commands;
- path reuse and bitwise transform caching on subsequent frames;
- nonidentity/sheared local and parent matrix composition;
- hovered one-second rotation, transformed centering, and local-matrix
  restoration/dirty state;
- distinct path IDs, release/reuse, and paired registry/state reset;
- easing, nextafter progress, zero/negative/infinite/NaN time steps.

The focused native test was compiled and run with:

```text
g++ -std=c++20 -O2 -Wall -Wextra -Werror -Iclient \
  tests/client/home-toolbar-icons-core.test.cpp \
  client/ui/home_toolbar_icons.cpp client/render/canvas_commands.cpp
```

The same focused test passed with Emscripten `em++` using
`-sMODULARIZE=1 -sENVIRONMENT=node`. The generated factory was explicitly
invoked with
`node -e 'require("/tmp/home-toolbar-icons-test.js")()'` so the assertions
executed rather than merely loading the factory. These tests are semantic and
command-stream focused. They do not execute the frozen Wasm provider or
establish runtime visual equivalence.

## Remaining Integration Boundary

The module is not yet registered as the production icon callback. The caller
must adapt the root icon parameter block into `SettingsIconInput`, provide
the typed context and color state, retain its side effects, and release or
reset its path ownership alongside the CanvasCommands registry. The account
reminder, other toolbar icon families, full root renderer, and server
authorization remain outside this focused recovery.
