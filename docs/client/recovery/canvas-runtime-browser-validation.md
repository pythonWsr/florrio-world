# Canvas Runtime Browser Validation

This is subsystem evidence, not homepage acceptance. The fixture does not select
a production candidate, display the frozen application, add an application
overlay, connect authorization, or enter a game.

## Reproduce

Use a browser candidate produced by the recovery build:

```sh
node tools/client/recovery/canvas-runtime-browser-check.mjs \
  --directory build/client/home-canvas-20261228-pass1/release \
  --out reports/client/home-canvas-20261228-pass1/release-browser-final

node tools/client/recovery/canvas-runtime-browser-check.mjs \
  --directory build/client/home-canvas-20261228-pass1/diagnostic \
  --out reports/client/home-canvas-20261228-pass1/diagnostic-browser-final
```

`--out` must not already exist. The tool verifies all four build artifact lengths
and SHA-256 identities before serving an isolated loopback fixture. It uses the
project's `launchBrowser` helper, `WORLD_BROWSER` override, same-origin request
allowlist, blocked service workers, and restrictive CSP. Browser contexts, the
browser, and the loopback server are closed, including on failure.

The only visible element is a test canvas. A hidden auxiliary canvas tests
resource IDs, and a hidden native reference canvas supplies the pixel oracle.
The reference is connected to the document so both contexts inherit the same
language-dependent fallback fonts. The original consumer and bridge are not
modified for this test.

## Checked Behavior

- Normal generated Emscripten initialization occurs once. All text/image inputs
  use caller-owned `_malloc` allocations, semantic APIs, and `_free`.
- A nonzero absolute command pointer is consumed using the complete `HEAPU8`,
  with fractional float32 coordinates and decoded UTF-8 text.
- Opcode 53 binds the existing DOM canvas, with original alpha and
  `willReadFrequently` options.
- `flushCommands()` returns the consumed length and clears bytes without
  discarding live surface/image IDs or the owned command storage.
- Released surface/image handles are reused; retained resources remain distinct.
- Opcode 71 uses a real embedded SVG Blob and native `Image`, not an image mock.
  Its asynchronous completion first invokes `flushPending`, consuming a real
  pending rectangle, then `imageLoaded(handle, 13, 17)`.
- Opcode 72 revokes each Blob URL once and prevents callbacks from two images
  released immediately after their commands are consumed.
- Both initial and callback-triggered canvas RGBA match direct native Canvas 2D
  byte-for-byte. Nonblank pixels, rendered text pixels, a known solid pixel,
  responsive framing, and zero horizontal overflow are checked.
- Only the two deliberately revoked Blob URLs may produce Chrome's exact
  `Failed to load resource: net::ERR_FILE_NOT_FOUND` diagnostic. These are
  retained separately as `expectedCancellationErrors`, checked by exact URL and
  bounded count. Any other console error, page exception, or off-fixture request
  fails the check.

The test does not require an image-drawing ABI. It does not establish application
startup, native image callback consumers, homepage composition, homepage
interaction, frame animation parity, or account authorization.

## Recorded Result

Recorded on December 28, 2026 with Google Chrome `159.0.8154.113` and driver SHA-256
`768467d51cb0add7c5087e8054f41b5052084e890739e8da4cfd63ace4831e9a`.

| Configuration | Desktop 1280x900, DPR 1 | Mobile 390x844, DPR 3 |
| --- | --- | --- |
| release | passed | passed |
| diagnostic | passed | passed |

Each run consumed 75 initial command bytes and 29 bytes from the asynchronous
image's `flushPending` callback. Observed command pointers were nonzero and
different across configurations; these are observations only, not source
constants. Surface handles were `1, 2, 2`; image handles were `1, 2, 1`.
Each run created and revoked three image URLs. Cleanup left zero pending command
bytes and no attached keyboard handler.

All four runs produced these intrinsic 320x180 RGBA identities:

| Phase | SHA-256 | Nontransparent Pixels | Text Pixels | Mismatched Bytes |
| --- | --- | ---: | ---: | ---: |
| initial | `b32dfac937de97c3de5ac0c1afeb3a626640af2e1a8a89b5f95c33877fbc997b` | 4551 | 456 | 0 |
| image callback flush | `c690983c7a7f4de9b9e9d9c778cd1a10cf26c42bf8fe68f924c3ffbdaad80129` | 6087 | 456 | 0 |

The known solid pixel was `[23, 127, 251, 255]`. Desktop framing was
`(320, 270, 640, 360)` CSS pixels; mobile framing was
`(16, 321.3125, 358, 201.375)` CSS pixels. Both viewport screenshots were visually
inspected and were nonblank, unclipped, and without overlays.

Reports and screenshots:

- `reports/client/home-canvas-20261228-pass1/release-browser-final/report.json`
- `reports/client/home-canvas-20261228-pass1/release-browser-final/desktop-viewport.png`
- `reports/client/home-canvas-20261228-pass1/release-browser-final/mobile-viewport.png`
- `reports/client/home-canvas-20261228-pass1/diagnostic-browser-final/report.json`
- `reports/client/home-canvas-20261228-pass1/diagnostic-browser-final/desktop-viewport.png`
- `reports/client/home-canvas-20261228-pass1/diagnostic-browser-final/mobile-viewport.png`

Each output directory also contains per-device JSON and canvas-only screenshots.
The reports retain the manifest, driver, original-consumer, and four build
artifact identities. Both configurations used the same consumer module SHA-256
`4c482b440df0d60c4b006c9595881bc17c856746c326e268f00f9e0f5636ce4e`
and bridge SHA-256
`2cc4e62f6b9dec17d55f8bf94cbc1a69a257fc38c82146b5b2384de91d29d082`.
