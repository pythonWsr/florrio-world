# Settings Translator Credits

## Boundary

`make_settings_translation_credits` constructs the text-only document grammar
used by all seven distinct retained `UI/Language/Credits` values. It owns
standard-library strings and text lines and reuses the existing `TextDocument`
renderer. It is deliberately not a replacement general markup parser.

Supported input is literal text plus exact `<n/>`. Empty input has no lines;
literal LF stays in a run. A first literal line has minimum height zero.
Every `<n/>` appends a line with minimum height 12, including leading,
consecutive and trailing tags. Line alignment and run style are inherited
from typed options; the default outline ratio is `0.12f`.

Unsupported tags, tag variants and entities return `nullopt`. In particular
the original parser accepts more than this builder, including `<n />`,
color/size/symbol syntax, comments and entities. Those paths are not silently
ignored or claimed as recovered. A future localization value containing
unsupported syntax must be handled explicitly.

## Original Evidence

Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.

- Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JavaScript SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.

The unchanged original markup parser is function 528 (`f_it`, WABT decompile
126687). Original text renderer 612 and descriptor draw 401 provide the
independent rendering observations. Static analysis used the retained WABT
decompile and supplied `agent/client-analysis/index.py`; these are ordinary
artifact observations, not newly produced REA Evidence. The supplied library
plan was reviewed: this domain builder uses existing SDK containers/string
search and the recovered text renderer, not a substitute standard library,
SDL input algorithm, Skia path algorithm or zlib codec.

The seven retained values are empty, or translator names separated only by
`<n/>`. The original parser and TextDocument runtime probes independently
verify the resulting line/run/style snapshots and drawing, rather than
using candidate construction as expected output.

## Verification

```sh
node --test tests/client/settings-translation-credits-probe.test.mjs
node tools/client/recovery/settings-translation-credits-probe.mjs --out <new-report.json>
```

Native and Emscripten/Node each pass **1,570 cases with zero mismatches**.
The matrix combines all seven retained values and edge strings with fonts
-16/0/4/16/18, all three horizontal and four vertical modes, identity/affine
transforms and ten explicit unsupported inputs. It compares text ownership
snapshots, styles, extents and complete command bytes, without reordering or
normalizing the Canvas stream.

- Native report:
  `reports/client/settings-translation-credits-differential-2026-12-29.json`,
  SHA-256 `92acb70d53f887dc577fc3bb38b6a0b0a3cbc58ae4d0266e3a1b847ef554b773`.
- SDK report:
  `reports/client/settings-translation-credits-emscripten-differential-verified-2026-12-29.json`,
  SHA-256 `7475825a9beed4c111144ad7ea20cb6e65c471ebbf1c8029e47970cbd8540aa2`.

The earlier SDK report without `-verified-` is retained as failed evidence:
it exposed incorrect shared TextDocument draw ordering. The shared renderer
fix and its separate 48-draw command-byte differential are documented in
`text-document-evidence.md`; the failed report is not acceptance evidence.

Core ownership/style/unsupported tests pass strict compilation and
ASan/UBSan execution after the final renderer refinement. This does not
establish browser font metrics, pixels, translated full Credits-owner
integration, scroll input, legal-link actions, or complete homepage behavior.
