#include "core/passkey_authorization.hpp"

#include <algorithm>
#include <utility>

namespace florr::client::core {

void PasskeyAuthorization::replace_owner(std::uint32_t generation) {
  owner_ = PasskeyOwner{generation, {}, true};
  if (mode_ == PasskeyMode::link) mode_ = PasskeyMode::idle;
}

void PasskeyAuthorization::remove_owner() noexcept {
  owner_.reset();
}

bool PasskeyAuthorization::select_sign_in() noexcept {
  if (operation_in_flight_) return false;
  mode_ = PasskeyMode::sign_in;
  return true;
}

PasskeyEffects PasskeyAuthorization::begin_link(
    const PasskeyEnvironment& environment) {
  if (!owner_ || !environment.profile.fresh ||
      !environment.profile.account_present ||
      environment.profile.suppresses_prompt || operation_in_flight_ ||
      mode_ == PasskeyMode::sign_in) {
    return {};
  }
  mode_ = PasskeyMode::link;
  return advance(environment);
}

PasskeyEffects PasskeyAuthorization::advance(
    const PasskeyEnvironment& environment) {
  if (operation_in_flight_ || mode_ == PasskeyMode::idle || !owner_) return {};
  if (owner_->challenge.empty()) {
    if (owner_->challenge_requested) return {};
    owner_->challenge_requested = true;
    return {PasskeyRequestChallenge{}};
  }
  const auto generation = owner_->generation;
  if (mode_ == PasskeyMode::sign_in) {
    operation_in_flight_ = true;
    if (!environment.browser_supports_passkeys) {
      return finish_get(generation, std::nullopt);
    }
    const auto request_id = next_get_request_id_++;
    pending_get_.insert_or_assign(request_id, generation);
    return {PasskeyGetRequest{request_id, owner_->challenge}};
  }
  if (!environment.profile.fresh || !environment.profile.account_present) {
    mode_ = PasskeyMode::idle;
    return {};
  }
  operation_in_flight_ = true;
  if (!environment.browser_supports_passkeys) {
    return finish_create(generation, std::nullopt);
  }
  const auto request_id = next_create_request_id_++;
  pending_create_.insert_or_assign(request_id, generation);
  const auto& profile = environment.profile;
  const auto& name = profile.permanent_nickname.empty()
                         ? profile.localized_guest_name
                         : profile.permanent_nickname;
  return {PasskeyCreateRequest{request_id, owner_->challenge,
                               profile.account_handle, name, name}};
}

PasskeyEffects PasskeyAuthorization::install_challenge(
    std::span<const std::byte> challenge,
    const PasskeyEnvironment& environment) {
  if (!owner_) return {};
  owner_->challenge.assign(challenge.begin(), challenge.end());
  owner_->challenge_requested = false;
  return advance(environment);
}

PasskeyEffects PasskeyAuthorization::complete_get(
    std::uint32_t request_id,
    std::optional<net::PasskeyAssertion> assertion) {
  const auto pending = pending_get_.find(request_id);
  if (pending == pending_get_.end()) return {};
  const auto generation = pending->second;
  pending_get_.erase(pending);
  return finish_get(generation, std::move(assertion));
}

PasskeyEffects PasskeyAuthorization::complete_create(
    std::uint32_t request_id,
    std::optional<net::PasskeyRegistration> registration) {
  const auto pending = pending_create_.find(request_id);
  if (pending == pending_create_.end()) return {};
  const auto generation = pending->second;
  pending_create_.erase(pending);
  return finish_create(generation, std::move(registration));
}

PasskeyEffects PasskeyAuthorization::finish_get(
    std::uint32_t generation,
    std::optional<net::PasskeyAssertion> assertion) {
  operation_in_flight_ = false;
  if (mode_ != PasskeyMode::sign_in) return {};
  if (!assertion || !owner_ || owner_->generation != generation) {
    mode_ = PasskeyMode::idle;
    PasskeyEffects effects;
    if (owner_) effects.emplace_back(PasskeyResetIdentitySubmission{});
    effects.emplace_back(PasskeyResetTransientLogin{});
    return effects;
  }
  owner_->challenge.clear();
  retained_assertion_ = std::move(assertion);
  return {PasskeySubmitAssertion{*retained_assertion_}};
}

PasskeyEffects PasskeyAuthorization::finish_create(
    std::uint32_t generation,
    std::optional<net::PasskeyRegistration> registration) {
  operation_in_flight_ = false;
  if (mode_ != PasskeyMode::link) return {};
  mode_ = PasskeyMode::idle;
  if (!registration || !owner_ || owner_->generation != generation) return {};
  owner_->challenge.clear();
  return {PasskeySubmitRegistration{std::move(*registration)}};
}

namespace {

PasskeyEffects make_reset_effects(bool owner_present,
                                  bool current_owner_submitted,
                                  bool include_browser_effect) {
  PasskeyEffects effects;
  if (include_browser_effect)
    effects.emplace_back(PasskeyPreventSilentAccess{});
  effects.emplace_back(PasskeyClearExternalLoginAndProfile{});
  effects.emplace_back(PasskeyResetTransientLogin{});
  if (!owner_present || current_owner_submitted)
    effects.emplace_back(PasskeyRefreshOwner{});
  return effects;
}

}  // namespace

PasskeyEffects PasskeyAuthorization::reset(bool current_owner_submitted) {
  mode_ = PasskeyMode::idle;
  retained_assertion_.reset();
  return make_reset_effects(owner_.has_value(), current_owner_submitted, true);
}

PasskeyEffects PasskeyAuthorization::reset(const PasskeyResetHost& host) {
  mode_ = PasskeyMode::idle;
  retained_assertion_.reset();
  host.prevent_silent_access(host.context);
  const bool current_owner_submitted =
      host.current_owner_submitted(host.context);
  return make_reset_effects(owner_.has_value(), current_owner_submitted, false);
}

PasskeyEffects PasskeyAuthorization::profile_installed(
    const PasskeyProfile& profile, bool browser_supports_passkeys) {
  if (!profile.account_present || !retained_assertion_) return {};
  PasskeyEffects effects;
  if (browser_supports_passkeys &&
      retained_assertion_->user_handle == profile.account_handle &&
      !profile.permanent_nickname.empty()) {
    effects.emplace_back(PasskeyCurrentUserDetails{
        retained_assertion_->user_handle, profile.permanent_nickname,
        profile.permanent_nickname});
  }
  retained_assertion_.reset();
  return effects;
}

PasskeyEffects PasskeyAuthorization::credential_unknown(
    std::span<const std::byte> credential_id,
    bool browser_supports_passkeys) {
  if (!retained_assertion_ || retained_assertion_->credential_id.empty() ||
      !std::ranges::equal(credential_id, retained_assertion_->credential_id)) {
    return {};
  }
  PasskeyEffects effects;
  if (browser_supports_passkeys) {
    effects.emplace_back(
        PasskeyUnknownCredential{retained_assertion_->credential_id});
  }
  retained_assertion_.reset();
  return effects;
}

void PasskeyAuthorization::clear_sign_in_selection() noexcept {
  if (mode_ == PasskeyMode::sign_in) mode_ = PasskeyMode::idle;
}

}  // namespace florr::client::core
