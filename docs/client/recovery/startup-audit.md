# Project Startup Audit

This is a bounded audit of the integration around archived client build
`52618caec8c835bda88ce34c17aa6214ef3f7f84`, not an A-class client acceptance.
The report result deliberately remains
`bounded-startup-audit-not-client-accepted`. No production code, archived
client bytes, native visual behavior, or project policy is changed by this
audit.

## Reproduce

From the repository root:

```sh
node tools/client/recovery/startup-audit.mjs --out /private/tmp/florr-startup-audit-new
node tools/client/recovery/startup-audit.mjs --verify /private/tmp/florr-startup-audit-new/audit.json
node --test tests/client/startup-audit.test.mjs
```

The output directory must not already exist. The checked-in snapshot is
`reports/client-recovery/startup-audit-20261227/audit.json`; verify it with:

```sh
node tools/client/recovery/startup-audit.mjs --verify reports/client-recovery/startup-audit-20261227/audit.json
```

Verification rederives the complete report, rather than trusting its own
hash list. It rejects missing, duplicate or altered records and changes in
audited sources, the audit driver, its local Wasm reader dependency, Acorn,
or Node/V8/platform identity. A deliberate environment or source change
requires a newly generated, reviewed snapshot, not an edited old report.
Neither generation nor tests read `goals/`.

`client:inventory` generates a new copy of this audit in its own output
directory and binds it through `identity.integration.evidence`. Coverage
verification rederives it; this does not add an original obligation,
promote the host discovery gap, or count as a candidate comparison.

## Independent Text Check

The archive JS identity is pinned before parsing:

| Artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| Original JS | 133694 | `bb8c221a1c41953eb40351d2a4ee8b8eaffdba5e81a8b8c5528d0b80a40852ef` |
| Derived JS | 133742 | `309c7de63084c5b55673f1fd20ec6b609db4122d1af3f4162b389f4afde76580` |
| Original Wasm | 10085026 | `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42` |

The auditor does not reuse the production replacement specification.
Acorn independently finds the HTTP bridge declaration, WebSocket selector
`4612512`, and hostname selector `4625081` in the original JS. It replaces
only the three expression ranges, then compares the entire resulting byte
sequence with `adaptClient()` and validates both the live adaptation
record and `docs/client-adaptations.json`.

| Change | Original anchor UTF-8 offset | Expression replacement |
| --- | ---: | --- |
| HTTP discovery | 27324 | `y(h)` to `window.__worldLocal.http(y(h))` |
| WebSocket URL | 38864 | `y(a)` to `window.__worldLocal.socket(y(a))` |
| Startup hostname | 48319 | `location.hostname` to `"localhost"` |

This establishes the exact text derivative and record completeness for
this frozen archive. It does not establish that the whole project host
is network-only. That label is valid only for the three JS text changes.

## Startup And Host Inventory

The report records source hashes and all syntactic functions, calls,
imports and member writes for these eight direct integration files:

- `tools/client/adapt.mjs`
- `tools/client/serve.mjs`
- `tools/client/resources.mjs`
- `tools/client/cdn-fallback.mjs`
- `tools/client/verify.mjs`
- `web/bootstrap.js`
- `web/catalog.js`
- `web/local.js`

Every AST item includes an owner, character range, UTF-8 byte range,
line/column and range hash. Calls inside inactive bodies remain listed.
The inventory does not resolve aliases, callback scheduling, guard
feasibility, transitive imports, or all policy states.

Actual calls to `createResources()`, `resourceBody()` and `renderPage()`
confirm that the static route serves original JS, the adapted route
serves the independently checked derivative, and the Wasm response bytes
still match the archive. The adapted home page injects `catalog.js`,
`local.js`, then `bootstrap.js`. The static mode omits the first two.
The shell's server-guide insertion is not an original-client UI feature.

Static source findings, not natural-browser observations:

- The host verifies the reference before selecting static or adapted
  client resources.
- Bootstrap reads account policy and optional account-token state before
  dynamically inserting the client script.
- A catalog policy installs `runtime.instantiateWasm`.
- `installSocialUiFilter` has no direct call in the current local source.
  This is not a proof that every possible alias is unreachable.
- `installSuperCraftChatToggle()` is directly called and includes canvas,
  event-routing and chat-buffer behavior.
- Local lifecycle hooks include description/asset allocation, vtable and
  heap writes, the Skip flag, passive Mimic widget state, and chat filtering.

These are project integration behaviors beyond URL mapping.
`web/index.html` calls both separate client files unmodified in a source
comment. That statement must be scoped to archived/static file identity;
it does not describe project-derived JS or runtime-prepared Wasm. The
audit records the discrepancy without changing the production comment.

## Bounded Catalog Observation

The auditor executes the real `web/catalog.js` transformer in a VM with
this explicit neutral policy:

```json
{
  "catalog": {
    "schema": "world.content-catalog/1",
    "clientBuild": "52618caec8c835bda88ce34c17aa6214ef3f7f84",
    "petals": [],
    "mobs": []
  }
}
```

Fetch returns only the hash-checked local original Wasm. The driver
intercepts instantiation and returns a fake instance with memory and a
table. It separately compiles the prepared bytes to check structural
validity. It does not instantiate or execute original Wasm functions,
constructors, or the later catalog initialization hook.

Observed under that policy:

- Prepared bytes: 10085196, SHA-256
  `d64d9f7b104a3282df6d287a3f4f094dc0ccf88b21bac83ac62d76aeae6b518f`.
- Changed sections: function `3`, table `4`, export `7`, and code `10`.
- Changed original function bodies: `423`, `490`, `7000`, `7002`.
- Appended functions: `7934`, `7935`; body count changes from 7572 to 7574.
- Table maximum changes from 18302 to 20350, without changing its minimum.
- Added function exports: `__catalog_attribute_1` and `__catalog_attribute_2`.

Section and function-body identities are retained in the report. This
shows project artifact mutation even with an empty catalog, not original
behavior, semantic equivalence, or natural browser reachability.

## Remaining Boundary

This audit is useful A1 evidence but does not finish A. It is not a full
semantic audit of every host write or override, a natural-entry browser
run, or an exhaustive account/CDN/network policy observation. The later
native initialization and catalog table/heap application remain
unexecuted here. No server implementation, server-generated catalog
values, or candidate outputs are used to generate original expectations.
