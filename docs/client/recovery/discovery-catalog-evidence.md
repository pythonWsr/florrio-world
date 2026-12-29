# Discovery Catalog Evidence

This restores the row-data boundary of frozen `f3453` / `f_vbe`, not the
complete discovery request or region-selection flow. It does not fetch a URL,
validate an address, select a region, create a socket, or authorize an account.

## Source Identity

- Frozen Wasm: `reference/52618cae/client.wasm`, SHA-256
  `049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
- Local decompilation: `/private/tmp/florr-client-52618cae.dcmp`, SHA-256
  `1fa5fa249deb9553ff9ce99ed30207a1ae9332ecb70bfeaa90ddb6ff83ebc62e`.
- Entire `f_vbe` body: decompilation lines 517062-517246; helpers `f904` /
  `f_uha` (`id` lookup), `f579` / `f_hv` (named field lookup), and `f1413` /
  `f_jbb` (four-string row append) corroborate the field types and row layout.

These are static observations from the operator-provided artifact, not an
observation of production network behavior.

## Recovered Branches

`parseDiscoveryCatalog(response)` in `client/host/discovery_catalog.mjs` accepts
an already-decoded JSON value. Callers can use `JSON.parse(text)` or
`Response.json()` before this boundary; syntax errors belong to that decoder.
The function returns `null` for a nonobject root, a missing `servers` field, or
a nonobject `servers` value. Arrays are not objects for this contract.

For a valid `servers` object, the original callback receives a nonnull vector
even if it contains no rows. The restored boundary returns a frozen array:

| Input branch | Result |
| --- | --- |
| Empty `servers` object | Empty array |
| Region value is not an object | Skip that region only |
| `id` missing or not a string | Skip that region only |
| `ipv4` missing or not a string | Skip that region only |
| `ipv6` is a string | Copy it |
| `ipv6` missing or not a string | Use the empty string |
| Required strings are empty | Retain the row |
| Additional fields | Ignore them |

Each retained row is `{ id, ipv4, ipv6, region }`; `region` is the literal
object key, not a normalized or validated region code. Strings are not parsed
as IP addresses or converted into URLs. Only own JSON fields and own enumerable
region entries are considered, so prototype-inherited values do not become
servers. Frozen row values are independent of the input objects.

## Ordering Limit

The original first copies the `servers` hash map with `f495` / `f_bs`, then
walks occupied physical slots. Its output is not established to preserve JSON
insertion order or lexical region order. The restored structured-API traversal
uses `Object.entries`; its row membership and field data are recovered, but
exact original vector ordering is unresolved and is not claimed equivalent.
Callers must not interpret this array order as region preference.

## Validation

```sh
node --test tests/client/discovery-catalog.test.mjs
```

Focused cases cover invalid root/container types, the `null` versus empty-array
distinction, partial row skipping, optional IPv6, empty and Unicode strings,
literal special object keys, inherited fields, immutable copied rows, and no
input mutation. They compare multirow catalogs by region rather than asserting
an unproved original iteration order.

All `8/8` focused cases passed on December 28, 2026. The combined run with both
full subsystem browser candidates' socket cases passed `10/10`; retained
candidate paths and hashes are recorded in `socket-host-evidence.md`. Parser
source SHA-256:
`98f023ffc778454b4071db7b98c1549b1efc96679afd603f8217be6e06dcb529`.

Original logging messages, callback lifetime, transport errors, request
construction, hash-container implementation, and region selection remain outside
this parser boundary.
