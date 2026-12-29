# Homepage Grass Background

## Source And Scope

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- The authoritative input is `reference/52618cae/client.wasm`.
- Exact instruction locators below are from the digest-checking
  `agent/client-analysis/index.py`, not from `build/analysis/client.wat`.
  That older WAT has a different module identity and is not evidence for this
  recovery.

This slice recovers the ordinary homepage's coordinate-seeded grass, scrolling
motion, fixed-quality raster surfaces, overlap reuse, and resource ownership.
It does not claim all source variants, the complete general background cache,
floating petals, or full homepage pixel parity.

## Resources And Tile Selection

`f480` initializes the background resource groups. The ordinary grass group has
four entries, each with a 256 by 256 view box and 18 ordered filled paths.
`f1073`, instructions 1021-1124, selects that span and uses a 512 by 512 logical
tile. Its tile callback is `f5392`, indirect table slot 17272.

`f5392` hashes the signed tile coordinates as unsigned 32-bit words. The mix
uses multiplier 1540483477, initial xor 3733933224, and final shifts 13 and 15.
The generated state has the standard subtract-with-carry parameters
24-bit words, short/long lags 10/24, and discard block 223/23: `std::ranlux24`.
The recovered implementation uses this standard engine and libc++'s
`std::uniform_int_distribution<std::uint32_t>{0, 3}`. It does not reproduce
random-engine or distribution internals.

`tools/client/recovery/import-home-background.mjs` reads the four original SVG
files with ElementTree, checks their identities, and normalizes paths through
unchanged original `f410`/`f382`. Hexadecimal float literals preserve all original
binary32 coordinates. Each tile contains 114 normalized path commands.
The SVG files are copied unchanged to `client/assets/tiles`; the generated
`grass_paths.hpp` is the only tile-path dependency of the candidate.

The same tool appends observation exports, without changing any other Wasm
section, and executes original `f480` and `f5392` for all coordinates
`x,y` in `[-4,4]`. It identifies each variant by the 18 original filled-path
handles. The 81 results and preserved-section hashes are retained in
`reports/client/home-background-original.json`. That probe is bounded original
execution evidence, not complete semantic acceptance.

## Motion And Quality

Original `f2238`, instructions 279-291 (`0x203deb`-`0x203e0e`), updates horizontal
position with these precision boundaries:

```text
x = float(double(delta_ms * 100.0f) / 1000.0 + double(x))
```

Instructions 350-362 (`0x203eae`-`0x203edc`) use the first homepage time sample as
the phase origin:

```text
y = float(sin(fmod((now_ms - origin_ms) * 0.0004, 2*pi)) * 200.0)
```

The period is the complete binary64 constant `0x401921fb54442d18`.
`HomeBackground` uses `std::numbers::pi`, `std::fmod`, and `std::sin`.
The original probe also executes unchanged remainder/sine functions
`f453`/`f400` with the recovered caller arithmetic, retaining five float32
results including negative time and multiple completed periods.

The general `f1073` quality parameter is not the viewport scale. Its
instructions 1504-1544 calculate:

```text
resolution_step = max(1, ceil(quality * max(tile_width,tile_height) * 0.125f))
raster_tile_side = float(resolution_step) * 8.0f
```

Crucially, both homepage `f2238` calls pass literal `1.0f`, at call offsets
`0x203f22` and `0x204d92`. Thus the homepage's 512-pixel tile raster is
intentional, including at different viewport scales or device pixel ratios.
The parent transform scales its composition. The candidate keeps this
homepage-specific constant rather than introducing an unused quality control.

## Cache Boundaries

`f1073` dispatches to general tile-cache `f784`, whose body occupies
`543191..553292` in the original Wasm.

| Original instruction range | Recovered ordinary-homepage behavior |
| --- | --- |
| 73-167 | Existing surface and identical bounds can be reused when source and quality identities also match. |
| 232-277 | Compute the old/new tile-bound intersection; an empty intersection requires full drawing. |
| 322-378, `0x084c86..0x084cf2` | Expand immediately when dimensions do not fit. Consider shrinking only after strictly more than 1000 ms, and only when allocation exceeds desired size by strictly more than one raster tile. |
| 394-439, `0x084d0d..0x084d71` | Reuse a same-sized scratch surface, otherwise resize or allocate it, then clear. |
| 441-455, `0x084d74..0x084d95` | In-place overlap copy uses the copy composite operation. |
| 642-718, `0x084efa..0x084f93` | Copy the overlapping rectangle with old/new coordinate origins and update use time. |

`HomeBackground` owns lazy path handles and two raster surfaces. Stable bounds
emit only composition, with no tile drawing or resource allocation. A bounds
change copies the overlap and draws only newly exposed tiles. Reset/release
dispose all handles and are idempotent.

The original also has source/quality identity checks, dirty-tile tracking,
shared-surface LRU management, resource-allocation failure handling, and
capability-specific cache splitting. Those branches are outside this fixed
grass component and have not been accepted by this probe. They must be
recovered before reusing this class as a general world-background cache.

## Verification

Commands:

```sh
node tools/client/recovery/import-home-background.mjs --check
node --test tests/client/home-background-extraction.test.mjs
```

The first checks all copied SVGs, generated paths, provenance, and the original
probe report without writing them. Run without flags to regenerate both assets
and the report, or use `--probe-only` to regenerate only the report.

`tests/client/home-background-core.test.cpp` verifies the original 81 tile
choices, all resource shapes, the five original motion samples, first-frame
composition coordinates, no-work stable frames, overlap copying, immediate
growth, delayed shrink, invalid extents, and idempotent cleanup.
Native Clang C++20 and Emscripten C++20 compilation and execution pass with
`-O2 -Wall -Wextra -Werror`; the native test disables only the aggregate
missing-field warning. The Emscripten test uses the standard libc++ random
engine and math library, with no replacement standard-library functions.

Runtime dependencies are `home_background.cpp`, `canvas_commands.cpp`,
`vector_icon_path.cpp`, `ui/viewport.hpp`, and the static asset header.
Neither the original artifacts nor analysis tools are required to compile or
execute this component. Full original/candidate browser-frame acceptance
remains a separate integration obligation.
