# Shared Rarity Palette

Date: 2026-12-30. This is a shared color-data provider, not a page or complete
card renderer.

Authority: `reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
Evidence is local WABT inspection and original-Wasm execution, not REA Evidence
or current-server behavior.

## Original Boundary

The decompilation was read first: functions 5350 and 5351 at lines
667624-667632 in `/private/tmp/florr-client-52618cae.dcmp`.
WAT lines 2043937-2043964 confirm their exact loads and writes. Function 5350
returns the first palette entry independently of its other arguments.
Function 5351 selects three RGB bytes using the descriptor's rarity byte;
the descriptor type is unused.

The same table supplies the shared-card badge path in function 533, including
WAT line 114702. The ten in-domain colors are:

| Rarity | R | G | B |
| --- | --- | --- | --- |
| 0 | 126 | 239 | 109 |
| 1 | 255 | 230 | 93 |
| 2 | 77 | 82 | 227 |
| 3 | 134 | 31 | 222 |
| 4 | 222 | 31 | 31 |
| 5 | 31 | 219 | 222 |
| 6 | 255 | 43 | 117 |
| 7 | 43 | 255 | 163 |
| 8 | 238 | 238 | 238 |
| 9 | 85 | 85 | 85 |

`ui/rarity_palette.*` owns these as an immutable standard array. It returns
color values, not borrowed memory. Invalid rarities return `nullopt`; this is
an explicit candidate precondition, not a claim about original out-of-domain
table reads. Production contains no original addresses or object layout.

## Verification

The observer adds exports only for whole original functions 5350 and 5351.
Original code and data sections remain unchanged. It varies every descriptor
type byte across all ten valid rarities, checks output sentinels, and varies
the default provider's ignored arguments.

Each of the native, ASan/UBSan and pinned Emscripten reports passes
**2,563 cases with zero mismatches**:
`reports/client/rarity-palette-differential-{native,sanitized,sdk}-20261230-v1.json`.
The independent sanitizer and SDK core programs pass all 256 rarity inputs,
including the candidate invalid-input contract and independent return copies.
The focused Node test also passes.

No color modulation, badge darkening, browser pixels, Inventory page,
authorization or gameplay acceptance is implied by this data-provider check.
Badge drawing has its own enclosing original-instruction differential.

```sh
node --test tests/client/rarity-palette-probe.test.mjs
node tools/client/recovery/rarity-palette-probe.mjs \
  /private/tmp/rarity-palette-new-sdk.json --emscripten
```
