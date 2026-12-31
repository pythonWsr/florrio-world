#include "core/oauth2_callback.hpp"

#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace core = florr::client::core;

namespace {

std::optional<std::string> decode(std::string_view value) {
  if (value == "-") return std::nullopt;
  if (value.empty() || value.front() != '+') __builtin_trap();
  value.remove_prefix(1);
  if (value.size() % 2) __builtin_trap();
  const auto digit = [](char c) -> unsigned {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    __builtin_trap();
  };
  std::string result;
  for (std::size_t i = 0; i < value.size(); i += 2)
    result.push_back(static_cast<char>((digit(value[i]) << 4) | digit(value[i + 1])));
  return result;
}

void print(const std::optional<std::string>& value) {
  if (!value) {
    std::cout << "null";
    return;
  }
  constexpr char hex[] = "0123456789abcdef";
  std::cout << '"';
  for (unsigned char byte : *value) std::cout << hex[byte >> 4] << hex[byte & 15];
  std::cout << '"';
}

struct Host {
  std::optional<std::string> stored;
  std::optional<std::string> state;
  std::optional<std::string> code;
  bool contains{};
  std::string callback_url;
  std::vector<std::string_view> calls;

  core::OAuth2CallbackHost callbacks() {
    return {
        this,
        [](void* user) {
          auto& host = *static_cast<Host*>(user);
          host.calls.push_back("stored-state");
          return host.stored;
        },
        [](void* user, core::OAuth2QueryValue value) {
          auto& host = *static_cast<Host*>(user);
          host.calls.push_back(value == core::OAuth2QueryValue::state
                                   ? "query-state" : "query-code");
          return value == core::OAuth2QueryValue::state ? host.state : host.code;
        },
        [](void* user, std::string_view url) {
          auto& host = *static_cast<Host*>(user);
          if (url != host.callback_url) __builtin_trap();
          host.calls.push_back("callback-query");
          return host.contains;
        },
        nullptr};
  }
};

}  // namespace

int main() {
  std::string stored, state, code, callback_url;
  unsigned contains;
  while (std::cin >> stored >> state >> code >> contains >> callback_url) {
    Host host{decode(stored), decode(state), decode(code), contains != 0,
              *decode(callback_url), {}};
    core::OAuth2CallbackCache cache;
    const auto first = cache.read(host.callbacks(), host.callback_url);
    host.stored = host.state = host.code = "changed-after-first-read";
    host.contains = !host.contains;
    const auto second = cache.read(host.callbacks(), host.callback_url);
    std::cout << "{\"first\":";
    print(first);
    std::cout << ",\"second\":";
    print(second);
    std::cout << ",\"calls\":[";
    bool separator = false;
    for (auto call : host.calls) {
      if (separator) std::cout << ',';
      separator = true;
      std::cout << '"' << call << '"';
    }
    std::cout << "]}\n";
  }
}
