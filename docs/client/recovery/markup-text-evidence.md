# Markup Text Evidence

This is an original-only evidence boundary, not a recovered candidate parser.
Artifact identities are the same as `wrapped-text-evidence.md`.

The probe exports original function 528 without changing code or data, supplies
a typed default style through original-only evidence memory, and reads the
resulting plain-text document. Functions 1779 and 1782 were also read in the
WABT decompile. The source table and exact Wasm dispatch were checked before
choosing tag fixtures.

Run:

```sh
node tools/client/recovery/markup-text-probe.mjs --out <new-report.json>
```

## Observed

Nineteen cases cover seven retained `UI/Language/Credits` values and twelve small
syntax fixtures.

- An empty input has no lines.
- Literal LF stays inside a text run. It is not an explicit document line break.
- `<n/>` creates a new line with minimum height 12. It does not scale this
  minimum to the inherited 16px text size.
- Leading `<n/>` creates the first line; trailing `<n/>` retains an empty final
  line. Consecutive tags retain empty intermediate lines.
- `<n />` also works and does not strip adjacent text whitespace.
- `<s val="1.5">` changes inherited 16px text to 24px until `</s>`.
- `<c val="#123456">` changes fill to RGB `[18, 52, 86]` until `</c>`.
- `&lt;` and `&gt;` decode to angle brackets. In the observed fixture,
  `&amp;`, `&quot;`, and `&#65;` remain literal.
- Comments and processing instructions disappear; surrounding equal-style runs
  merge through the existing original text-document operation.
- All seven retained translator strings contain only literal names and `<n/>`.
  The English translator string is empty.

## Static Inferences And Unknowns

The parser recognizes tags `n`, `s`, `c`, and `sym`. The retained string at the
three-letter dispatch is exactly `sym`; previous guesses of other tag names
were not evidence.

The `sym` output variant, complete attribute semantics, whitespace/name grammar,
malformed-input diagnostics, mismatched close tags, and all failure/partial
result paths are not validated here. No generic XML parser or guessed fallback
has been added. A scoped translator-only builder can be assessed separately
against the observed corpus without claiming complete markup recovery.

The translator corpus is read from the already extracted
`client/core/localization_data.cpp`; the observation report retains that file's
SHA-256. Its data identity is distinct from executing the original language
selection path. No browser frame, server operation or gameplay is exercised.
