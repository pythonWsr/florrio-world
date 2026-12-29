# Settings Credits Stack Evidence

This is a bounded recovery of the inner Credits measurement tree. It is not
Credits rendering, interaction, scrolling or natural Settings browser acceptance.
Progress and remaining work are tracked only in the root `RECOVERY.md`.

## Identity And Method

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Original Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Original JavaScript SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Current differential report:
  `reports/client/settings-credits-stack-differential-2026-12-29-v2.json`.
- Report SHA-256:
  `5b620466a617661d8192a4016b1fe87f179ba4d3236690d74d936299e77e7414`.
- Probe source SHA-256:
  `a8e8a49dc19692bbc4e8dd3102a846d74ee6eb1fe5b4d505438c25adfd67ccef`.
- Credits implementation SHA-256:
  `4c63d57ace2b9dd3706ceaecee258c2063817eaa115fe190d753b5c9fdc8e712`.

Static observations use the retained WABT decompile
`/private/tmp/florr-client-52618cae.dcmp` and matching WAT. They are ordinary
local artifact analysis, not REA Evidence. Relevant original functions are:

| Function | Decompiled Name | Role |
| --- | --- | --- |
| 3711 | `f_tle` | Outer ten-pixel inset measurement |
| 3710 | `f_sle` | Outer inset, scroll, clipping and rendering |
| 2034 | `f_gzb` | Scroll-owner measurement |
| 2033 | `f_fzb` | Inner Credits measurement stack |
| 2032 | `f_ezb` | Special-thanks subtree |
| 2031 | `f_dzb` | Conditional translators subtree |
| 2029 | `f_bzb` | Fixed links subtree |
| 2478 | `f_iqc` | UTF-8 text wrapping dependency |
| 789 | `f_jda` | Wrapped-text owner dependency |
| 1192 | `f_wsa` | Wrapped-text measurement dependency |

The original probe appends only retained Settings-constructor regions and
observation exports. It verifies all 7,572 original function bodies remain
byte-identical, with body-identity digest
`62c6e924a57bbefe38813b6c9aed9fbc8b11383742b67035b3564600bdee23ef`.
The C++ component uses typed content cells, constraints, text descriptors and
measurement callbacks. Original heap addresses and offsets are confined to
analysis/probe code.

## Observed Semantics

The content stack contains these ordered cells:

1. Made-by attribution, substituting `Matheus Valadares`, at 18px.
2. A 20px gap.
3. Icon attributions substituting `game-icons.net` and
   `twemoji.twitter.com`, then the tile attribution substituting `kenney.nl`.
   Each uses 16px text and is followed by a 10px gap.
4. The special-thanks subtree: 18px heading, 10px gap, then twelve 16px names.
5. The conditional translators subtree.
6. The privacy/terms links subtree.

The special-thanks names are `Furaken`, `geo`, `kt6543`, `Nickon775`,
`Primrose`, `NerdyAuk`, `IOMAN`, `SizzleGames`, `Dre4dful`, `GiraR487`,
`TechCourse` and `-Sam8375`.

The translators subtree is absent when the trimmed `UI/Language/Credits`
document is empty. Its trimming set is ASCII 9, 10, 12, 13 and 32. When present,
it contains a 10px gap, 18px heading, 10px gap and parsed translator document.
The document owner must preserve explicit markup lines. English has an empty
translator document.

Every wrapped attribution or heading receives the current minimum width.
Each appended cell updates the aggregate minimum/preferred/maximum extent and
subtracts its corresponding measured height from the remaining height
constraints, clamped at zero. The component also returns centered local
origins for the named cells.

Links have a fixed 300x100px aggregate and a five-pixel inset. Their inner
stack is a 20px gap, a 290x30px Privacy Policy link, a 10px gap and a 290x30px
Terms of Service link. URLs are `pp.txt` and `tos.txt`. Static inspection of
the original JavaScript establishes external `window.open` behavior; this
component only recovers the descriptors and measurement, not activation.

## Verification

```sh
node --test tests/client/settings-credits-probe.test.mjs
node tools/client/recovery/settings-credits-probe.mjs --out <new-report-path>
```

The retained report has 54 exact original/candidate observations and zero
mismatches: three deterministic per-codepoint width factors, nine constraint
sets, and translator visibility false/true. It compares all measured stack
size ranges, cell identities, incoming constraints, remaining constraints,
links measurements and widths passed to the wrapped-text callbacks.

`tests/client/settings-credits-core.test.cpp` also passed strict native
compilation and AddressSanitizer/UndefinedBehaviorSanitizer execution. The
native test covers descriptor inventory, cell origins, callback constraints,
translator composition, fixed links dimensions and NaN constraint retention.
The earlier pre-formatting report remains retained as
`reports/client/settings-credits-stack-differential-2026-12-28.json`.

## Exclusions

Wrapped text dimensions are independently observed original dependencies;
the candidate does not approximate or replace UTF-8 wrapping. Translator
visibility is controlled in the probe while retaining the empty English
document. That covers branch composition, not a translated markup fixture.
The original constructor runs outside the natural Settings frame.

The result does not establish Credits rendering, link activation, scroll
dynamics, clipping, focus lifetime, browser font/pixel equality, screenshots,
natural Settings entry or server behavior. No shared runtime, CMake,
recovery-ledger or harness integration was added by this component. No Ready
action or gameplay entry is invoked.
