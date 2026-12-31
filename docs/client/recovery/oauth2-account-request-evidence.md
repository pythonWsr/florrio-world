# Stored Account Command 92

Date: 2026-12-30. This restores an application-command writer and its existing
identity-operation composition. It is not stored-account startup or complete
original authorization.

Authority: `reference/52618cae/client.wasm`, SHA-256
`049ab99c570f9209b7b4ebfdd3f772c05751bebf1ab0fb78618e40c376262f42`.
Evidence is local WABT inspection and original-Wasm execution, not REA Evidence.
No current-server source supplies semantics.

## Original Boundary

Function 2347, decompile lines 396264-396440, selects the native identity
operation. Its existing submission latch and branch priority remain owned by
`net::IdentityOperation`: selected Passkey first, then stored-account command
92, otherwise initialization command 27. Pending OAuth login can follow a
non-Passkey primary action as command 24 only when the active owner is present.
Repeated submission does not enqueue another action.

For command 92, lines 396368-396408 and WAT lines 1050740-1050904 confirm:

1. Copy the stored account's first three strings and retained double.
2. Emit byte 92, followed by the three C-string prefixes in owner order.
3. Emit the retained double's eight raw little-endian bytes.
4. Enqueue the owned message as reliable and increment its uint32 sequence.

The first string is the provider, evidenced separately by exact `passkey`
comparisons. The meanings of the other two strings and scalar remain opaque.
The writer must not normalize the scalar. The stored-data loader and server
command-28 ingress have their own normalization boundary; it is not part of
command-92 serialization.

Whole constructor 2496 (decompile lines 446140-446239) supplies the original
test owner. Its two later string/resource fields are not transmitted by this
command. The candidate exposes only the four transmitted values in
`net::OAuth2AccountRequest`. `PacketWriter` supplies bounded string/byte writes;
no original object layout, pointer bridge or replacement standard library is
introduced.

## Verification

The observer adds exports only for whole original functions 2496, 2249, 415
and 2347. All original code and data remain byte-identical. The lazy
stored-account owner is explicitly marked initialized so this fixture never
executes a stored record or its opaque integrity dependency.

Each native, ASan/UBSan and pinned Emscripten report passes
**148 cases with zero mismatches**:
`reports/client/oauth2-account-request-differential-{native,sanitized,sdk}-20261230-v1.json`.
It compares exact application bytes, primary/follow-up ordering, reliable
flags, uint32 sequence wrap and the retained submission latch. Inputs include
empty, long, UTF-8 and NUL-containing strings; signed zero, subnormal, normal,
infinite, quiet-NaN and signaling-NaN scalar bit patterns. Scalar bits are
installed after original construction to avoid JS/Wasm number coercion
changing a test payload.

Independent native sanitizer and pinned SDK core programs pass every bounded
capacity with sentinels, raw scalar preservation and branch priority.
The focused Node original comparison also passes.

The source enters the explicit browser list but is not connected to the live
application until original stored-account ownership/startup is recovered.
Release linking can remove it. No real credentials, provider requests,
allocation-failure equivalence, physical framing, server acceptance or complete
authorization is asserted.

```sh
node --test tests/client/oauth2-account-request-probe.test.mjs
node tools/client/recovery/oauth2-account-request-probe.mjs \
  /private/tmp/oauth2-account-request-new-sdk.json --emscripten
```
