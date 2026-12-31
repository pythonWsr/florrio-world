#include "browser/oauth2_host.hpp"

#include <utility>

namespace florr::client::browser {
namespace {

std::string cstring_copy(std::string_view value) {
  return std::string(value.substr(0, value.find('\0')));
}

}  // namespace

bool OAuth2Host::set(emscripten::val read_query,
                     emscripten::val contains_callback_query,
                     emscripten::val remove_callback_query,
                     emscripten::val encode_component,
                     emscripten::val navigate) {
  if (ready()) return false;
  for (const auto* callback : {&read_query, &contains_callback_query,
                              &remove_callback_query, &encode_component,
                              &navigate}) {
    if (callback->typeOf().as<std::string>() != "function") return false;
  }
  read_query_ = std::move(read_query);
  contains_callback_query_ = std::move(contains_callback_query);
  remove_callback_query_ = std::move(remove_callback_query);
  encode_component_ = std::move(encode_component);
  navigate_ = std::move(navigate);
  return true;
}

void OAuth2Host::clear() noexcept {
  read_query_ = emscripten::val::undefined();
  contains_callback_query_ = emscripten::val::undefined();
  remove_callback_query_ = emscripten::val::undefined();
  encode_component_ = emscripten::val::undefined();
  navigate_ = emscripten::val::undefined();
}

core::OAuth2CallbackHost OAuth2Host::callback_host() noexcept {
  return {
      this,
      [](void* context) {
        return static_cast<OAuth2Host*>(context)->storage_.read(
            "cp6_oauth2_state");
      },
      [](void* context, core::OAuth2QueryValue key) {
        return static_cast<OAuth2Host*>(context)->read_query(key);
      },
      [](void* context, std::string_view url) {
        return static_cast<OAuth2Host*>(context)->contains_callback_query(url);
      },
      [](void* context) {
        static_cast<OAuth2Host*>(context)->remove_callback_query();
      }};
}

core::OAuth2ComponentEncoder OAuth2Host::component_encoder() noexcept {
  return {this, [](void* context, std::string_view value) {
    return static_cast<OAuth2Host*>(context)->encode_component(value);
  }};
}

std::optional<std::string> OAuth2Host::read_query(core::OAuth2QueryValue key) {
  if (!ready()) __builtin_trap();
  const auto value = read_query_(key == core::OAuth2QueryValue::state
                                    ? std::string("state") : std::string("code"));
  if (value.typeOf().as<std::string>() != "string") return std::nullopt;
  return cstring_copy(value.as<std::string>());
}

bool OAuth2Host::contains_callback_query(std::string_view callback_url) {
  if (!ready()) __builtin_trap();
  return contains_callback_query_(cstring_copy(callback_url)).as<bool>();
}

void OAuth2Host::remove_callback_query() {
  if (!ready()) __builtin_trap();
  remove_callback_query_();
}

std::string OAuth2Host::encode_component(std::string_view value) {
  if (!ready()) __builtin_trap();
  return cstring_copy(encode_component_(cstring_copy(value)).as<std::string>());
}

void OAuth2Host::navigate(std::string_view url) {
  if (!ready()) __builtin_trap();
  navigate_(cstring_copy(url));
}

}  // namespace florr::client::browser
