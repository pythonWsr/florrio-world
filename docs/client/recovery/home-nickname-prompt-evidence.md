# Home Nickname Prompt Evidence

## Status And Identity

`HomeNicknamePrompt` is an owned C++20 scene component. Its natural measurement,
declared drawing commands, nickname validity, and typed native-input placement
match 49 controlled original scenes. This is not complete homepage or browser
input acceptance.

- Original Wasm: `reference/52618cae/client.wasm`,
  SHA-256 `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Original JavaScript: `reference/52618cae/client.js`,
  SHA-256 `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Original observation:
  `reports/client/home-nickname-prompt-20261229-complete/report.json`,
  SHA-256 `e8cacccf84ff120ce89b07eb2f573ab87790342ff3a01be05291b9421629abc0`.
- Candidate differential:
  `reports/client/home-nickname-scene-20261229/report.json`,
  SHA-256 `5696c4425141cf2e38321b5b23055cb9132a439fc3ae7f5de4ea613e2155cea5`.

REA tools were not exposed in this session. The source evidence is the
repository's Wasm instruction/flow index, retained WABT 1.0.41 WAT and decompile,
and the actual original-Wasm controlled probe. No REA Evidence ID is claimed.
The retained decompile SHA-256 is
`1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`;
the WAT SHA-256 is
`0361364933d2619569c106bb68c18b1e54d78359f4edbe75440b8b362d1535f5`.

## Source Boundary

Original function numbers are offline evidence locators only:

- `f2004`/`f2005`: invalidation and natural stack measurement.
- `f3664`: layout traversal, validity, submit gating, button, arrow and labels.
- `f1999`: error label visibility, including the ordered deadline comparison.
- `f2053`, `f2317`, `f2313`, `f418`: native input wrapper, inset, placement and host.
- `f463`: editor polling, changed-value adoption, byte clipping and writeback.
- `f2234`/`f2238`: parent title-stack measurement and drawing.

The original probe appends unchanged constructor/character-set initialization
slices and exports original routines. It verifies every original function body
hash and all non-function/export/code section hashes remain unchanged. Its
virtual non-Apple desktop host records native-input operations but does not
claim DOM, focus, IME, mobile keyboard or touch observations.

Runtime implementation uses `std::string`, `TextDocument`, the existing button,
rectangle, text and arrow-path components, and the recovered nickname validator.
It contains no original heap addresses or emulated object layout. Explicit
native and Emscripten test source lists are isolated from browser build options.

## Observed Layout

With the declared codepoint-count times half-font-size metric:

- Natural size is `565 x 186.00001525878906`; all six size-range components
  retain the original float32 values. Fixed-content constraints do not change it.
- The input row allocates `50 + 355 + 15 + 145` pixels. The visible OK button is
  independently measured from its outlined label plus 50 pixels; it is
  `89.5 x 50` in this metric, not the full 145-pixel allocation.
- The title is font 20, followed by gap 2, the 50-pixel row, gap 4, four font-14
  rules, gap 4, and a font-14 error row. The empty error still reserves height.
- Input fill is `(238,238,238)`, with a black 5-pixel rectangular border.
  The button has 6-pixel border and radius; valid face is `(90,159,219)`,
  invalid face `(119,119,119)`.
- A gray invalid button still registers and displays hover/press feedback.
  Validity gates submission, not interaction registration.
- The arrow's two original geometries use the existing Ready arrow paths.

The title/rule/button labels come from `UI/Title/Name/*`. Rule arguments are
`3,13,"_-"`, `3`, and `"_-";` input text is neither lowercased nor normalized for
display. The error string is supplied by the parent after translation and
deadline filtering; editing a nickname does not clear it.

## Native Input And Submission

The typed sink receives framebuffer coordinates and does not own DOM lifetime.
At identity the inner native rectangle is `(55,35,345,40)`, with font 32,
padding 7.68, black text, start alignment, and `maxLength=13`. The original
host converts framebuffer units to CSS units. The original editor additionally
limits UTF-8 to 13 bytes at a valid boundary and writes the clipped value back.
`set_input` deliberately preserves the host-supplied raw value.

Original input and button wrappers pass enabled/interactive as constant true
when drawn, not `stage == nickname`. The native-input routine additionally
masks enabled against the global interactive clipping region. An exiting
nickname row may remain visible and interactive during its visual transition.

The scene returns only current-generation mouse-release or completed-touch
activation for a valid nickname. The parent owns the retry latch, account
owner, reliable queue, Ready request and browser input lifecycle. Original
submission records time and the pending latch before queueing opcode 2 plus
the raw nickname and NUL, then applies the passkey predicate before requesting
Ready. No Enter submission shortcut was established.

Error text is visible when retained presence is true and `!(age > 10000)`.
Exactly 10000 and NaN remain visible; expiry does not clear stored presence or
the stored error string.

## Verification And Remaining Gaps

Run:

```sh
node --test tests/client/home-nickname-prompt-probe.test.mjs
node tools/client/recovery/home-nickname-scene-probe.mjs --out <new-report.json>
```

The 49 cases compare all size bits, normalized ordered text and button drawing,
input rectangles and styles, both arrow geometries/styles/transforms, native
rectangle/font/padding/limit/enabled, and validity. They cover 36 ordinary
nickname/error observations, three changed DOM-value polls, recreation after
removal, six valid/invalid hover/down/stale-generation fixtures, and three
positive uniform transforms. Core tests separately cover owned values, explicit
focus intent, valid mouse activation, invalid-release rejection, disabled
registration, scaled placement, and idempotent path cleanup.

Still unaccepted: prompt and button child clip edges, nonuniform/rotated native
placement, actual browser font metrics, focus/blur acceptance, IME, mobile
keyboard, touch, parent transitions, live account authorization and reliable
submission. The native-input lifecycle and complete homepage must be accepted
through the parent browser integration, not inferred from this scene probe.
