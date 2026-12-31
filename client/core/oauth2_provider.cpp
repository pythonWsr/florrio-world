#include "core/oauth2_provider.hpp"

namespace florr::client::core {
namespace {

constexpr OAuth2ProviderConfiguration discord{
    "discord",
    "994839766535241769",
    "https://discord.com/api/oauth2/authorize",
    "https://discord.com/api/oauth2/token",
    "https://florr.io/?oauth2=discord",
    {},
    "identify email",
    false};

constexpr OAuth2ProviderConfiguration apple{
    "appleid",
    "io.m28.florrio.appleid",
    "https://appleid.apple.com/auth/authorize",
    "https://appleid.apple.com/auth/token",
    "https://florr.io/?oauth2=appleid",
    "https://oauth2.florr.io/callback?oauth2=appleid",
    "email",
    true};

}  // namespace

std::string_view OAuth2ProviderConfiguration::selected_callback()
    const noexcept {
  return alternate_callback_url.empty() ? callback_url : alternate_callback_url;
}

const OAuth2ProviderConfiguration& oauth2_provider(
    OAuth2ProviderKind kind) noexcept {
  switch (kind) {
    case OAuth2ProviderKind::discord: return discord;
    case OAuth2ProviderKind::appleid: return apple;
  }
  __builtin_trap();
}

std::string compose_oauth2_authorization_url(
    const OAuth2ProviderConfiguration& provider, std::string_view state,
    const OAuth2ComponentEncoder& encoder) {
  if (!encoder.encode) __builtin_trap();
  const auto client = encoder.encode(encoder.context, provider.client_id);
  const auto redirect =
      encoder.encode(encoder.context, provider.selected_callback());
  const auto scope = encoder.encode(encoder.context, provider.scope);
  const auto encoded_state = encoder.encode(encoder.context, state);

  std::string result(provider.authorization_endpoint);
  result.append("?response_type=code&client_id=");
  result.append(client);
  result.append("&redirect_uri=");
  result.append(redirect);
  result.append("&scope=");
  result.append(scope);
  result.append("&state=");
  result.append(encoded_state);
  if (provider.form_post_when_scoped && !provider.scope.empty())
    result.append("&response_mode=form_post");
  return result;
}

}  // namespace florr::client::core
