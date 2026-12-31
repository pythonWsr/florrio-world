#pragma once

#include "core/oauth2_provider.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace florr::client::core {

enum class OAuth2QueryValue { state, code };

struct OAuth2CallbackHost {
  void* context{};
  std::optional<std::string> (*read_stored_state)(void*){};
  std::optional<std::string> (*read_query)(void*, OAuth2QueryValue){};
  bool (*contains_callback_query)(void*, std::string_view){};
  // The browser effect catches/logs history failure and returns normally.
  void (*remove_callback_query)(void*){};
};

class OAuth2CallbackCache {
 public:
  std::optional<std::string> read(const OAuth2CallbackHost& host,
                                  std::string_view callback_url);
  void reset() noexcept;
  bool initialized() const noexcept { return initialized_; }

 private:
  std::optional<std::string> code_;
  bool initialized_{};
};

struct PendingOAuth2Login {
  std::string provider;
  std::string code;
  std::string redirect_uri;
  std::string additional;
};

// Owns the two provider caches and the copied pending bundle, not a socket or
// the separately stored application-account credentials.
class OAuth2StartupCallbacks {
 public:
  bool consume(const OAuth2CallbackHost& host,
               const OAuth2ProviderConfiguration& discord,
               const OAuth2ProviderConfiguration& apple);
  const std::optional<PendingOAuth2Login>& pending() const noexcept {
    return pending_;
  }
  void clear_pending() noexcept { pending_.reset(); }

 private:
  OAuth2CallbackCache discord_;
  OAuth2CallbackCache apple_;
  std::optional<PendingOAuth2Login> pending_;
};

}  // namespace florr::client::core
