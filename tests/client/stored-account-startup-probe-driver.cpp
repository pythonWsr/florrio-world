#include "core/stored_account_startup.hpp"

#include "core/base64_record.hpp"

#include <cassert>
#include <charconv>
#include <cstddef>
#include <iostream>
#include <optional>
#include <stdexcept>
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
    result.push_back(static_cast<char>(byte));
  }
  return result;
}

void print_hex(std::span<const std::byte> bytes) {
  constexpr char digits[] = "0123456789abcdef";
  std::cout << '"';
  for (const auto value : bytes) {
    const auto byte = std::to_integer<unsigned>(value);
    std::cout << digits[byte >> 4] << digits[byte & 15];
  }
  std::cout << '"';
}

struct Fixture {
  bool available{};
  std::string failure;
  unsigned failures{1};
  std::vector<std::string> events;
  core::StoredAccountStartup* startup{};

  void effect(std::string_view name) {
    events.emplace_back(name);
    if (failure == name && failures) {
      --failures;
      throw std::runtime_error("declared-startup-failure");
    }
  }

  core::LocalStorageHost storage_host() {
    return {
        this,
        [](void* context) {
          auto& fixture = *static_cast<Fixture*>(context);
          fixture.effect("available");
          return fixture.available;
        },
        [](void* context, std::string_view key)
            -> std::optional<std::string> {
          assert(key == core::stored_account_key);
          static_cast<Fixture*>(context)->effect("read");
          return std::nullopt;
        },
        [](void*, std::string_view, std::string_view) { __builtin_trap(); },
        [](void* context, std::string_view key) {
          assert(key == core::legacy_account_key);
          static_cast<Fixture*>(context)->effect("remove-legacy");
        }};
  }

  core::StoredAccountCapabilities capabilities() {
    return {
        this,
        [](void* context, core::StoredAccountOwner& owner,
           core::LocalStorage& storage) {
          static_cast<Fixture*>(context)->startup->initialize(owner, storage);
        },
        [](void*, const core::StoredAccountFields&) -> std::string {
          __builtin_trap();
        },
        [](void*, std::string_view)
            -> std::unique_ptr<core::StoredAccountResource> {
          __builtin_trap();
        }};
  }
};

}  // namespace

int main() {
  char kind;
  while (std::cin >> kind) {
    if (kind == 'D') {
      std::string token;
      assert(static_cast<bool>(std::cin >> token));
      const auto bytes = core::decode_base64_record(decode(token));
      std::cout << "{\"decoded\":";
      print_hex(bytes);
      std::cout << "}\n";
      continue;
    }
    assert(kind == 'S');
    unsigned available;
    std::string failure;
    assert(static_cast<bool>(std::cin >> available >> failure));
    Fixture fixture;
    fixture.available = available != 0;
    fixture.failure = failure;
    core::LocalStorage storage(fixture.storage_host());
    core::StoredAccountStartup startup({
        nullptr,
        [](void*, const core::StoredAccount&, std::span<const std::byte>)
            -> bool { __builtin_trap(); }});
    fixture.startup = &startup;
    core::StoredAccountOwner owner(storage, fixture.capabilities());
    std::cout << "{\"attempts\":[";
    for (unsigned attempt = 0; attempt < 3; ++attempt) {
      if (attempt) std::cout << ',';
      fixture.events.clear();
      bool failed = false;
      try {
        owner.ensure_initialized();
      } catch (const std::runtime_error& error) {
        assert(std::string_view(error.what()) == "declared-startup-failure");
        failed = true;
      }
      std::cout << "{\"failed\":" << (failed ? "true" : "false")
                << ",\"present\":" << (owner.account() ? 1 : 0)
                << ",\"initialized\":" << (owner.initialized() ? 1 : 0)
                << ",\"events\":[";
      bool separator = false;
      for (const auto& event : fixture.events) {
        if (separator) std::cout << ',';
        separator = true;
        std::cout << '"' << event << '"';
      }
      std::cout << "]}";
    }
    std::cout << "]}\n";
  }
}
