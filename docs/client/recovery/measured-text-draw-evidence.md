# Measured Text Drawing

Date: 2026-12-30, Asia/Shanghai. Authority is the frozen
`reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
Evidence is local WABT inspection and original-Wasm execution, not REA Evidence.
No server implementation supplies semantics.

## Original Boundary

Whole function 401 is decompile lines 100235-100400 and WAT lines
11335-11871. An empty length-delimited string returns immediately. Otherwise
it saves Canvas and native drawing state, measures width, synchronizes the
affine, sets font, conditionally sets round join/cap, centers alignment,
sets font again, then writes line width, stroke color and fill color.
Positive outline draws stroke first; fill always follows.

Each draw independently synchronizes and asks function 915 for font bounds.
Thus a native, uncached host is invoked twice when outline is positive.
These calls occur after the style commands, not before them. A cached host
can service the second request without invoking JavaScript.

The x coordinate is float `padded_width * 0.5`, without an added zero.
Height is double `font * 1.4` narrowed to float, then halved in float.
The center is float `(top + bottom) * -0.5 + 0.0`, promoted to double
before adding the promoted half-height and narrowing once to float.
The different zero additions matter for signed zero. Original native
drawing state is restored before `beginPath` and Canvas restore.
The function does not choose a raster surface.

The shared high-level measured path in `ui/checkbox.cpp` now follows this
ordering, reusing `TextMeasurer` and `CanvasCommands`. The unmeasured API
keeps its caller-supplied fixed bounds and local left/top offsets.

## Text Command Termination

Whole original functions 1638/1639 write the text-command header and call
function 544. That writer scans the supplied length for the first NUL,
copies through that NUL and returns, or copies the entire length and appends
one NUL. Measurement still receives the complete length-delimited string.

`CanvasCommands::append_text_bytes` now emits only the prefix plus one NUL.
Previously it emitted bytes after the first NUL, corrupting subsequent
command boundaries. This is a bounded string-view operation using the
standard library, not a reimplementation of the original buffer allocator.
The core test checks NUL-prefixed and embedded-NUL text followed by a
second text command and a save command.

## Differential Execution

`tools/client/recovery/measured-text-draw-probe.mjs` adds exports only.
All code/data sections remain byte-identical. Whole original drawing,
width, font-bounds, string, color and command functions execute.
The declared width/bounds hosts record font/result bits and the exact
Canvas byte position of every invocation. Native bounds vary per call,
so an incorrectly reused stroke baseline is observable.

Each target passes 620 draws with zero mismatches:
`reports/client/measured-text-draw-differential-{native,sanitized,sdk}-v4-20261230.json`.
Coverage includes cache and native-bounds gates, primed width/bounds,
repeated draws, join/cap caching, pending affine, grayscale/tint colors,
outline branches, Unicode/long/NUL text and exceptional floats/widths.
Commands compare byte-for-byte except equivalent NaN float payloads;
measurement events compare in order. The first 178 original drawing-state
bytes restore exactly after each call.

The initial executable comparison found 255 differences in 620 draws.
Correcting bound-call ordering and signed-zero handling left eight NUL
cases, resolved by the command writer fix. Development reports remain
historical observations, not accepted results.

## Limits

This is not complete browser pixel equivalence, a raster-cache recovery or
an arbitrary native drawing-context reconstruction. The direct fixtures
declare an ordinary Canvas parent without the optional base-affine stage.
Constructors, dirty-marking callers, resource lifetimes and page owners
remain separate. The final focused regression passes TextDocument,
WrappedText, Settings dropdown and Account content drawing alongside both
new probes: `reports/client/petal-card-focused-probes-20261230-v5.log`.
