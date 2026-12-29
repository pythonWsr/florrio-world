#include "core/account_authorization.hpp"

#include <limits>

namespace florr::client::core {

bool valid_account_token(std::string_view token) noexcept {
  if (token.size() != 64) return false;
  for (const unsigned char byte : token) {
    if (!((byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'f')))
      return false;
  }
  return true;
}

void AccountAuthorization::advance() {
  if (generation_ == std::numeric_limits<std::uint32_t>::max())
    __builtin_trap();
  ++generation_;
}

void AccountAuthorization::clear() noexcept {
  token_.clear();
  phase_ = AuthorizationPhase::idle;
  error_ = AuthorizationError::none;
  source_ = AuthorizationSource::none;
  storage_ = AuthorizationStorage::local;
  has_link_ = false;
  valid_link_ = false;
  allow_guests_ = false;
  bearer_verified_ = false;
  read_storage_after_cleanup_ = false;
}

std::uint32_t AccountAuthorization::begin(std::string_view link_token,
                                        std::uint32_t link_count) {
  advance();
  clear();
  has_link_ = link_count != 0;
  valid_link_ = link_count == 1 && valid_account_token(link_token);
  if (valid_link_) token_.assign(link_token);
  phase_ = AuthorizationPhase::policy_pending;
  return generation_;
}

void AccountAuthorization::reset() {
  advance();
  clear();
}

bool AccountAuthorization::accepts(
    std::uint32_t generation, AuthorizationPhase expected) const noexcept {
  return generation == generation_ && phase_ == expected;
}

void AccountAuthorization::fail(AuthorizationError error) noexcept {
  token_.clear();
  source_ = AuthorizationSource::none;
  bearer_verified_ = false;
  error_ = error;
  phase_ = AuthorizationPhase::failed;
}

void AccountAuthorization::require_login(
    AuthorizationError error) noexcept {
  fail(error);
  phase_ = AuthorizationPhase::login_required;
}

bool AccountAuthorization::cancel(std::uint32_t generation) {
  if (generation != generation_ || phase_ == AuthorizationPhase::idle ||
      phase_ == AuthorizationPhase::cancelled)
    return false;
  advance();
  clear();
  phase_ = AuthorizationPhase::cancelled;
  return true;
}

bool AccountAuthorization::host_failed(std::uint32_t generation) {
  if (generation != generation_ ||
      action() == AuthorizationAction::none)
    return false;
  fail(AuthorizationError::host_unavailable);
  return true;
}

bool AccountAuthorization::policy_response(
    std::uint32_t generation, unsigned status, bool valid_policy,
    bool allow_guests, bool rift) {
  if (!accepts(generation, AuthorizationPhase::policy_pending)) return false;
  if (status != 200) {
    fail(AuthorizationError::policy_unavailable);
    return true;
  }
  if (!valid_policy) {
    fail(AuthorizationError::policy_invalid);
    return true;
  }
  allow_guests_ = allow_guests;
  storage_ = rift ? AuthorizationStorage::session
                  : AuthorizationStorage::local;
  if (rift) {
    token_.clear();
    if (has_link_) {
      read_storage_after_cleanup_ = true;
      phase_ = AuthorizationPhase::link_cleanup_pending;
    } else {
      phase_ = AuthorizationPhase::storage_pending;
    }
  } else if (has_link_) {
    if (!valid_link_) {
      fail(AuthorizationError::invalid_link);
    } else {
      source_ = AuthorizationSource::link;
      phase_ = AuthorizationPhase::verification_pending;
    }
  } else {
    phase_ = AuthorizationPhase::storage_pending;
  }
  return true;
}

bool AccountAuthorization::storage_response(
    std::uint32_t generation, bool available, std::string_view token) {
  if (!accepts(generation, AuthorizationPhase::storage_pending)) return false;
  if (!available) {
    if (allow_guests_) {
      phase_ = AuthorizationPhase::anonymous_available;
    } else {
      require_login(AuthorizationError::storage_unavailable);
    }
    return true;
  }
  if (token.empty()) {
    if (allow_guests_) {
      phase_ = AuthorizationPhase::anonymous_available;
    } else {
      require_login(AuthorizationError::none);
    }
  } else if (!valid_account_token(token)) {
    require_login(AuthorizationError::invalid_token);
  } else {
    token_.assign(token);
    source_ = AuthorizationSource::storage;
    // Rift guests are intentionally isolated and have no account HTTP route.
    phase_ = storage_ == AuthorizationStorage::session
                 ? AuthorizationPhase::anonymous_available
                 : AuthorizationPhase::verification_pending;
  }
  return true;
}

bool AccountAuthorization::verification_response(
    std::uint32_t generation, unsigned status) {
  if (!accepts(generation, AuthorizationPhase::verification_pending))
    return false;
  if (status == 401) {
    require_login(AuthorizationError::invalid_token);
  } else if (status != 204) {
    fail(AuthorizationError::verification_unavailable);
  } else {
    bearer_verified_ = true;
    phase_ = source_ == AuthorizationSource::link
                 ? AuthorizationPhase::persistence_pending
                 : AuthorizationPhase::verified;
  }
  return true;
}

bool AccountAuthorization::persistence_response(
    std::uint32_t generation, bool saved) {
  if (!accepts(generation, AuthorizationPhase::persistence_pending))
    return false;
  if (!saved) {
    fail(AuthorizationError::storage_unavailable);
  } else {
    phase_ = AuthorizationPhase::link_cleanup_pending;
  }
  return true;
}

bool AccountAuthorization::link_cleanup_response(
    std::uint32_t generation, bool removed) {
  if (!accepts(generation, AuthorizationPhase::link_cleanup_pending))
    return false;
  if (!removed) {
    fail(AuthorizationError::link_cleanup_failed);
  } else {
    phase_ = read_storage_after_cleanup_
                 ? AuthorizationPhase::storage_pending
                 : AuthorizationPhase::verified;
    read_storage_after_cleanup_ = false;
  }
  return true;
}

bool AccountAuthorization::use_guest(std::uint32_t generation) {
  if (!accepts(generation, AuthorizationPhase::login_required) ||
      !allow_guests_)
    return false;
  advance();
  token_.clear();
  source_ = AuthorizationSource::none;
  bearer_verified_ = false;
  error_ = AuthorizationError::none;
  phase_ = AuthorizationPhase::anonymous_available;
  return true;
}

AuthorizationAction AccountAuthorization::action() const noexcept {
  switch (phase_) {
    case AuthorizationPhase::policy_pending:
      return AuthorizationAction::fetch_policy;
    case AuthorizationPhase::storage_pending:
      return AuthorizationAction::read_storage;
    case AuthorizationPhase::verification_pending:
      return AuthorizationAction::verify_token;
    case AuthorizationPhase::persistence_pending:
      return AuthorizationAction::persist_token;
    case AuthorizationPhase::link_cleanup_pending:
      return AuthorizationAction::remove_link;
    default:
      return AuthorizationAction::none;
  }
}

bool AccountAuthorization::can_start_session() const noexcept {
  return phase_ == AuthorizationPhase::anonymous_available ||
         phase_ == AuthorizationPhase::verified;
}

}  // namespace florr::client::core
