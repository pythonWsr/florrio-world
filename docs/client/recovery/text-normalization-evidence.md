# Text Normalization

Date: 2026-12-30. This is library/consumer evidence, not complete homepage
or Inventory acceptance. All observations below use local WABT/Node tools,
not REA Evidence. No server implementation supplies semantics.

## Authority And Reuse

Original `reference/52618cae/client.wasm` SHA-256:
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
Original normalization function 760 starts at decompilation line 154895
and absolute WAT line 203753.

`client/core/text_normalization.*` calls unchanged vendored utf8proc v2.2.0,
commit `97ef668b312b96382714dbb8eaac4affce0816e6`, Unicode 11.0.0.
The C API consumes a bounded UTF-8 byte range; a native RAII owner releases
its returned allocation. It does not interpret client objects or reproduce
the original heap layout. The original option set is `0x342e`:
STABLE, COMPAT, COMPOSE, IGNORE, CASEFOLD, LUMP and STRIPMARK.

The five original static arrays match the vendored arrays byte-for-byte.
All 1,114,112 property records also match through the semantic property
projection. The reproducible table report is
`reports/client/text-normalization-tables-reproducible-v1-20261230.json`;
the tool is `tools/client/recovery/utf8proc-tables-probe.mjs`.
Its static-data comparison executes no original function.
This supports this particular library selection; it does not identify every
library/version in the frozen client.

## Execution Checks

Whole unchanged original function 760 is compared against the wrapper in
native, native ASan/UBSan and pinned Emscripten execution. Each report
contains 1,191,776 comparisons: 1,112,064 scalar inputs and 79,712 sequence
inputs, including malformed encodings and embedded NUL bytes.
All three have zero mismatches:

`reports/client/text-normalization-differential-{native,sanitized,sdk}-v1-20261230.json`.

The upstream C implementation's sizing pass forms unused NULL-relative
pointers. Only that C translation unit disables pointer-overflow
instrumentation in the sanitizer probe. Address and other undefined-behavior
checks remain enabled; the C++ wrapper retains full address/undefined checks.
The source is not patched to replace upstream behavior.

```sh
node --test tests/client/text-normalization-probe.test.mjs
```

## Localization Fallback

Original function 383, decompilation lines 99199-99334, retries English
whenever the selected locale renders an empty result, including after a
rendering error. Nonempty partial results do not retry. Diagnostics survive
the retry. `client/core/localization.cpp` now follows this distinction.

Core regressions include pt-BR petal type 94, whose Common name falls back
to Fragment and Unique name to Mjolnir (with the original diaeresis).
The original emits its bad-argument warning before successful fallback.
The Inventory sort/search probes capture original stderr explicitly; other
Account probes retain their strict unexpected-import behavior.

Both the localization and normalization core programs pass native
ASan/UBSan and pinned Emscripten execution. Full consumer/page behavior
remains separate from these library and text checks.
