# Account Authorization

This is a candidate-owned authorization boundary for the homepage. It is not a
replacement for the frozen client and it does not add a browser display surface.

## Contract

`client/core/account_authorization.cpp` owns the authorization state, bearer
credential, request generation, policy result and action sequencing. Browser
code only performs the effects requested by the model:

- GET `/world/accounts/policy`;
- read the selected local or Rift session storage namespace;
- POST `/world/accounts/verify` for a main-server account token;
- persist a verified URL token;
- remove a URL token from history.

Responses carry the generation that initiated the request. A response from an
older generation is rejected before it can mutate state. Cancellation advances
the generation and aborts the browser request. Storage and URL failures become
explicit model failures instead of silently authorizing a document.

The C++ model reports `can_start_session` only after a verified bearer or an
explicit guest fallback allowed by policy. `profile_ready` is always false in
this slice. The server's profile command arrives through the later WebSocket
identity/session protocol; HTTP `204 /world/accounts/verify` does not contain
experience, inventory, equipment, map, tutorial, or home-widget state.

Rift policy is isolated. Its guest identity is read from the session namespace
(`world_rift_player_id`, matching the existing bootstrap proxy); main account
HTTP verification is not attempted. A session credential can therefore start a
Rift guest WebSocket without being reported as a verified main bearer.

## Browser Bridge

`client/host/account_authorization.mjs` is a thin effect runner around the
generated Emscripten exports. It does not mirror the model's phase or error
transitions. `fetch`, storage, URL and abort objects are injected for tests and
can be bound to the page host in a later homepage integration.

The exported C ABI uses typed queries rather than object offsets:

`account_authorization_reset`, `account_authorization_begin`,
`account_authorization_cancel`, `account_authorization_host_failed`,
`account_authorization_policy_response`,
`account_authorization_storage_response`,
`account_authorization_verification_response`,
`account_authorization_persistence_response`,
`account_authorization_link_cleanup_response`,
`account_authorization_use_guest`,
`account_authorization_generation`, `account_authorization_phase`,
`account_authorization_action`, `account_authorization_error`,
`account_authorization_source`, `account_authorization_storage`,
`account_authorization_allow_guests`, `account_authorization_bearer_verified`,
`account_authorization_can_start_session`,
`account_authorization_profile_ready`, `account_authorization_token_length`,
and `account_authorization_token_copy`.

## Verification

The pure Emscripten core program covers:

- linked-token verification and persistence/URL cleanup;
- stored-token verification and anonymous fallback;
- stale and cancelled response rejection;
- required-login, invalid token, policy failure and persistence failure;
- Rift session isolation;
- the invariant that HTTP authorization never sets `profile_ready`.

The ABI core program additionally verifies typed token copies and stale-event
rejection. Browser candidate tests inject policy/verify responses and storage
without loading `reference/`, `client.js`, or the frozen Wasm. The native
loopback test (`tests/client/account-authorization-http.test.mjs`) starts the
existing `world_host` on an owned ephemeral listener, reads
`/world/accounts/policy`, registers a temporary account, and checks both
accepted and rejected `/world/accounts/verify` responses. Its host passkey
origin is configured as `http://localhost`, matching the server's explicit
insecure-development-origin rule; the HTTP requests still use the dynamically
assigned loopback listener. This route check remains separate from profile
readiness: HTTP authorization carries no experience, inventory, equipment, map,
tutorial, or home-widget payload.

The project adapter is distinct from static original-client evidence:
`web/bootstrap.js` currently performs the production policy/token gate before
inserting the frozen `client.js`, while this model is an independent semantic
state boundary intended for candidate integration. No equivalence or full
homepage acceptance is claimed by this file.
