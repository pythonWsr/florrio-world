# Browser Runtime Validation

This records the December 28, 2026 (UTC+08:00) candidate-only verification.
The homepage remains incomplete and production startup still selects the
original client. No original Wasm function was executed by these tests.

## Candidate Suite

`npm run test:client-semantic` passed 37 Node tests and all 73 independently
compiled Emscripten core programs after the toolbar fade-rate and activation
corrections. It built diagnostic/release standalone and browser candidates.
The browser artifacts below were preserved from that same run under
`build/client/home-ui-20261228-1937/`.

| Configuration | Artifact | Bytes | SHA-256 |
| --- | --- | ---: | --- |
| diagnostic | `client.wasm` | 13877305 | `73802b1e446903c45d7720507c38fcd7402db0aa44dd7cc1a849418a34357737` |
| diagnostic | `client.mjs` | 151076 | `c97ed5b920b5cb3dd7c7a105eb4ae92b6f41ee41cc27a269efa1511748bd3bbe` |
| release | `client.wasm` | 1335705 | `1003cdca32b2c26c66a259ecb85e48ce8718a36e3e453b6af1d815878aad94d3` |
| release | `client.mjs` | 32243 | `af4400ea6cc546402cecc5415795b359876b61e61d728af9bf727650448fb75a` |

Both manifests are `florr.client-browser-candidate/1`, with
`homepageComplete: false`, `productionSelected: false`, generated Emscripten
constructors, `_malloc`/`_free`, shared heap views and no metadata adaptation.
Their build-driver SHA-256 is
`dd1cb17bc89014e08c57d47be8623efb5864bf1a418145cc03ce6f7eb94e3cde`.
The manifests retain the compiler lock, complete client input hashes and
compiler dependency paths.

## Real Browser

The fixture `tools/client/recovery/browser-runtime-check.mjs` passed in Chrome
159 on desktop (1280 by 900, DPR 1) and iPhone-14 emulation (390 by 844, DPR 3,
five touch points), for both configurations. Mobile emulation is not an iOS
Safari or physical-device result.

Each of the four reports contains:

- 26 available generated Module functions and shared 256 MiB heap views;
- all twelve toolbar title keys, social URLs, page/group/category values,
  shortcut assignments and dynamic-title metadata;
- stale pointer-generation rejection, independent enabled-key activation,
  page-zero selection preservation, shortcut page toggles and reset;
- exact 16 ms opening alpha `0.19282744824886322`, outer-gate hold and closing
  alpha `0.15564502775669098`;
- 80 text-width cases and eight font-bound cases using the local Game font;
- zero fixture failures, exceptions and stderr, with no visible DOM canvas,
  body text or control elements, and only loopback resource URLs.

Reports and identities are retained in
`reports/local/client/home-ui-20261228-1937-browser/`, including four JSON
reports, `identities.json`, and a passing `summary.json` with the request log.
The private text measurement surface was OffscreenCanvas in every check.
The unattached HTML-canvas fallback is covered only by Node mocks.

## Reproduction

Use fresh output directories:

```sh
npm run test:client-semantic
npm run client:build -- --config diagnostic --runtime browser --out build/client/home-runtime-diagnostic
npm run client:build -- --config release --runtime browser --out build/client/home-runtime-release
node tools/client/recovery/browser-runtime-check.mjs --diagnostic build/client/home-runtime-diagnostic --release build/client/home-runtime-release --out reports/local/client/home-runtime-browser
```

The last command prints a loopback fixture URL. Visit the same fixture tab
with `configuration=diagnostic` and `configuration=release` under each
`device=desktop` and `device=mobile` query. Set desktop or mobile emulation
before navigation. A `hold=1` query defers execution until
`startClientRuntimeCheck()` is invoked after the viewport is ready. The server
records one result per combination and closes after all four reports, or
fails after its four-minute timeout. The fixture creates no homepage UI.

## Remaining Acceptance

These results establish exported subsystem contracts, not DOM-key routing,
pointer hit registration, a rendered toolbar, actual social-window commands,
resource/network startup, natural page interactions, exact homepage pixels or
complete animation equivalence. Root construction, widget/title/icon providers,
remaining tooltip/notification animation and every page renderer still need
recovery before the candidate can replace the original client.
