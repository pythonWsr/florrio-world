#include "core/oauth2_callback.hpp"

namespace florr::client::core {

std::optional<std::string> OAuth2CallbackCache::read(
    const OAuth2CallbackHost& host, std::string_view callback_url) {
  if (!initialized_) {
    if (!host.read_stored_state || !host.read_query ||
        !host.contains_callback_query)
      __builtin_trap();
    const auto stored = host.read_stored_state(host.context);
    const auto state = host.read_query(host.context, OAuth2QueryValue::state);
    const auto code = host.read_query(host.context, OAuth2QueryValue::code);
    if (stored && state && *stored == *state &&
        host.contains_callback_query(host.context, callback_url) && code)
      code_ = *code;
    else
      code_.reset();
    initialized_ = true;
  }
  return code_;
}

void OAuth2CallbackCache::reset() noexcept {
  code_.reset();
  initialized_ = false;
}

bool OAuth2StartupCallbacks::consume(
    const OAuth2CallbackHost& host, const OAuth2ProviderConfiguration& discord,
    const OAuth2ProviderConfiguration& apple) {
  auto code = discord_.read(host, discord.callback_url);
  auto* selected = &discord_;
  const auto* provider = &discord;
  if (!code) {
    code = apple_.read(host, apple.callback_url);
    selected = &apple_;
    provider = &apple;
  }
  if (!code) return false;
  selected->reset();
  if (!host.remove_callback_query) __builtin_trap();
  host.remove_callback_query(host.context);
  pending_.reset();
  pending_.emplace();
  pending_->provider = provider->name;
  pending_->code = *code;
  pending_->redirect_uri = provider->selected_callback();
  return true;
}

}  // namespace florr::client::core
