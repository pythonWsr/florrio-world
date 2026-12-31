#include "core/local_storage.hpp"
#include "net/home_socket_open.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
namespace core = florr::client::core;
namespace net = florr::client::net;

std::string unhex(std::string_view value) {
  assert(value.starts_with('+'));
  value.remove_prefix(1);
  assert(value.size() % 2 == 0);
  const auto digit = [](char character) -> unsigned {
    if (character >= '0' && character <= '9') return character - '0';
    return character - 'a' + 10;
  };
  std::string result;
  for (std::size_t index = 0; index < value.size(); index += 2)
    result.push_back(static_cast<char>(
        digit(value[index]) * 16 + digit(value[index + 1])));
  return result;
}

std::string hex(std::span<const std::byte> bytes) {
  constexpr std::string_view digits = "0123456789abcdef";
  std::string result;
  for (const auto byte : bytes) {
    const auto value = std::to_integer<unsigned>(byte);
    result.push_back(digits[value >> 4]);
    result.push_back(digits[value & 15]);
  }
  return result;
}

struct Fixture {
  net::HomeConnectionPhase phase{};
  bool available{}, present{}, socket{}, consumer{};
  unsigned failure{};
  std::string stored;
  std::vector<std::string> events;
  std::string packet;

  void event(std::string_view kind, unsigned fault = 0) {
    events.emplace_back(std::string(kind) + ":" +
                        std::to_string(static_cast<unsigned>(phase)));
    if (fault && failure == fault) throw std::runtime_error("declared-failure");
  }
  core::LocalStorageHost host() {
    return {this,
        [](void* raw) {
          auto& fixture = *static_cast<Fixture*>(raw);
          fixture.event("available", 1);
          return fixture.available;
        },
        [](void* raw, std::string_view key) -> std::optional<std::string> {
          assert(key == net::home_account_token_key);
          auto& fixture = *static_cast<Fixture*>(raw);
          fixture.event("read", 2);
          return fixture.present && !fixture.stored.empty()
              ? std::optional(fixture.stored) : std::nullopt;
        },
        [](void*, std::string_view, std::string_view) { __builtin_trap(); },
        [](void*, std::string_view) { __builtin_trap(); }};
  }
  net::HomeSocketOpenEffects effects() {
    return {this,
        [](void* raw) { return static_cast<Fixture*>(raw)->socket; },
        [](void* raw) {
          auto& fixture = *static_cast<Fixture*>(raw);
          if (fixture.socket) fixture.event("ready", 3);
          return false;
        },
        [](void* raw, std::span<const std::byte> hello) {
          auto& fixture = *static_cast<Fixture*>(raw);
          fixture.packet = hex(hello);
          return false;
        },
        consumer ? [](void* raw) {
          static_cast<Fixture*>(raw)->event("notify", 4);
        } : static_cast<void (*)(void*)>(nullptr)};
  }
};
}  // namespace

int main() {
  unsigned phase, available, present, socket, consumer, failure;
  std::string connection, stored;
  while (std::cin >> phase >> available >> present >> socket >> consumer >>
         failure >> connection >> stored) {
    Fixture fixture{.phase = static_cast<net::HomeConnectionPhase>(phase),
        .available = available != 0, .present = present != 0,
        .socket = socket != 0, .consumer = consumer != 0,
        .failure = failure, .stored = unhex(stored), .events = {}, .packet = {}};
    core::LocalStorage storage(fixture.host());
    bool threw = false;
    try {
      (void)net::dispatch_home_socket_open(fixture.phase, unhex(connection),
                                          storage, fixture.effects());
    } catch (const std::runtime_error&) {
      threw = true;
    }
    std::cout << "{\"phase\":" << static_cast<unsigned>(fixture.phase)
              << ",\"threw\":" << (threw ? "true" : "false")
              << ",\"packet\":\"" << fixture.packet << "\",\"events\":[";
    for (std::size_t index = 0; index < fixture.events.size(); ++index) {
      if (index) std::cout << ',';
      std::cout << '"' << fixture.events[index] << '"';
    }
    std::cout << "]}\n";
  }
}
