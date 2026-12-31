#include "core/oauth2_callback.hpp"

#include <cassert>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace core = florr::client::core;

namespace {

constexpr core::OAuth2ProviderConfiguration discord_provider{
    .name = "discord", .callback_url = "discord-redirect"};
constexpr core::OAuth2ProviderConfiguration apple_provider{
    .name = "appleid", .callback_url = "apple-redirect",
    .alternate_callback_url = "apple-alternate"};

struct Host {
  std::optional<std::string> stored{"fixture-state"};
  std::optional<std::string> state{"fixture-state"};
  std::optional<std::string> code{"fixture-code"};
  bool discord{true};
  bool apple{true};
  std::string_view discord_callback{"discord-redirect"};
  std::string_view apple_callback{"apple-redirect"};
  core::OAuth2StartupCallbacks* owner{};
  std::optional<std::string> expected_pending;
  std::vector<std::string> calls;

  core::OAuth2CallbackHost callbacks() {
    return {
        this,
        [](void* context) {
          auto& host = *static_cast<Host*>(context);
          host.calls.push_back("stored");
          return host.stored;
        },
        [](void* context, core::OAuth2QueryValue value) {
          auto& host = *static_cast<Host*>(context);
          host.calls.push_back(value == core::OAuth2QueryValue::state
                                   ? "state" : "code");
          return value == core::OAuth2QueryValue::state ? host.state : host.code;
        },
        [](void* context, std::string_view callback) {
          auto& host = *static_cast<Host*>(context);
          host.calls.emplace_back(callback);
          assert(callback == host.discord_callback ||
                 callback == host.apple_callback);
          return callback == host.discord_callback ? host.discord : host.apple;
        },
        [](void* context) {
          auto& host = *static_cast<Host*>(context);
          host.calls.push_back("cleanup");
          // Cleanup precedes replacing the pending bundle.
          if (host.owner) {
            assert(host.owner->pending().has_value() ==
                   host.expected_pending.has_value());
            if (host.expected_pending)
              assert(host.owner->pending()->code == *host.expected_pending);
          }
        }};
  }
};

void optional_validation_matrix() {
  for (bool stored : {false, true}) {
    for (bool state : {false, true}) {
      for (bool equal : {false, true}) {
        for (bool contained : {false, true}) {
          for (bool code : {false, true}) {
            Host host;
            if (!stored) host.stored.reset();
            if (!state) host.state.reset();
            else if (!equal) host.state = "other-state";
            if (!code) host.code.reset();
            host.discord = contained;
            core::OAuth2CallbackCache cache;
            const auto result = cache.read(host.callbacks(), "discord-redirect");
            const bool accepted = stored && state && equal && contained && code;
            assert(result.has_value() == accepted);
            if (result) assert(*result == "fixture-code");
            assert(cache.initialized());
            assert(host.calls.size() ==
                   (stored && state && equal ? 4u : 3u));
            assert(host.calls[0] == "stored");
            assert(host.calls[1] == "state");
            assert(host.calls[2] == "code");
            const auto calls = host.calls;
            host.code = "replacement";
            assert(cache.read(host.callbacks(), "apple-redirect") == result);
            assert(host.calls == calls);
          }
        }
      }
    }
  }
}

void present_empty_and_owned_result() {
  Host host;
  host.code = "";
  core::OAuth2CallbackCache cache;
  auto result = cache.read(host.callbacks(), "discord-redirect");
  assert(result && result->empty());
  *result = "changed-copy";
  host.code = "changed-host";
  assert(cache.read(host.callbacks(), "discord-redirect")->empty());
  cache.reset();
  assert(!cache.initialized());
  assert(*cache.read(host.callbacks(), "discord-redirect") == "changed-host");
}

void startup_priority_and_cleanup_order() {
  Host host;
  core::OAuth2StartupCallbacks startup;
  host.owner = &startup;
  assert(startup.consume(host.callbacks(), discord_provider, apple_provider));
  assert((host.calls == std::vector<std::string>{
      "stored", "state", "code", "discord-redirect", "cleanup"}));
  assert(startup.pending()->provider == "discord");
  assert(startup.pending()->redirect_uri == "discord-redirect");
  assert(startup.pending()->additional.empty());
  host.code = "changed-after-copy";
  assert(startup.pending()->code == "fixture-code");
  host.expected_pending = "fixture-code";
  assert(startup.consume(host.callbacks(), discord_provider, apple_provider));
  assert(startup.pending()->code == "changed-after-copy");

  Host apple;
  apple.discord = false;
  apple.code = "";
  core::OAuth2StartupCallbacks apple_startup;
  apple.owner = &apple_startup;
  assert(apple_startup.consume(
      apple.callbacks(), discord_provider, apple_provider));
  assert(apple_startup.pending()->provider == "appleid");
  assert(apple_startup.pending()->redirect_uri == "apple-alternate");
  assert(apple_startup.pending()->code.empty());
  assert((apple.calls == std::vector<std::string>{
      "stored", "state", "code", "discord-redirect",
      "stored", "state", "code", "apple-redirect", "cleanup"}));

  host.calls.clear();
  host.discord = host.apple = false;
  assert(!startup.consume(host.callbacks(), discord_provider, apple_provider));
  assert(startup.pending()->code == "changed-after-copy");
  assert(host.calls.back() != "cleanup");
  startup.clear_pending();
  assert(!startup.pending());
}

void apple_validates_primary_but_submits_alternate_callback() {
  const auto& discord = core::oauth2_provider(core::OAuth2ProviderKind::discord);
  const auto& apple = core::oauth2_provider(core::OAuth2ProviderKind::appleid);
  Host host;
  host.discord = false;
  host.discord_callback = discord.callback_url;
  host.apple_callback = apple.callback_url;
  core::OAuth2StartupCallbacks startup;
  assert(startup.consume(host.callbacks(), discord, apple));
  assert(host.calls[3] == discord.callback_url);
  assert(host.calls[7] == apple.callback_url);
  assert(startup.pending()->provider == "appleid");
  assert(startup.pending()->redirect_uri == apple.alternate_callback_url);
}

}  // namespace

int main() {
  optional_validation_matrix();
  present_empty_and_owned_result();
  startup_priority_and_cleanup_order();
  apple_validates_primary_but_submits_alternate_callback();
}
