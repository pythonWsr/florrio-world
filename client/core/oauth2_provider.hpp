#pragma once

#include <string>
#include <string_view>

namespace florr::client::core {

enum class OAuth2ProviderKind { discord, appleid };

struct OAuth2ProviderConfiguration {
  std::string_view name{};
  std::string_view client_id{};
  std::string_view authorization_endpoint{};
  std::string_view token_endpoint{};
  std::string_view callback_url{};
  std::string_view alternate_callback_url{};
  std::string_view scope{};
  bool form_post_when_scoped{};

  std::string_view selected_callback() const noexcept;
};

const OAuth2ProviderConfiguration& oauth2_provider(
    OAuth2ProviderKind kind) noexcept;

struct OAuth2ComponentEncoder {
  void* context{};
  std::string (*encode)(void*, std::string_view){};
};

// Only URL composition is recovered here. The caller owns state generation,
// storage, provider-cache effects, logging and navigation.
std::string compose_oauth2_authorization_url(
    const OAuth2ProviderConfiguration& provider, std::string_view state,
    const OAuth2ComponentEncoder& encoder);

}  // namespace florr::client::core
