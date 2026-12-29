#include "core/account_authorization.hpp"

#include <cassert>
#include <string>

namespace {

using florr::client::core::AccountAuthorization;
using florr::client::core::AuthorizationAction;
using florr::client::core::AuthorizationError;
using florr::client::core::AuthorizationPhase;
using florr::client::core::AuthorizationSource;

std::string token(char value = 'a') { return std::string(64, value); }

void linked_token_requires_verification_and_profile() {
  AccountAuthorization model;
  const auto generation = model.begin(token(), 1);
  assert(model.phase() == AuthorizationPhase::policy_pending);
  assert(model.action() == AuthorizationAction::fetch_policy);
  assert(model.policy_response(generation, 200, true, true, false));
  assert(model.phase() == AuthorizationPhase::verification_pending);
  assert(model.source() == AuthorizationSource::link);
  assert(model.verification_response(generation, 204));
  assert(model.phase() == AuthorizationPhase::persistence_pending);
  assert(model.bearer_verified());
  assert(!model.profile_ready());
  assert(model.persistence_response(generation, true));
  assert(model.phase() == AuthorizationPhase::link_cleanup_pending);
  assert(model.link_cleanup_response(generation, true));
  assert(model.phase() == AuthorizationPhase::verified);
  assert(model.can_start_session());
  assert(!model.profile_ready());
}

void stored_token_and_guest_fallback() {
  AccountAuthorization model;
  const auto generation = model.begin({}, 0);
  assert(model.policy_response(generation, 200, true, true, false));
  assert(model.storage_response(generation, true, token('b')));
  assert(model.verification_response(generation, 204));
  assert(model.phase() == AuthorizationPhase::verified);
  assert(model.token() == token('b'));

  const auto second = model.begin({}, 0);
  assert(model.policy_response(second, 200, true, true, false));
  assert(model.storage_response(second, true, {}));
  assert(model.phase() == AuthorizationPhase::anonymous_available);
  assert(model.can_start_session());
}

void stale_and_cancelled_callbacks_are_rejected() {
  AccountAuthorization model;
  const auto first = model.begin({}, 0);
  const auto second = model.begin({}, 0);
  assert(first != second);
  assert(!model.policy_response(first, 200, true, true, false));
  assert(model.cancel(second));
  assert(model.phase() == AuthorizationPhase::cancelled);
  assert(!model.policy_response(second, 200, true, true, false));
  assert(!model.cancel(second));
}

void required_login_and_failures_are_distinct() {
  AccountAuthorization model;
  auto generation = model.begin({}, 0);
  assert(model.policy_response(generation, 200, true, false, false));
  assert(model.storage_response(generation, true, {}));
  assert(model.phase() == AuthorizationPhase::login_required);
  assert(!model.can_start_session());
  assert(model.use_guest(generation) == false);
  assert(model.error() == AuthorizationError::none);

  generation = model.begin(token('c'), 2);
  assert(model.policy_response(generation, 200, true, true, false));
  assert(model.phase() == AuthorizationPhase::failed);
  assert(model.error() == AuthorizationError::invalid_link);
  assert(!model.can_start_session());

  generation = model.begin(token('d'), 1);
  assert(model.policy_response(generation, 500, true, true, false));
  assert(model.phase() == AuthorizationPhase::failed);
  assert(model.error() == AuthorizationError::policy_unavailable);
}

void rejected_and_expired_credentials_do_not_reach_session() {
  AccountAuthorization model;
  auto generation = model.begin({}, 0);
  assert(model.policy_response(generation, 200, true, true, false));
  assert(model.storage_response(generation, true, token()));
  assert(model.verification_response(generation, 401));
  assert(model.phase() == AuthorizationPhase::login_required);
  assert(model.token().empty());
  assert(!model.can_start_session());
  assert(model.use_guest(generation));
  assert(model.generation() != generation);
  assert(!model.verification_response(generation, 204));
  assert(model.can_start_session());
  assert(!model.bearer_verified());
  assert(model.token().empty());

  generation = model.begin(token(), 1);
  assert(model.policy_response(generation, 200, true, true, false));
  assert(model.verification_response(generation, 204));
  assert(model.persistence_response(generation, false));
  assert(model.phase() == AuthorizationPhase::failed);
  assert(model.error() == AuthorizationError::storage_unavailable);
  assert(!model.can_start_session());
  assert(!model.bearer_verified());
  assert(model.token().empty());
}

void rift_does_not_accept_main_account_links() {
  AccountAuthorization model;
  const auto generation = model.begin(token(), 1);
  assert(model.policy_response(generation, 200, true, true, true));
  assert(model.phase() == AuthorizationPhase::link_cleanup_pending);
  assert(model.token().empty());
  assert(model.link_cleanup_response(generation, true));
  assert(model.storage_response(generation, true, token('e')));
  assert(model.phase() == AuthorizationPhase::anonymous_available);
  assert(model.can_start_session());
  assert(!model.bearer_verified());
  assert(model.token() == token('e'));
  assert(!model.profile_ready());
}

}  // namespace

int main() {
  linked_token_requires_verification_and_profile();
  stored_token_and_guest_fallback();
  stale_and_cancelled_callbacks_are_rejected();
  required_login_and_failures_are_distinct();
  rejected_and_expired_credentials_do_not_reach_session();
  rift_does_not_accept_main_account_links();
}
