# Original Browser Probe

This is an original-only browser harness for the frozen build
`52618caec8c835bda88ce34c17aa6214ef3f7f84`. It loads the archived original
`client.js`, `client.wasm` and `Ubuntu-B.ttf` in a minimal audited host. It
does not load the project server, candidate Wasm, or a second client UI.

## Reproduce

All probe output directories must be new:

```sh
node tools/client/recovery/browser-original.mjs \
  --out build/client/browser-derived-settings-native-drained \
  --frames 230 --scenario settings-adjacent-reopen \
  --network derived-discovery --server-input profile-initialize-derived \
  --cache native-drained
```

The settings-chain verifier decodes the captured client-to-server bytes with
the existing versioned recording codec and command parser:

```sh
node tools/client/recovery/browser-settings.mjs \
  --sample build/client/browser-derived-settings-native-drained \
  --out build/client/browser-settings-native-drained-chain-2
```

Only the first command needs browser launch approval. The harness closes its
browser, HTTP server and WebSocket fixture in nested `finally` blocks.

## Controlled Environment

The browser is fresh Chrome `159.0.8154.113`, headless software rendering,
1280x720, DPR 1, `en-US`, UTC. The host fixes logical frame time, Date,
performance time, `Event.timeStamp`, entropy and timer/rAF delivery. Input is
sent through Playwright mouse and keyboard entry points; the resulting
`isTrusted` values are recorded and must remain true.

The original Wasm import surface is wrapped only to record arguments, exact
typed returns and read-only canvas command buffers. Canvas RGBA, screenshots,
text draws, local-storage effects, requests, socket events, and pending
callbacks are retained. Sensitive storage values are redacted by key and
length. No native memory is written by the harness.

The `native` cache mode leaves native IndexedDB completion order uncontrolled.
`unavailable` exposes the browser capability as unavailable and is a separate
environment domain, not an equivalent native-cache sample. `native-drained`
uses the real fresh `emscripten_filesystem` v1 database and `FILES` readonly
gets. It records native open, upgrade, get, success and transaction events,
then waits for native requests and transactions to settle between logical
input/frame boundaries. It does not replace results or defer the original
callbacks; active-transaction semantics remain native. Other database operations,
nonempty cache results or pending work fail closed.

## Network Modes

`blocked` rejects every external request. `controlled-failure` allows only the
exact discovery GET and delivers Chromium's real blocked-by-client failure.
`derived-discovery` returns one labelled JSON object matching the original
f3453 parser contract:

```json
{"servers":{"us":{"id":"recovery","ipv4":"127.0.0.1:<owned-port>/"}}}
```

The endpoint is intentionally an endpoint-string parser-domain fixture, not a
production IPv4 sample. The unmodified original appends `:443`, so the native
browser connects to the exclusively owned loopback URL
`ws://127.0.0.1:<owned-port>/:443`. The WebSocket server records the real
Upgrade request and headers.

`server-input initialize-derived` sends the labelled minimal command 90
initialization response. `profile-initialize-derived` sends that response
followed by the labelled minimal command 72 version-12 profile blob. These
messages are synthetic parser-domain inputs, encoded with the existing
`tools/recording/protocol.py` codec for interoperability only. They are not
production responses, recordings, or project-server output.

## Settings Chain

`settings-adjacent-reopen` drives real coordinates through the original
settings panel:

- Hide other petals: on, then off.
- Equip drops: off, then on.
- Receive squad invites: off, then on.
- Blank adjacent click.
- Escape input, reopen, and a press-drag-release that leaves the checkbox.

The 230-frame original run
`build/client/browser-derived-settings-native-drained/` is verified by
`build/client/browser-settings-native-drained-chain-2/report.json`. The profile response
naturally yields `accountData=1`, `profileReady=1` and
`settingsInitialized=1`; no memory setter or direct callback invocation is
used.

The six settings requests are:

| Frame | Sequence | Logical field | Raw encoded tag | Value |
| ---: | ---: | ---: | ---: | ---: |
| 48 | 3 | 11 (Hide other petals) | 10 | 1 |
| 68 | 4 | 11 (Hide other petals) | 10 | 0 |
| 88 | 5 | 3 (Equip drops) | 2 | 0 |
| 108 | 6 | 3 (Equip drops) | 2 | 1 |
| 128 | 7 | 8 (Receive squad invites) | 9 | 0 |
| 148 | 8 | 8 (Receive squad invites) | 9 | 1 |

The verifier rejects a changed field, sequence, byte, trusted-input bit,
profile-ready byte, duplicate/reordered request, or any request during the
blank, Escape/reopen, or drag-out intervals. The original screenshots
`frame-190.png`, `frame-205.png` and `frame-225.png` are the close/reopen/open
checkpoints. Text draw commands are not used as a visibility assertion because
the original can draw hidden or offscreen layers.
The read-only `mainPanel` and `settingsAlphaBits` checkpoints additionally verify
the original f680 interaction gate: page 1 and float32 alpha at least 0.9.
At frame 190 page 0 has alpha about 0.12816; frame 205 has returned to page 1
with alpha about 0.95487. Neither checkpoint is synthesized by a setter.

## Stability

The exact O/O comparator is in `browser-stability.mjs`. It compares typed
observations, requests, socket messages and upgrades, diagnostics, frame
steps, captures and every RGBA byte. The `settings-local` scenario with
`controlled-failure` has separate native-drained and unavailable-cache fixture
identities. Each baseline contains three fresh strict runs:

```sh
node tools/client/recovery/browser-stability.mjs \
  --sample build/client/browser-native-drained-o1 \
  --sample build/client/browser-native-drained-o2 \
  --sample build/client/browser-native-drained-o3 \
  --out build/client/browser-native-drained-baseline
```

`build/client/browser-native-drained-baseline/manifest.json` and
`build/client/browser-cache-unavailable-baseline/manifest.json` both report
`stable`, including exact requests, steps, captures and RGBA. Their observation
SHA-256 values are respectively
`019ead1251471c622a06e4b80ba1be3e740837bc35ebcb262b5fcc5fead5e596` and
`6695ae442d3dd68ac0b0e14f8085f9b42bc57eefef723b58cfa757d2bb9f51bc`.
All runs retain the original pixel SHA-256
`14e19ca6478e0abce08788210aecd63e5d4905ba652e0d8f80802107e349b627`.

The earlier uncontrolled-native
`build/client/browser-settings-local-baseline/manifest.json` remains an
**unstable counterexample**, not a passing baseline. The first O1/O2 difference
is `$.state.events[24431].kind` (`raf-fire` versus `xhr-native-event`).
Native IDB get completion moves the fifth XHR between logical frames 98, 99
and 101, even though the pixels agree. No event, frame or ordering difference
is normalized away to produce the stable results above.

Derived-discovery runs use dynamic native ports and Chromium-generated
`Sec-WebSocket-Key` headers, so they are evidence runs, not exact O/O baseline
inputs. The comparator excludes only the real-time startup poll count.

## Boundary

This harness establishes original-browser input, state, serialization,
storage, native request and canvas evidence for the declared fixtures. It does
not claim candidate equivalence, production login/map behavior, a full account
profile, server-side projection semantics, or a visual E/V grade. The
candidate side remains blocked wherever a corresponding original response,
rendering or service contract has not been independently reconstructed.
