#pragma once

#include "net/passkey_request.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace florr::client::core {

enum class PasskeyMode : std::uint8_t {
  idle,
  sign_in,
  link,
};

struct PasskeyProfile {
  bool fresh{};
  bool account_present{};
  bool suppresses_prompt{};
  std::string account_handle;
  std::string permanent_nickname;
  std::string localized_guest_name;
};

struct PasskeyEnvironment {
  bool browser_supports_passkeys{};
  PasskeyProfile profile;
};

struct PasskeyGetRequest {
  std::uint32_t request_id{};
  std::vector<std::byte> challenge;
};

struct PasskeyCreateRequest {
  std::uint32_t request_id{};
  std::vector<std::byte> challenge;
  std::string account_handle;
  std::string name;
  std::string display_name;
};

struct PasskeyRequestChallenge {};
struct PasskeySubmitRegistration {
  net::PasskeyRegistration registration;
};
struct PasskeySubmitAssertion {
  net::PasskeyAssertion assertion;
};
struct PasskeyResetIdentitySubmission {};
struct PasskeyResetTransientLogin {};
struct PasskeyPreventSilentAccess {};
struct PasskeyClearExternalLoginAndProfile {};
struct PasskeyRefreshOwner {};
struct PasskeyCurrentUserDetails {
  std::string user_handle;
  std::string name;
  std::string display_name;
};
struct PasskeyUnknownCredential {
  std::vector<std::byte> credential_id;
};

using PasskeyEffect =
    std::variant<PasskeyGetRequest, PasskeyCreateRequest,
                 PasskeyRequestChallenge, PasskeySubmitRegistration,
                 PasskeySubmitAssertion, PasskeyResetIdentitySubmission,
                 PasskeyResetTransientLogin, PasskeyPreventSilentAccess,
                 PasskeyClearExternalLoginAndProfile, PasskeyRefreshOwner,
                 PasskeyCurrentUserDetails, PasskeyUnknownCredential>;
using PasskeyEffects = std::vector<PasskeyEffect>;

struct PasskeyOwner {
  std::uint32_t generation{};
  std::vector<std::byte> challenge;
  bool challenge_requested{true};
};

struct PasskeyResetHost {
  void* context{};
  void (*prevent_silent_access)(void* context){};
  bool (*current_owner_submitted)(void* context) noexcept{};
};

// Application-level authorization survives physical socket reconnections.
// The caller continues to own the logical identity's submitted latch.
class PasskeyAuthorization {
 public:
  void replace_owner(std::uint32_t generation);
  void remove_owner() noexcept;
  bool select_sign_in() noexcept;
  PasskeyEffects begin_link(const PasskeyEnvironment& environment);
  PasskeyEffects advance(const PasskeyEnvironment& environment);
  PasskeyEffects install_challenge(std::span<const std::byte> challenge,
                                   const PasskeyEnvironment& environment);
  PasskeyEffects complete_get(
      std::uint32_t request_id,
      std::optional<net::PasskeyAssertion> assertion);
  PasskeyEffects complete_create(
      std::uint32_t request_id,
      std::optional<net::PasskeyRegistration> registration);
  PasskeyEffects reset(bool current_owner_submitted);
  PasskeyEffects reset(const PasskeyResetHost& host);
  PasskeyEffects profile_installed(const PasskeyProfile& profile,
                                   bool browser_supports_passkeys);
  PasskeyEffects credential_unknown(
      std::span<const std::byte> credential_id,
      bool browser_supports_passkeys);

  // Only the recovered mode mutation of the opaque server branch is named.
  void clear_sign_in_selection() noexcept;
  [[nodiscard]] PasskeyMode mode() const noexcept { return mode_; }
  [[nodiscard]] bool operation_in_flight() const noexcept {
    return operation_in_flight_;
  }
  [[nodiscard]] const std::optional<PasskeyOwner>& owner() const noexcept {
    return owner_;
  }
  [[nodiscard]] const std::optional<net::PasskeyAssertion>& retained_assertion()
      const noexcept {
    return retained_assertion_;
  }
  [[nodiscard]] std::size_t pending_get_count() const noexcept {
    return pending_get_.size();
  }
  [[nodiscard]] std::size_t pending_create_count() const noexcept {
    return pending_create_.size();
  }

 private:
  PasskeyEffects finish_get(
      std::uint32_t generation,
      std::optional<net::PasskeyAssertion> assertion);
  PasskeyEffects finish_create(
      std::uint32_t generation,
      std::optional<net::PasskeyRegistration> registration);

  PasskeyMode mode_{};
  bool operation_in_flight_{};
  std::optional<PasskeyOwner> owner_;
  std::optional<net::PasskeyAssertion> retained_assertion_;
  std::unordered_map<std::uint32_t, std::uint32_t> pending_get_;
  std::unordered_map<std::uint32_t, std::uint32_t> pending_create_;
  std::uint32_t next_get_request_id_{1};
  std::uint32_t next_create_request_id_{1};
};

}  // namespace florr::client::core
