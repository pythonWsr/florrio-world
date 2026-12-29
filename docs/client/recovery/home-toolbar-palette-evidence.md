# Home Toolbar Palette Evidence

This is a static recovery record for the eleven fixed homepage toolbar color
providers. Craft remains a strategy-provided color. This slice supplies typed
RGB queries, not a toolbar renderer or a complete homepage.

## Source Identity

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JS: `reference/52618cae/client.js`, SHA-256
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Decoded WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
  The same decoded text is archived in
  `reference/52618cae/evidence/protocol/new.wat.gz`.
- Existing REA identity evidence:
  `ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.

The identity evidence anchors the artifact, not a runtime color observation.
The table below comes from static reads of each provider and the active Wasm
data segments it references. Neither the original module nor its providers
were executed.

## Provider Mapping

The slot identities and provider assignments are established in
`home-toolbar-evidence.md`. Each fixed provider writes one RGB value. For a
data-backed color the first two channels are read as a little-endian pair and
the third channel as a byte; the table records the decoded channels rather
than preserving that memory access pattern.

| Slot | Entry | Provider | WAT start line | RGB | Static source |
| ---: | --- | --- | ---: | --- | --- |
| 0 | Craft | `f7814` | 2355387 | delegated | Current strategy's virtual color provider, slot `+52` |
| 1 | Talent | `f7755` | 2350513 | `219, 90, 90` | Active data at `443296` |
| 2 | Inventory | `f7711` | 2347746 | `90, 159, 219` | Active data at `444629` |
| 3 | Settings | `f7677` | 2341471 | `170, 170, 170` | Immediate pair `43690`, byte `170` |
| 4 | Account/Login | `f7652` | 2335646 | `142, 107, 181` | Active data at `443144` |
| 5 | Achievements | `f7620` | 2328887 | `219, 90, 90` | Active data at `4423041` |
| 6 | Guild | `f7588` | 2324069 | `31, 219, 222` | Active data at `4423350` |
| 7 | Mob Gallery | `f7568` | 2317962 | `219, 215, 75` | Active data at `4521320` |
| 8 | Shop | `f7528` | 2305150 | `126, 239, 109` | Active data at `4423344` |
| 9 | Changelog | `f7481` | 2293038 | `155, 181, 107` | Active data at `444624` |
| 10 | Discord | `f7440` | 2280216 | `88, 101, 242` | Immediate pair `25944`, byte `242` |
| 11 | QQ | `f7403` | 2268300 | `0, 202, 252` | Immediate pair `51712`, byte `252` |

Data-backed providers occupy nine WAT lines each. The immediate providers
occupy seven lines each. Craft occupies nine lines and delegates; this record
does not establish a strategy-independent Craft color.

Original addresses and virtual member offsets above are evidence locators
only. They are absent from the candidate runtime implementation.

## Candidate Contract

`client/ui/home_toolbar_palette.*` exposes:

- `home_toolbar_fixed_color(slot)`: constant-time lookup for slots 1 through
  11. Slot 0 and out-of-range slots return `std::nullopt`.
- `home_toolbar_color(descriptor)`: invokes the descriptor's existing typed
  `color(context)` provider when bound; otherwise resolves the fixed color by
  `descriptor.slot`.

Provider callbacks take precedence for every descriptor and are evaluated on
every query without caching. A bound Craft strategy therefore supplies its
current color; unbound Craft remains unresolved. Removing an override restores
the fixed fallback for ordinary entries. Resolution follows the descriptor's
slot identity, not its page ID, group, or current storage position.

The implementation uses candidate-owned RGB values and normal typed
`std::array`/`std::optional` interfaces. It performs no raw heap reads and does
not reproduce Wasm object layouts.

## Validation And Limits

`tests/client/home-toolbar-palette-core.test.cpp` covers all eleven fixed
colors, unbound Craft, invalid and maximum-size slots, descriptor identity,
Craft delegation, ordinary callback overrides, callback context and call count,
non-cached values, and restoring the fallback after removing an override.

The focused test compiles and runs with the pinned Emscripten toolchain using
only the test and `client/ui/home_toolbar_palette.cpp`. It does not execute the
frozen client or perform differential validation against it.

This recovery does not establish complete homepage rendering, button/icon
geometry, palette modulation by later consumers, or animation equivalence.
Those consumers must be recovered and connected through the Emscripten display
path before the homepage replacement can be accepted.
