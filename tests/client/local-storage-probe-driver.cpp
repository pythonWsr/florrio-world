#include "core/local_storage.hpp"

#include <cassert>
#include <charconv>
#include <iostream>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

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
    result.push_back(static_cast<char>(byte));
  }
  return result;
}

std::string hex(std::string_view text) {
  constexpr char digits[] = "0123456789abcdef";
  std::string result;
  for (unsigned char byte : text) {
    result.push_back(digits[byte >> 4]);
    result.push_back(digits[byte & 15]);
  }
  return result;
}

struct Host {
  bool available{true};
  unsigned failures{};
  std::string failure;
  std::map<std::string, std::string, std::less<>> values;
  std::vector<std::vector<std::string>> events;

  void effect(std::vector<std::string> event) {
    events.push_back(std::move(event));
    if (failures && failure == events.back().front()) {
      --failures;
      throw std::runtime_error("declared-storage-failure");
    }
  }

  florr::client::core::LocalStorageHost callbacks() {
    return {
        this,
        [](void* user) {
          auto& host = *static_cast<Host*>(user);
          host.effect({"available", host.available ? "true" : "false"});
          return host.available;
        },
        [](void* user, std::string_view key) -> std::optional<std::string> {
          auto& host = *static_cast<Host*>(user);
          host.effect({"read", hex(key)});
          const auto found = host.values.find(key);
          if (found == host.values.end() || found->second.empty())
            return std::nullopt;
          return found->second;
        },
        [](void* user, std::string_view key, std::string_view value) {
          auto& host = *static_cast<Host*>(user);
          host.effect({"write", hex(key), hex(value)});
          host.values[std::string(key)] = value;
        },
        [](void* user, std::string_view key) {
          auto& host = *static_cast<Host*>(user);
          host.effect({"remove", hex(key)});
          host.values.erase(std::string(key));
        }};
  }
};

}  // namespace

int main() {
  unsigned steps;
  while (std::cin >> steps) {
    Host host;
    florr::client::core::LocalStorage storage(host.callbacks());
    std::cout << '[';
    for (unsigned step = 0; step < steps; ++step) {
      std::string kind, key_token, value_token;
      unsigned flag;
      assert(static_cast<bool>(
          std::cin >> kind >> key_token >> value_token >> flag));
      const auto key = decode(key_token), value = decode(value_token);
      std::optional<std::string> result;
      bool failed = false;
      host.events.clear();
      try {
        if (kind == "get") result = storage.read(key);
        else if (kind == "set") storage.write(key, value);
        else if (kind == "delete") storage.remove(key);
        else if (kind == "external") {
          if (flag) host.values[key] = value;
          else host.values.erase(key);
        } else if (kind == "availability") host.available = flag;
        else if (kind == "fault") {
          host.failure = key;
          host.failures = flag;
        } else assert(false);
      } catch (const std::runtime_error& error) {
        assert(std::string_view(error.what()) == "declared-storage-failure");
        failed = true;
      }
      if (step) std::cout << ',';
      std::cout << "{\"value\":";
      if (result) std::cout << '"' << hex(*result) << '"';
      else std::cout << "null";
      std::cout << ",\"failed\":" << (failed ? "true" : "false")
                << ",\"events\":[";
      bool event_separator = false;
      for (const auto& event : host.events) {
        if (event_separator) std::cout << ',';
        event_separator = true;
        std::cout << '[';
        bool field_separator = false;
        for (const auto& field : event) {
          if (field_separator) std::cout << ',';
          field_separator = true;
          std::cout << '"' << field << '"';
        }
        std::cout << ']';
      }
      std::cout << "]}";
    }
    std::cout << "]\n";
  }
}
