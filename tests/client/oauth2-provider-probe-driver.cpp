#include "core/oauth2_provider.hpp"

#include <array>
#include <cassert>
#include <charconv>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace core = florr::client::core;

namespace {

std::string decode(std::string_view token) {
  assert(token.starts_with('+') && token.size() % 2 == 1);
  token.remove_prefix(1);
  std::string result;
  for (std::size_t at = 0; at < token.size(); at += 2) {
    unsigned byte{};
    const auto parsed = std::from_chars(
        token.data() + at, token.data() + at + 2, byte, 16);
    assert(parsed.ec == std::errc{});
    assert(parsed.ptr == token.data() + at + 2);
    result.push_back(static_cast<char>(byte));
  }
  return result;
}

void print(std::string_view value) {
  constexpr char hex[] = "0123456789abcdef";
  std::cout << '"';
  for (unsigned char byte : value) std::cout << hex[byte >> 4] << hex[byte & 15];
  std::cout << '"';
}

struct Encoder {
  std::array<std::string, 4> encoded;
  std::vector<std::string> calls;

  core::OAuth2ComponentEncoder host() {
    return {this, [](void* context, std::string_view value) {
      auto& host = *static_cast<Encoder*>(context);
      assert(host.calls.size() < host.encoded.size());
      const auto result = host.encoded[host.calls.size()];
      host.calls.emplace_back(value.substr(0, value.find('\0')));
      return result;
    }};
  }
};

void print_providers() {
  std::cout << '[';
  bool separator = false;
  for (const auto kind : {core::OAuth2ProviderKind::discord,
                          core::OAuth2ProviderKind::appleid}) {
    if (separator) std::cout << ',';
    separator = true;
    const auto& provider = core::oauth2_provider(kind);
    std::cout << '[';
    bool field_separator = false;
    for (const auto value : {provider.name, provider.client_id,
                            provider.authorization_endpoint,
                            provider.token_endpoint, provider.callback_url,
                            provider.alternate_callback_url, provider.scope}) {
      if (field_separator) std::cout << ',';
      field_separator = true;
      print(value);
    }
    std::cout << ']';
  }
  std::cout << "]\n";
}

}  // namespace

int main() {
  print_providers();
  unsigned apple;
  while (std::cin >> apple) {
    std::array<std::string, 11> values;
    for (auto& value : values) {
      std::string token;
      assert(static_cast<bool>(std::cin >> token));
      value = decode(token);
    }
    const core::OAuth2ProviderConfiguration provider{
        "fixture", values[0], values[1], values[2], values[3], values[4],
        values[5], apple != 0};
    Encoder encoder{{values[7], values[8], values[9], values[10]}, {}};
    const auto url = core::compose_oauth2_authorization_url(
        provider, values[6], encoder.host());
    assert(encoder.calls.size() == 4);
    std::cout << "{\"url\":";
    print(url);
    std::cout << ",\"calls\":[";
    bool separator = false;
    for (const auto& call : encoder.calls) {
      if (separator) std::cout << ',';
      separator = true;
      print(call);
    }
    std::cout << "]}\n";
  }
}
