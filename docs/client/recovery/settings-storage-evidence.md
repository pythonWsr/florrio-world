# Settings Storage Evidence

This is a bounded original-body observation of Realm, Quality and Language
startup and changed-selection reactions. It does not claim complete Settings
browser or live reconnect acceptance.

## Identity And Method

- Build: `52618caec8c835bda88ce34c17aa6214ef3f7f84`.
- Wasm SHA-256:
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- JavaScript SHA-256:
  `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef`.
- Probe: `tools/client/recovery/settings-storage-probe.mjs`.
- Test: `tests/client/settings-storage-probe.test.mjs`.
- Report:
  `reports/client/settings-storage-original-2026-12-29/report.json`.
- Report SHA-256:
  `e7b132e1c18cca09725d03210ab7bfe18b141557459524b87e283b7150e12eda`.

The fixture checks all 7,572 original function-body hashes and preserves
non-code/non-export sections. It retains the original constructor regions and
appends three exact frame instruction regions with the original frame locals,
stack allocation and epilogue. These are analysis-only functions:

| Reaction | Original frame region | Instruction SHA-256 |
| --- | --- | --- |
| Realm | `0x3bc050..0x3bc142` | `ad9213ab4c394ed8df8f171a2cd29b64f5bd9dc4d62148221a9640e197acbe18` |
| Quality | `0x3bcbc0..0x3bccf3` | `d528c407061d6c06ec5c3a83ab69d83d827c9eaf26b0a3744613644c3302268a` |
| Language | `0x3bccf3..0x3bcda8` | `89ef37a37f89547ff5ec190b1358786ddf589a3d3d824e03b967e944047e8f76` |

The browser host storage and timer imports are declared fixtures. Storage uses
the original glue's empty-value-as-absent behavior, and timer callbacks are
delivered through the original exported timeout handler. Import exceptions
are declared injected failures. No original function body is replaced.

## Startup

Five retained cases observe missing values, two recognized saved profiles,
unknown/malformed values, and empty stored strings.

- Missing or empty values produce Automatic Realm, High Quality, Automatic
  Language, active `en_US`, scale 1 and no pending save.
- `vultr-miami` / Quality 0 / `zh_CN` select indices 1 / 0 / 2.
- `vultr-frankfurt` / Quality 1 / `ja_JP` select indices 2 / 1 / 6.
- Unrecognized Realm/Language remain Automatic; Language emits its original
  diagnostic and falls back to `en_US`.
- Invalid saved settings are not normalized to a presumed valid Quality.
  The retained `not-base64` example yields Quality 158 and scale
  `-1.9181981486278615e+26`. This records original behavior; it is not a
  recommendation to accept arbitrary UI indices.

Local preferences are distinct from server checkbox-profile settings. Quality
is part of `florrio_settings`, not a checkbox-profile field.

## Realm Reaction

The frame first compares selected with its previous selection. An unchanged
selection is a no-op. For a changed selection it:

1. Records the new previous selection.
2. Writes the option payload to `florrio_realm`.
3. Compares that payload with the currently chosen Realm.
4. Only if different, updates Realm/nonempty state, clears a forced-server
   override, requests discovery/reconnection and calls connection preparation.

Automatic writes an empty string; it does not delete `florrio_realm`. A changed
index whose payload already matches the current Realm writes the preference but
preserves the override and does not request a reconnect.

The observed offline preparation places the Realm into the pending connection
destination. Static continuation in original frame f1925 starts at instruction
529 (`0x19dda1`): an explicit request bypasses destination equality checks;
the continuation increments connection generation, clears the request,
snapshots the destinations, destroys an existing active owner and reconstructs
the connection/world owner. Thus the Settings reaction prepares work that the
next frame performs; it does not itself observe an open socket or accepted
Hello.

## Quality Reaction

The reaction compares the low byte of selected with local Quality. On change it
updates that byte immediately. If a save is not already dirty, it marks dirty
and schedules `setTimeout(0)`; further changes share that pending timer.

The original timer callback clears dirty before serialization and writes the
latest Quality, scale and local favorites under `florrio_settings`. In the
default local favorites fixture, Quality 1 and scale 1 serialize to
`AQAAgD8BAA==`; Quality 2 serializes to `AgAAgD8BAA==`. Reloading the latter
through the original initializer restores Quality 2 and scale 1. The fixture
does not replace the original codec.

## Language Reaction

The frame reads the cached `florrio_lang` preference. A nonempty selected code
is written only when different. Automatic deletes the key only if a value is
present; a missing value is not negatively cached and may be read again.

The retained sequence `en_US`, `en_US`, `zh_CN`, Automatic, Automatic writes,
does nothing, writes, deletes, then performs a missing read. Active language
remains the initialized `en_US` throughout and no language-host update or reload
is invoked by this region. The original active-language initializer has four
direct callers, each behind its initialization guard; changing this dropdown
does not clear that guard in the retained reaction. This establishes the
bounded no-immediate-reload result, not every external localization pathway.

## Failure Behavior

When storage is unavailable at its capability check, local cached settings still
change and Quality's timer still completes, without host get/set/delete calls.

Injected get, set and delete exceptions escape the unchanged regions. Realm's
previous selection has already changed when its storage write throws, while
the pending connection destination has not. Quality's timer has already cleared
dirty when its write throws. Language delete failure leaves the host value
present. The probe records these partial states without trying to continue a
natural browser frame after a failure.

## Limits And Verification

No natural browser scheduling, screenshots, socket reconnect/Hello acceptance,
server account operation, Ready activation or gameplay entry is exercised.
Original addresses and function identities are confined to analysis tooling
and this evidence; candidate code must use typed local preferences and named
connection transitions.

```sh
node --test tests/client/settings-storage-probe.test.mjs \
  tests/client/settings-dropdown-probe.test.mjs \
  tests/client/settings-content-probe.test.mjs \
  tests/client/settings-outer-probe.test.mjs
node tools/client/recovery/settings-storage-probe.mjs --out /tmp/new-settings-storage.json
```

The four focused regressions passed on December 29, 2026.
