# Home Toolbar Renderer

## Scope And Identity

This record follows [the provider map](home-toolbar-provider-map.md) and covers
the twelve base toolbar icon providers, Gallery's fixed composition, and the
deferred tooltip consumer. It does not establish that the homepage is complete.
Account's reminder branch, root badge/shortcut/pulse consumers, and the shared
offscreen-surface eviction policy remain separate recovery work.

- Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JavaScript: `reference/52618cae/client.js`, SHA-256
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Decompile: `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
- Retained identity:
  `ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.

Original function indices and memory locations are evidence locators only.
Candidate runtime code uses typed resources, affine transforms, provider input,
and the existing Canvas command backend. No original memory layout is a runtime
contract, and no display surface was added to the frozen client.

## Base Providers

`HomeToolbarRenderer` consumes the button transform already composed by
`HomeScene`, including its attention scale and rotation. The icon provider does
not apply those effects again. Availability alpha is a layout input, not an icon
opacity override.

| Slot | Entry | Recovered draw operation |
| ---: | --- | --- |
| 0 | Craft | Scale 40; named original path; cached normalized 512 geometry. |
| 1 | Talent | Scale 40; named original path; cached normalized 512 geometry. |
| 2 | Inventory | Scale 40; named original path; cached normalized 512 geometry. |
| 3 | Settings | Existing typed native geometry and persistent hover angle. |
| 4 | Account | Float `size*50/60`; cached normalized 512 geometry; typed reminder branch below. |
| 5 | Achievements | Float `double(size)*1.4`; cached normalized 512 geometry. |
| 6 | Guild | Float `double(size)*0.85`; cached normalized 512 geometry. |
| 7 | Gallery | Fixed composition and extent-100 offscreen cache described below. |
| 8 | Shop | Float `size*22/60`; direct original path; scale `1/256`, center `(-256,-256)`. |
| 9 | Changelog | Float `size*40/60`; cached normalized 512 geometry. |
| 10 | Discord | Float `double(size)*0.6`; direct shared login path; scale `0x1.cd8568p-7f`, center `(-35.5,-27.5)`. |
| 11 | QQ | Float `size*40/60`; direct original path; scale `0x1.a73494p-12f`, center `(-0x1.05dp+10f,-0x1.35b666p+10f)`. |

The shared [vector cache](vector-icon-cache-evidence.md) handles the seven
normalized-512 providers. Static paths are materialized once. Discord reuses
`ui::login_icon_path(LoginIconPath::discord)` instead of a second path table.
Its original native provider is function 7422; an exports-only observation
module had SHA-256
`306d35a3c74d6abc9b3e46083f755912d7fab1a4d5b7ae988f6ed9db63b864d2`.
The captured path has 44 commands, three contours, and nonzero fill. The
normalized command/coordinate stream has:

- SHA-256:
  `905c160bee4f885178f64bae9ec971e39949efeb9def3bc16224fe1c3166830f`.
- FNV-1a-64: `34f527628bbda68d`.
- Size-60 identity-parent transform:
  `[0.5070422291755676,0,0,0.5070422291755676,-18,-13.9436616897583]`.

The FNV fingerprint is only a compact regression check. The source identity
and exact SHA-256 retain the provenance; neither fingerprint implies a visual
differential was performed.

## Gallery Composition

Original function 7548 spans decompile lines 749704-750402 and WAT lines
2311397-2313833. It was observed through an exports-only module with SHA-256
`57f358bd85305dffa83bfa5cebbf70042dd08e839d7244167120ff7f1f965c9b`.
The relevant JS renderer-mode selector is literally `()=>!1` in
`client.js:82`; the candidate therefore restores the established false branch.

The outer transform scales by `float(double(size)*0.5/55)`. The logical bounds
are `[-50,-50,50,50]`, not the 512-unit bounds of the SVG icon cache. Density
comes from the composed outer affine using the shared vector-density rule.
The provider skips drawing when `100*density < 0.5`.

Cache selection reuses `select_vector_icon_cache_entry`: lower density ratio
`0.8333`, upper ratio `1.4286`, and preferred new density `1.1*requested`.
Grayscale and ordinary entries are distinct. A new entry's raster density is
`float(double(requested)*1.1)`, each surface dimension is at least one and
otherwise follows the original ceiling/conversion rule for `100*density`.
The cropped source extent is the unrounded float `100*raster_density`.

Raster drawing:

1. Clear and save the new surface; line width 5, round join and round cap.
2. Set white fill and stroke, or RGB 254 in grayscale mode.
3. Scale by raster density, translate `(50,50)`, retain the original affine
   operation order, rotate -45 degrees using literal `0x1.6a09e6p-1f`, and
   translate `(-4,0)`.
4. Fill and stroke the closed tail triangle `(-37,0),(-25,-9),(-25,9)`.
5. Fill the fixed stripe path with even-odd winding.
6. Stroke the ellipse centered at zero with radii `(30,20)`.
7. Set line width 3. Stroke the upper quadratic
   `(25,-5) -> (35,-5) -> (40,-15)` and fill its radius-5 endpoint circle;
   draw the symmetric lower quadratic and circle.
8. Clear the current path and restore the surface state.
9. Draw the cached crop to destination `{-50,-50,100,100}` under the outer
   affine. Tint uses the existing temporary-surface and source-atop contract.

The 23-command stripe path is captured data, not a newly drawn substitute.
Normalized bytes are the Canvas path opcode followed by little-endian float32
coordinates, excluding resource handles:

- SHA-256:
  `2eccf945cb40011d06e1d39e39d4ca3037b61482a8240b73b27641d6c1f761ab`.
- FNV-1a-64: `4bdd5df9cbd70c43`.

At size 60 with identity parent, the original observation produced:

- Surface: `61 x 61`.
- Raster density: `0.6000000238418579`.
- Raster affine:
  `[0.4242640733718872,-0.4242640733718872,0.4242640733718872,0.4242640733718872,28.302946090698242,31.697057723999023]`.
- Outer affine:
  `[0.5454545617103577,0,0,0.5454545617103577,0,0]`.
- Source width and height: `60.000003814697266`.

Those values, path winding and fingerprint, density reuse, separate grayscale
entries, tint, invalidation, release, and the zero-size threshold are verified
in `tests/client/home-toolbar-renderer-core.test.cpp`. The original timestamp
reads are cache-usage bookkeeping; they are not evidence of Gallery animation.
The global LRU and usage-clock ownership are not reconstructed by this provider.

## Deferred Tooltips

Source chain: title construction function 625, enqueue function 707
(decompile line 148949), consumer function 2239 (decompile line 370697, WAT
953261), and root flush (decompile line 624161). Static inspection establishes
the consumer rules; native tests verify the candidate command output. This is
not a browser pixel comparison against the frozen client.

- Resolve/cache the title before alpha and capacity tests.
- A queue of 32 entries skips overflow. Skip alpha when `double(alpha)<0.0001`.
- Title text is literal, single-line-document content at size 16, white with
  black outline 0.12. It is not reparsed as markup.
- Anchor in framebuffer coordinates is
  `{tx+a*offset.x+c*offset.y, ty+b*offset.x+d*offset.y}`.
- Flush after the scene's other rendering. Convert through the original
  inverse-affine operation order, then render with the root viewport scale.
- Group zero centers x and starts y; group one starts x and centers y.
- Clamp left/top to 12, then right to `logical_width-2-width` and bottom to
  `logical_height+1-height`, preserving that sequential order.
- Black rounded background is `{x-7,y-7,width+14,height+11}` with radius 5
  and clamped alpha `alpha*0.5`. Text origin is `{x,y-2}`, alpha clamped.
- Comparison/select behavior preserves NaN. A float equal to `0.0001f` is
  below the double literal threshold and is skipped.
- Ordinary titles cache once. Craft uses its current strategy and rebuilds
  when dirty. Translation failure creates no fake English title.

The renderer requires a persistent loaded `LocalizationCatalog` and a real
`TextMeasurer`. Browser measurement uses Canvas font metrics; it does not
substitute estimated text widths.

## Account Reminder

The Account provider now exposes `AccountReminderInput` as a typed owner
contract. `std::nullopt` suppresses the branch entirely; the renderer never
infers reminder state from HTTP authorization. The owner supplies the three
original gates (`current_scene_flag`, `tutorial_active`, and
`oauth2_data_available`), an optional profile level, and the frame clock.

After all gates pass, `UI/Login/Reminder` is resolved lazily. Translation
failure emits no text. The document uses the original 16px white outlined
style (black stroke, outline ratio `0.12`), changing to RGB `(255,51,51)` when
the supplied level is at least 26. A persistent phase advances by
`delta_ms/500` and is capped at `1`; a clock gap strictly greater than 4000ms
resets the phase before advancing. The text is centered below the Account
button and receives the original cosine wobble
`cos(phase*8*pi)*0.05` through the existing Canvas affine/text helpers.

Native command-level coverage verifies absent state, each gate, localization
failure, phase progression and clamp, the exact reset boundary, color
threshold, and renderer reset behavior. Root/controller resolution and the
separate pulse/badge consumers remain outside this renderer slice.

## Ownership And Validation

`release(commands)` releases cached icon surfaces and all materialized paths
and clears pending tooltips. `invalidate_surface(id)` invalidates matching
metadata after an external owner has released the surface. `reset()` clears
provider metadata and must be paired with `CanvasCommands::reset()` and a
cleared host resource pool. The owning scene preserves parent Canvas state.

Strict native compilation passed with `-Wall -Wextra -Werror` and
`-ffp-contract=off`; macOS native builds also use `-Wno-unknown-attributes` for
the pre-existing Emscripten export attribute. All nine toolbar test groups
passed, including resource lifecycle and title-cache boundaries.

Still unresolved:

- Account reminder's root/controller/persisted gate integration and its pulse overlay.
- Root badge, shortcut-label, and general pulse-overlay consumers.
- Shared offscreen-cache LRU/timestamp lifecycle.
- Inventory's saved root translation consumer.
- Full frozen/candidate browser visual and interaction differential.
