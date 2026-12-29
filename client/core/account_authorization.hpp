#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace florr::client::core {

enum class AuthorizationPhase : std::uint8_t {
  idle,
  policy_pending,
  storage_pending,
  verification_pending,
  persistence_pending,
  link_cleanup_pending,
  anonymous_available,
  verified,
  login_required,
  failed,
  cancelled,
};

enum class AuthorizationAction : std::uint8_t {
  none,
  fetch_policy,
  read_storage,
  verify_token,
  persist_token,
  remove_link,
};

enum class AuthorizationError : std::uint8_t {
  none,
  invalid_link,
  policy_unavailable,
  policy_invalid,
  invalid_token,
  verification_unavailable,
  storage_unavailable,
  link_cleanup_failed,
  host_unavailable,
};

enum class AuthorizationSource : std::uint8_t { none, link, storage };
enum class AuthorizationStorage : std::uint8_t { local, session };

class AccountAuthorization {
 public:
  std::uint32_t begin(std::string_view link_token,
                      std::uint32_t link_count);
  void reset();
  bool cancel(std::uint32_t generation);
  bool host_failed(std::uint32_t generation);
  bool policy_response(std::uint32_t generation, unsigned status,
                       bool valid_policy, bool allow_guests, bool rift);
  bool storage_response(std::uint32_t generation, bool available,
                        std::string_view token);
  bool verification_response(std::uint32_t generation, unsigned status);
  bool persistence_response(std::uint32_t generation, bool saved);
  bool link_cleanup_response(std::uint32_t generation, bool removed);
  bool use_guest(std::uint32_t generation);

  std::uint32_t generation() const noexcept { return generation_; }
  AuthorizationPhase phase() const noexcept { return phase_; }
  AuthorizationAction action() const noexcept;
  AuthorizationError error() const noexcept { return error_; }
  AuthorizationSource source() const noexcept { return source_; }
  AuthorizationStorage storage() const noexcept { return storage_; }
  bool allow_guests() const noexcept { return allow_guests_; }
  bool bearer_verified() const noexcept { return bearer_verified_; }
  bool can_start_session() const noexcept;
  // HTTP authorization has no authority over the server's profile command.
  bool profile_ready() const noexcept { return false; }
  std::string_view token() const noexcept { return token_; }

 private:
  bool accepts(std::uint32_t generation,
               AuthorizationPhase expected) const noexcept;
  void advance();
  void clear() noexcept;
  void fail(AuthorizationError error) noexcept;
  void require_login(AuthorizationError error) noexcept;

  std::string token_;
  std::uint32_t generation_{};
  AuthorizationPhase phase_{AuthorizationPhase::idle};
  AuthorizationError error_{AuthorizationError::none};
  AuthorizationSource source_{AuthorizationSource::none};
  AuthorizationStorage storage_{AuthorizationStorage::local};
  bool has_link_{};
  bool valid_link_{};
  bool allow_guests_{};
  bool bearer_verified_{};
  bool read_storage_after_cleanup_{};
};

bool valid_account_token(std::string_view token) noexcept;

}  // namespace florr::client::core
