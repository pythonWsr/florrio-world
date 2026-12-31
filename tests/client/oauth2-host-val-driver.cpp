#include "browser/oauth2_host.hpp"
#include "browser/local_storage_host.hpp"

#include <emscripten/bind.h>

#include <optional>
#include <string>
#include <utility>

namespace {

namespace browser = florr::client::browser;
namespace core = florr::client::core;

emscripten::val byte_string(std::string_view text) {
  auto result = emscripten::val::array();
  unsigned index{};
  for (unsigned char value : text) result.set(index++, value);
  return result;
}

emscripten::val optional_bytes(const std::optional<std::string>& text) {
  return text ? byte_string(*text) : emscripten::val::null();
}

class OAuth2HostDriver {
 public:
  OAuth2HostDriver() : storage_(storage_host_.host()),
                       host_(storage_) {}

  bool set_storage_host(emscripten::val available, emscripten::val read,
                        emscripten::val write, emscripten::val remove) {
    return storage_host_.set(std::move(available), std::move(read),
                             std::move(write), std::move(remove));
  }
  bool set_host(emscripten::val read, emscripten::val contains,
                emscripten::val remove, emscripten::val encode,
                emscripten::val navigate) {
    return host_.set(std::move(read), std::move(contains), std::move(remove),
                     std::move(encode), std::move(navigate));
  }
  bool ready() const { return host_.ready(); }
  void clear() { host_.clear(); }
  emscripten::val read_query(bool code) {
    auto host = host_.callback_host();
    return optional_bytes(host.read_query(host.context,
        code ? core::OAuth2QueryValue::code : core::OAuth2QueryValue::state));
  }
  bool contains(const std::string& url) {
    auto host = host_.callback_host();
    return host.contains_callback_query(host.context, url);
  }
  emscripten::val encode(const std::string& value) {
    auto host = host_.component_encoder();
    return byte_string(host.encode(host.context, value));
  }
  void remove() {
    auto host = host_.callback_host();
    host.remove_callback_query(host.context);
  }
  void navigate(const std::string& url) { host_.navigate(url); }
  bool consume() {
    return startup_.consume(host_.callback_host(),
        core::oauth2_provider(core::OAuth2ProviderKind::discord),
        core::oauth2_provider(core::OAuth2ProviderKind::appleid));
  }
  emscripten::val pending() const {
    if (!startup_.pending()) return emscripten::val::null();
    const auto& pending = *startup_.pending();
    auto result = emscripten::val::object();
    result.set("provider", byte_string(pending.provider));
    result.set("code", byte_string(pending.code));
    result.set("redirect", byte_string(pending.redirect_uri));
    result.set("additional", byte_string(pending.additional));
    return result;
  }
  void write_storage(const std::string& key, const std::string& value) {
    storage_.write(key, value);
  }
  emscripten::val read_storage(const std::string& key) {
    return optional_bytes(storage_.read(key));
  }

 private:
  browser::LocalStorageHost storage_host_;
  core::LocalStorage storage_;
  browser::OAuth2Host host_;
  core::OAuth2StartupCallbacks startup_;
};

}  // namespace

EMSCRIPTEN_BINDINGS(oauth2_host_test) {
  emscripten::class_<OAuth2HostDriver>("OAuth2HostDriver")
      .constructor<>()
      .function("setStorageHost", &OAuth2HostDriver::set_storage_host)
      .function("setHost", &OAuth2HostDriver::set_host)
      .function("ready", &OAuth2HostDriver::ready)
      .function("clear", &OAuth2HostDriver::clear)
      .function("readQuery", &OAuth2HostDriver::read_query)
      .function("contains", &OAuth2HostDriver::contains)
      .function("encode", &OAuth2HostDriver::encode)
      .function("remove", &OAuth2HostDriver::remove)
      .function("navigate", &OAuth2HostDriver::navigate)
      .function("consume", &OAuth2HostDriver::consume)
      .function("pending", &OAuth2HostDriver::pending)
      .function("writeStorage", &OAuth2HostDriver::write_storage)
      .function("readStorage", &OAuth2HostDriver::read_storage);
}
