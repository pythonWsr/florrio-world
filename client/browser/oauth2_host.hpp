#pragma once

#include "core/local_storage.hpp"
#include "core/oauth2_callback.hpp"
#include "core/oauth2_provider.hpp"

#include <emscripten/val.h>

#include <optional>
#include <string>
#include <string_view>

namespace florr::client::browser {

// Browser effects only. Storage, provider caches and pending credentials retain
// their native owners and outlive the callbacks borrowed from this host.
class OAuth2Host {
 public:
  explicit OAuth2Host(core::LocalStorage& storage) noexcept : storage_(storage) {}
  OAuth2Host(const OAuth2Host&) = delete;
  OAuth2Host& operator=(const OAuth2Host&) = delete;
  OAuth2Host(OAuth2Host&&) = delete;
  OAuth2Host& operator=(OAuth2Host&&) = delete;

  bool set(emscripten::val read_query, emscripten::val contains_callback_query,
           emscripten::val remove_callback_query,
           emscripten::val encode_component, emscripten::val navigate);
  void clear() noexcept;
  bool ready() const noexcept { return !read_query_.isUndefined(); }
  core::OAuth2CallbackHost callback_host() noexcept;
  core::OAuth2ComponentEncoder component_encoder() noexcept;
  void navigate(std::string_view url);

 private:
  std::optional<std::string> read_query(core::OAuth2QueryValue key);
  bool contains_callback_query(std::string_view callback_url);
  void remove_callback_query();
  std::string encode_component(std::string_view value);

  core::LocalStorage& storage_;
  emscripten::val read_query_{emscripten::val::undefined()};
  emscripten::val contains_callback_query_{emscripten::val::undefined()};
  emscripten::val remove_callback_query_{emscripten::val::undefined()};
  emscripten::val encode_component_{emscripten::val::undefined()};
  emscripten::val navigate_{emscripten::val::undefined()};
};

}  // namespace florr::client::browser
