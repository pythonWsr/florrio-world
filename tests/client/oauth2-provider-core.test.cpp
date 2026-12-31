#include "core/oauth2_provider.hpp"

#include <cassert>
#include <string>
#include <string_view>
#include <vector>

namespace core = florr::client::core;

namespace {

struct Encoder {
  std::vector<std::string> calls;

  core::OAuth2ComponentEncoder host() {
    return {this, [](void* context, std::string_view value) {
      auto& self = *static_cast<Encoder*>(context);
      self.calls.emplace_back(value);
      return "encoded" + std::to_string(self.calls.size());
    }};
  }
};

void provider_data_and_callback_selection() {
  const auto& discord = core::oauth2_provider(core::OAuth2ProviderKind::discord);
  const auto& apple = core::oauth2_provider(core::OAuth2ProviderKind::appleid);
  assert(discord.name == "discord");
  assert(discord.client_id == "994839766535241769");
  assert(discord.selected_callback() == "https://florr.io/?oauth2=discord");
  assert(discord.token_endpoint == "https://discord.com/api/oauth2/token");
  assert(apple.name == "appleid");
  assert(apple.client_id == "io.m28.florrio.appleid");
  assert(apple.selected_callback() ==
         "https://oauth2.florr.io/callback?oauth2=appleid");
  assert(apple.callback_url == "https://florr.io/?oauth2=appleid");
  assert(apple.token_endpoint == "https://appleid.apple.com/auth/token");
  auto changed = apple;
  changed.alternate_callback_url = {};
  assert(changed.selected_callback() == changed.callback_url);
}

void component_order_and_response_mode() {
  for (const auto kind : {core::OAuth2ProviderKind::discord,
                          core::OAuth2ProviderKind::appleid}) {
    auto provider = core::oauth2_provider(kind);
    for (const bool scoped : {false, true}) {
      provider.scope = scoped ? "fixture scope" : "";
      Encoder encoder;
      const auto url = core::compose_oauth2_authorization_url(
          provider, "owned state", encoder.host());
      assert((encoder.calls == std::vector<std::string>{
          std::string(provider.client_id),
          std::string(provider.selected_callback()),
          std::string(provider.scope), "owned state"}));
      const auto suffix = kind == core::OAuth2ProviderKind::appleid && scoped
                              ? "&response_mode=form_post" : "";
      assert(url == std::string(provider.authorization_endpoint) +
          "?response_type=code&client_id=encoded1&redirect_uri=encoded2"
          "&scope=encoded3&state=encoded4" + suffix);
    }
  }
}

}  // namespace

int main() {
  provider_data_and_callback_selection();
  component_order_and_response_mode();
}
