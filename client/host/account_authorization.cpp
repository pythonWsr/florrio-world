#include "core/account_authorization.hpp"
#include "host/linear_memory.hpp"

#include <cstdint>
#include <cstring>
#include <string_view>

#if defined(CLIENT_BROWSER_RUNTIME)
#include <emscripten/emscripten.h>
#define AUTHORIZATION_EXPORT(name) EMSCRIPTEN_KEEPALIVE
#else
#define AUTHORIZATION_EXPORT(name) __attribute__((export_name(name)))
#endif

namespace {

florr::client::core::AccountAuthorization authorization;

std::string_view input(std::uint32_t pointer, std::uint32_t length) noexcept {
  if (length == 0) return {};
  const auto bytes =
      florr::client::core::wasm_memory().region(pointer, length);
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

}  // namespace

extern "C" {

AUTHORIZATION_EXPORT("account_authorization_reset")
void account_authorization_reset() {
  authorization.reset();
}

AUTHORIZATION_EXPORT("account_authorization_begin")
std::uint32_t account_authorization_begin(std::uint32_t pointer,
                                          std::uint32_t length,
                                          std::uint32_t link_count) {
  return authorization.begin(input(pointer, length), link_count);
}

AUTHORIZATION_EXPORT("account_authorization_cancel")
std::uint32_t account_authorization_cancel(std::uint32_t generation) {
  return authorization.cancel(generation);
}

AUTHORIZATION_EXPORT("account_authorization_host_failed")
std::uint32_t account_authorization_host_failed(std::uint32_t generation) {
  return authorization.host_failed(generation);
}

AUTHORIZATION_EXPORT("account_authorization_policy_response")
std::uint32_t account_authorization_policy_response(
    std::uint32_t generation, std::uint32_t status,
    std::uint32_t valid_policy, std::uint32_t allow_guests,
    std::uint32_t rift) {
  return authorization.policy_response(
      generation, status, valid_policy != 0, allow_guests != 0, rift != 0);
}

AUTHORIZATION_EXPORT("account_authorization_storage_response")
std::uint32_t account_authorization_storage_response(
    std::uint32_t generation, std::uint32_t available,
    std::uint32_t pointer, std::uint32_t length) {
  if (generation != authorization.generation() ||
      authorization.phase() !=
          florr::client::core::AuthorizationPhase::storage_pending)
    return 0;
  return authorization.storage_response(
      generation, available != 0, input(pointer, length));
}

AUTHORIZATION_EXPORT("account_authorization_verification_response")
std::uint32_t account_authorization_verification_response(
    std::uint32_t generation, std::uint32_t status) {
  return authorization.verification_response(generation, status);
}

AUTHORIZATION_EXPORT("account_authorization_persistence_response")
std::uint32_t account_authorization_persistence_response(
    std::uint32_t generation, std::uint32_t saved) {
  return authorization.persistence_response(generation, saved != 0);
}

AUTHORIZATION_EXPORT("account_authorization_link_cleanup_response")
std::uint32_t account_authorization_link_cleanup_response(
    std::uint32_t generation, std::uint32_t removed) {
  return authorization.link_cleanup_response(generation, removed != 0);
}

AUTHORIZATION_EXPORT("account_authorization_use_guest")
std::uint32_t account_authorization_use_guest(std::uint32_t generation) {
  return authorization.use_guest(generation);
}

AUTHORIZATION_EXPORT("account_authorization_generation")
std::uint32_t account_authorization_generation() {
  return authorization.generation();
}

AUTHORIZATION_EXPORT("account_authorization_phase")
std::uint32_t account_authorization_phase() {
  return static_cast<std::uint32_t>(authorization.phase());
}

AUTHORIZATION_EXPORT("account_authorization_action")
std::uint32_t account_authorization_action() {
  return static_cast<std::uint32_t>(authorization.action());
}

AUTHORIZATION_EXPORT("account_authorization_error")
std::uint32_t account_authorization_error() {
  return static_cast<std::uint32_t>(authorization.error());
}

AUTHORIZATION_EXPORT("account_authorization_source")
std::uint32_t account_authorization_source() {
  return static_cast<std::uint32_t>(authorization.source());
}

AUTHORIZATION_EXPORT("account_authorization_storage")
std::uint32_t account_authorization_storage() {
  return static_cast<std::uint32_t>(authorization.storage());
}

AUTHORIZATION_EXPORT("account_authorization_allow_guests")
std::uint32_t account_authorization_allow_guests() {
  return authorization.allow_guests();
}

AUTHORIZATION_EXPORT("account_authorization_bearer_verified")
std::uint32_t account_authorization_bearer_verified() {
  return authorization.bearer_verified();
}

AUTHORIZATION_EXPORT("account_authorization_can_start_session")
std::uint32_t account_authorization_can_start_session() {
  return authorization.can_start_session();
}

AUTHORIZATION_EXPORT("account_authorization_profile_ready")
std::uint32_t account_authorization_profile_ready() {
  return authorization.profile_ready();
}

AUTHORIZATION_EXPORT("account_authorization_token_length")
std::uint32_t account_authorization_token_length() {
  return static_cast<std::uint32_t>(authorization.token().size());
}

AUTHORIZATION_EXPORT("account_authorization_token_copy")
std::uint32_t account_authorization_token_copy(std::uint32_t pointer,
                                              std::uint32_t capacity) {
  const auto token = authorization.token();
  if (capacity < token.size()) return 0;
  const auto output = florr::client::core::wasm_memory().region(
      pointer, token.size());
  if (!token.empty()) std::memcpy(output.data(), token.data(), token.size());
  return static_cast<std::uint32_t>(token.size());
}

}  // extern "C"
