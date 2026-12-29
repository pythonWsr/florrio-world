# Home Toolbar Title Providers

## Scope And Identity

This slice recovers the toolbar title providers' translated source text and
cache ownership. It does not recover `f625` text-document construction/layout, render
the resulting titles, register production callbacks, or establish
frozen/candidate visual equivalence.

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Original Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Original JS: `reference/52618cae/client.js`, SHA-256
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Decompiled source: `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- WAT: `/private/tmp/florr-client-52618cae.wat`, SHA-256
  `0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.
- Artifact identity:
  `ev_873e21898434d1aabcfa36451edc8da2d76fa58079bd11b18f38a747a863d46c`.

The original function/table-slot identities are also recorded in
[the provider map](home-toolbar-provider-map.md). Decompiled source is the
primary reading aid. The original element section and WAT identify the
indirect providers. Key bytes below were independently read from active Wasm
data segments using the existing `dataSegments()` parser and the packed
string operands passed to `f386`. These addresses are source locators only;
candidate source has no original heap-address contract.

## Ordinary Providers

Eleven providers share the same chain:

1. Resolve a localization key through `f386` (`f_wn`, decompile 99457).
2. Translate it through `f383` (`f_tn`, decompile 99199), with no translation
   arguments.
3. Build a text document through `f625` (`f_bx`, decompile 140327).
4. Set the provider's one-time initialized flag and retain that object.

For example, Settings `f7669` (`f_zhk`, decompile 757959-758021) has an outer
initialized-byte check surrounding translation and `f625` construction.
Subsequent calls return the cached text document. The body has no selected
locale or catalog-version comparison. The recovered text layer therefore
does not automatically invalidate ordinary titles after catalog mutation or
locale selection. A newly constructed/reset cache models reconstruction of
the owning client state, not a newly invented per-locale cache.

| Slot | Entry | Function / Table Slot | Decompile Start | Key Address | Key Length | Exact Key |
| ---: | --- | --- | ---: | ---: | ---: | --- |
| 1 | Talent | `7748@115` | 761331 | 395852 | 15 | `UI/Talent/Title` |
| 2 | Inventory | `7701@122` | 760493 | 395813 | 18 | `UI/Inventory/Title` |
| 3 | Settings | `7669@127` | 757959 | 396005 | 17 | `UI/Settings/Title` |
| 4 | Account/Login | `7641@130` | 755665 | 396083 | 14 | `UI/Login/Title` |
| 5 | Achievements | `7609@133` | 754648 | 395983 | 21 | `UI/Achievements/Title` |
| 6 | Guild | `7578@136` | 753111 | 396258 | 14 | `UI/Guild/Title` |
| 7 | Mob Gallery | `7557@138` | 751312 | 395832 | 19 | `UI/MobGallery/Title` |
| 8 | Shop | `7519@142` | 747477 | 396053 | 13 | `UI/Shop/Title` |
| 9 | Changelog | `7471@147` | 743129 | 396154 | 18 | `UI/Changelog/Title` |
| 10 | Discord | `7429@151` | 739939 | 398666 | 17 | `UI/Social/Discord` |
| 11 | QQ | `7393@155` | 735658 | 415436 | 12 | `UI/Social/QQ` |

The candidate reuses `HomeToolbarDescriptor::title_key` rather than adding a
second runtime table. It uses `LocalizationCatalog::translate()` with empty
arguments, retaining that evaluator's selected-locale/English fallback,
template, markup, and error behavior. It does not use raw English labels or
expose a localization key as replacement display text when evaluation fails.

## Craft Strategy Ownership

Craft's `f7807` (`f_hnk`, table slot 109, decompile 762943-763100) is
different from the ordinary providers:

- It reads the currently selected strategy object.
- Only when that strategy's title is dirty does it clear the dirty flag,
  call that strategy's virtual title provider, and rebuild rich text.
- The callback returns actual title text, not a localization key to be
  reinterpreted by the toolbar.
- The rich-text result belongs to the strategy. Switching strategies selects
  the other strategy's cache; it is not one shared Craft-label cache.

The initial strategy's virtual title provider is `f7038` (`f_sjj`,
decompile 702978). It resolves and translates `UI/Craft/Title` (original data
address 395953, length 14). This is evidence for the initial strategy only.
Other strategy providers are not all recovered by this slice and must not
silently be replaced by the initial Craft title.

`CraftToolbarTitleStrategy` consequently owns its provider/context, dirty
flag, and cached `TranslationResult`. `resolve_craft_toolbar_title()` clears
dirty before calling the provider, matching the original ordering. The
provider receives the catalog/context only as typed dependencies and returns
actual text, including any rich markup. It is not assumed to return a key.
`initial_craft_toolbar_title_strategy()` explicitly selects the recovered
initial provider. A missing provider reports a candidate validation error
without substituting the initial title.

`HomeToolbarTitles::reset()` resets ordinary caches only. It does not mark
every external strategy dirty or erase its independently owned text.

## Candidate Boundary

Files:

- `client/ui/home_toolbar_titles.hpp/.cpp`
- `tests/client/home-toolbar-titles-core.test.cpp`

The resolver returns `const TranslationResult*` for a valid descriptor slot,
or null for an invalid slot. Ordinary cache hits and clean Craft strategy
hits do not translate or allocate new text. The candidate stores semantic
strings/results and invokes the existing localization evaluator; it neither
reads original object offsets nor rebuilds standard-library internals.

`TranslationResult::text` is the input to the document layer.
`f625` constructs a literal single line from typed text atoms; the separate
`f528` markup parser is not called by these title providers. Preserving
`<c>`, `<n/>`, and other characters in this resolver is intentional. This module does
not claim that returning that string through the existing simple title
callback is equivalent to the original rich-text renderer. The callback
adapter and the rest of root title rendering remain an integration boundary.

The text-only document construction, measurement and placement are now
recovered separately in [Text Documents](text-document-evidence.md), including
the providers' 16px font size and 0.12 outline ratio. This provider module
continues to own translated source strings only.

## Verification

The focused native and Emscripten/Node tests verify:

- Exact descriptor-to-key mapping and the Craft-only dynamic marker.
- All twelve title translations using embedded `en_US`, `zh_CN`, `ru_RU`,
  and `ja_JP` resources.
- Ordinary first-use caching across catalog edits, selected-locale changes,
  and translation-context changes.
- Explicit cache reconstruction resolving the newly selected catalog state.
- Per-strategy Craft cache ownership, dirty-before-callback ordering, and
  independent strategy switching.
- Actual dynamic text and rich markup without a second localization lookup.
- Explicit initial Craft title translation and dirty-driven locale changes.
- Invalid-slot handling and translation/provider failure preservation.

The native build uses `-std=c++20 -O2 -Wall -Wextra -Werror`. The Emscripten
build additionally uses `-fno-exceptions -fno-rtti`, `-sENVIRONMENT=node`,
`-sMODULARIZE=0`, `-sWASM_ASYNC_COMPILATION=0`, `-sEXIT_RUNTIME=1`, and
`-sFILESYSTEM=0`, followed by actual Node execution.

Both builds link the new module, `home_toolbar.cpp`, `navigation.cpp`, and
the existing localization/localization-format/localization-data,
content-key, and numeric-format implementations. No ABI, build runner,
production-client selection, or display surface is changed by this slice.
These are semantic tests and static-source evidence, not runtime execution
of the frozen title callbacks or visual differential validation.
