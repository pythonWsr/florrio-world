# Two-Artifact Client Packaging

Verified 2026-12-30, Asia/Shanghai. This accepts packaging and the listed
regressions, not complete homepage or original authorization equivalence.

`tools/client/recovery/bundle-browser-host.mjs` embeds the existing Ubuntu
Bold font, complete font license and three document icons in `client.mjs`.
Eight browser adapters are linked into that same generated Emscripten module.
The runtime client files are only `client.mjs` and `client.wasm`;
`index.html` is auxiliary page scaffolding. No separate adapter or resource
request is needed.

The browser asset adapter registers `Game`, weight 700, style normal, waits
for its font load before text/runtime/application startup and reuses readiness
across concurrent starts and restarts within one document. It retains the
original asset bytes and the complete license in a readable JS comment.
The build does not depend on original Wasm/JS, analysis files or server source.

Retained candidates:

- `build/client/home-embedded-assets-diagnostic-20261230-v1`
- `build/client/home-embedded-assets-release-20261230-v1`

Each manifest records 93 translation units, 1,125 dependencies, eight linked
adapters, five embedded source assets with hashes, `resourceCarrier:
client.mjs` and `clientArtifacts: [client.mjs, client.wasm]`. Full artifact
hashes and the preview command are recorded in `RECOVERY.md`.

Verification:

- Seven focused asset tests cover exact bytes/license, FontFace descriptors,
  load ordering, concurrency, document lifetime, independent documents and
  missing APIs/load failure.
- The retained candidates pass 133 browser semantic tests and 23 runner tests
  independently for each configuration.
- Offline natural Guest/resize passes at three viewports. The browser reports
  a loaded Game font and successful icon decoding at 32x32, 16x16 and 180x180.
- Settings passes four viewport/locale cases against the native test host.
  Native Guest/Hello/resume, real HTTP 401 rejection and HTTP/native isolation
  pass at three viewports.
- Changelog open/wheel/close/reopen/resize passes at three viewports.
- Isolated browser checks report no application errors, external requests,
  separate assets or scripts other than `client.mjs`. Screenshots were inspected.

Reports and logs use the prefix `reports/client/home-embedded-assets-`.
The preceding 151-program full semantic baseline is explicitly pre-packaging;
the 133-test browser group above verifies the changed packaging.
The subsequent complete run also passes 194 Node tests, 12 explicit legacy
skips and 152 Emscripten core programs:
`reports/client/home-account-controls-semantic-20261230-v1.log`.

Production remains frozen. Account modules remain outside the browser source
list, original OAuth startup/discovery remains incomplete, and no Ready or
live credential action was performed.
